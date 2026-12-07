#include "HandheldWorld.h"
#include "HandheldWorldActor.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Misc/DateTime.h"
#include "Math/RotationMatrix.h"
#include "FGBuildableSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"
#include "HandheldTool.h"
#include "FGItemPickup_Spawnable.h"

DEFINE_LOG_CATEGORY_STATIC(LogMiniWorldModule, Log, All);
#define MWM_LOG(Fmt, ...) UE_LOG(LogMiniWorldModule, Display, TEXT("MINIWORLD| " Fmt), ##__VA_ARGS__)

static TAutoConsoleVariable<float> CVarRadiusMetres(TEXT("miniworld.radius"), 1000.f, TEXT("Radius of the miniature in metres."));
static TAutoConsoleVariable<float> CVarScale(TEXT("miniworld.scale"), 2500.f, TEXT("Miniature scale as 1:N."));
static TAutoConsoleVariable<float> CVarMinSize(TEXT("miniworld.minsize"), 0.4f, TEXT("Hide anything whose miniature bounding diameter is below this (cm)."));
static TAutoConsoleVariable<float> CVarRefresh(TEXT("miniworld.refresh"), 0.5f, TEXT("Seconds between picture updates while held (hologram glitchiness comes free at low rates)."));
static TAutoConsoleVariable<float> CVarNavSpeed(TEXT("miniworld.navspeed"), 0.8f, TEXT("Navigation speed in radii per second while in use."));
static TAutoConsoleVariable<float> CVarMouseTilt(TEXT("miniworld.mousetilt"), 0.35f, TEXT("Degrees of tilt per mouse count (negative inverts)."));
static TAutoConsoleVariable<float> CVarTiltSign(TEXT("miniworld.tiltsign"), 1.f, TEXT("Flip to -1 if the tilt goes the wrong way."));
static TAutoConsoleVariable<int32> CVarAutoHold(TEXT("miniworld.autohold"), 0, TEXT("1 = start held automatically after the world loads (debug)."));
static TAutoConsoleVariable<int32> CVarDebugKeys(TEXT("miniworld.debugkeys"), 0, TEXT("1 = F7 hold / F8 use keys work without the tool (debug). F9 style always works."));
static TAutoConsoleVariable<int32> CVarGrant(TEXT("miniworld.grant"), 1, TEXT("1 = give the FICSMAS Miniature tool to the player if they do not have one."));
static TAutoConsoleVariable<FString> CVarKeyHeld(TEXT("miniworld.key_held"), TEXT("F7"), TEXT("Key that holds/stows the miniature."));
static TAutoConsoleVariable<FString> CVarKeyUse(TEXT("miniworld.key_use"), TEXT("F8"), TEXT("Key that starts/stops using (navigating) it."));
static TAutoConsoleVariable<FString> CVarKeyBase(TEXT("miniworld.key_base"), TEXT("F10"), TEXT("Key that cycles the globe base design."));
static TAutoConsoleVariable<FString> CVarKeyStyle(TEXT("miniworld.key_style"), TEXT("F9"), TEXT("Key that cycles style: auto, globe, hologram."));

namespace
{
	bool Pressed(APlayerController* PC, const FString& KeyName)
	{
		return PC && PC->WasInputKeyJustPressed(FKey(*KeyName));
	}
}

void FHandheldWorldModule::StartupModule()
{
	MWM_LOG("module started");
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FHandheldWorldModule::Tick), 0.f);

	IConsoleManager& CM = IConsoleManager::Get();
	Commands.Add(CM.RegisterConsoleCommand(TEXT("miniworld.rebuild"), TEXT("Rebuild the miniature now."),
		FConsoleCommandDelegate::CreateLambda([this]() { RebuildNow(FindPlayableWorld()); })));
	Commands.Add(CM.RegisterConsoleCommand(TEXT("miniworld.hold"), TEXT("Hold or stow the miniature."),
		FConsoleCommandDelegate::CreateLambda([this]()
		{
			UWorld* W = FindPlayableWorld();
			APlayerController* PC = W ? UGameplayStatics::GetPlayerController(W, 0) : nullptr;
			bForced = (State == EMiniState::NotHeld);
			SetState(State == EMiniState::NotHeld ? EMiniState::Held : EMiniState::NotHeld, PC);
		})));
	Commands.Add(CM.RegisterConsoleCommand(TEXT("miniworld.give"), TEXT("Give the FICSMAS Miniature tool to the player."),
		FConsoleCommandDelegate::CreateLambda([this]()
		{
			UWorld* W = FindPlayableWorld();
			GiveTool(W ? UGameplayStatics::GetPlayerController(W, 0) : nullptr);
		})));
	Commands.Add(CM.RegisterConsoleCommand(TEXT("miniworld.use"), TEXT("Start or stop navigating the miniature."),
		FConsoleCommandDelegate::CreateLambda([this]()
		{
			UWorld* W = FindPlayableWorld();
			APlayerController* PC = W ? UGameplayStatics::GetPlayerController(W, 0) : nullptr;
			SetState(State == EMiniState::InUse ? EMiniState::Held : EMiniState::InUse, PC);
		})));
	Commands.Add(CM.RegisterConsoleCommand(TEXT("miniworld.style"), TEXT("Cycle style: auto, globe, hologram."),
		FConsoleCommandDelegate::CreateLambda([this]()
		{
			StyleOverride = (StyleOverride + 1) % 3;
			MWM_LOG("style override = %d (0 auto, 1 globe, 2 hologram)", StyleOverride);
			RebuildNow(FindPlayableWorld());
		})));
}

void FHandheldWorldModule::ShutdownModule()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	for (IConsoleObject* Cmd : Commands)
	{
		IConsoleManager::Get().UnregisterConsoleObject(Cmd);
	}
	Commands.Reset();
}

UWorld* FHandheldWorldModule::FindPlayableWorld() const
{
	if (!GEngine)
	{
		return nullptr;
	}
	for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
	{
		UWorld* W = Ctx.World();
		if (W && (Ctx.WorldType == EWorldType::Game || Ctx.WorldType == EWorldType::PIE)
			&& W->GetNetMode() != NM_DedicatedServer
			&& W->HasBegunPlay() && UGameplayStatics::GetPlayerPawn(W, 0) && AFGBuildableSubsystem::Get(W))
		{
			return W;
		}
	}
	return nullptr;
}

EMiniStyle FHandheldWorldModule::ChooseStyle() const
{
	if (StyleOverride == 1) return EMiniStyle::Globe;
	if (StyleOverride == 2) return EMiniStyle::Hologram;

	// Auto: a snow globe where and when it is winter, a hologram otherwise.
	static const TSet<FString> Southern = { TEXT("AU"), TEXT("NZ"), TEXT("ZA"), TEXT("AR"), TEXT("CL"), TEXT("BR"), TEXT("UY"),
		TEXT("PY"), TEXT("BO"), TEXT("PE"), TEXT("MZ"), TEXT("ZW"), TEXT("BW"), TEXT("NA"), TEXT("MG"), TEXT("FJ") };
	const FString Region = FInternationalization::Get().GetCurrentCulture()->GetRegion();
	const int32 Month = FDateTime::Now().GetMonth();
	const bool bSouth = Southern.Contains(Region);
	const bool bWinter = bSouth ? (Month >= 6 && Month <= 8) : (Month == 12 || Month <= 2);
	const bool bFicsmas = Month == 12 || (Month == 1 && FDateTime::Now().GetDay() <= 3); // the FICSMAS event
	return (bWinter || bFicsmas) ? EMiniStyle::Globe : EMiniStyle::Hologram;
}

void FHandheldWorldModule::RebuildNow(UWorld* World)
{
	APawn* Pawn = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	if (!World || !Pawn)
	{
		return;
	}
	AHandheldWorldActor* A = MiniActor.Get();
	if (!A || A->GetWorld() != World)
	{
		FActorSpawnParameters P;
		P.ObjectFlags |= RF_Transient;
		A = World->SpawnActor<AHandheldWorldActor>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		MiniActor = A;
		bPoseInit = false;
	}
	if (!A)
	{
		return;
	}
	if (State == EMiniState::NotHeld)
	{
		NavCenter = Pawn->GetActorLocation();
	}
	A->SetActorHiddenInGame(State == EMiniState::NotHeld);
	A->SetBaseDesign(BaseDesign);
	if (APlayerController* PCtl = UGameplayStatics::GetPlayerController(World, 0))
	{
		FVector VL;
		FRotator VR;
		PCtl->GetPlayerViewPoint(VL, VR);
		ObsViewYaw = VR.Yaw;
	}
	A->Rebuild(World, NavCenter, CVarRadiusMetres.GetValueOnGameThread() * 100.f,
		1.f / FMath::Max(CVarScale.GetValueOnGameThread(), 1.f), CVarMinSize.GetValueOnGameThread(), Pawn, ChooseStyle(),
		ObsViewYaw + SmYaw, SmPitch);
	LastBuildCenter = NavCenter;
	LastRebuildAt = FPlatformTime::Seconds();
}

void FHandheldWorldModule::SetState(EMiniState NewState, APlayerController* PC)
{
	if (NewState == State)
	{
		return;
	}
	const EMiniState Old = State;
	State = NewState;
	MWM_LOG("state: %d -> %d (0 not held, 1 held, 2 in use)", (int32)Old, (int32)NewState);

	// Leaving the navigator layer: give the character back its controls.
	if (Old == EMiniState::InUse && PC)
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		GlobeYaw = FMath::UnwindDegrees(GlobeYaw);
		SmYaw = FMath::UnwindDegrees(SmYaw);
		ExitHoldUntil = FPlatformTime::Seconds() + 0.45; // turn back to the hand pose before shrinking
	}

	if (Old == EMiniState::NotHeld && NewState == EMiniState::Held)
	{
		bObsInit = false;
		BumpLevel = 1.f; // the equip toss: the miniature pops in with a swirl of snow (or a glitch burst)
		PoseScale = 0.f;
	}
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (NewState == EMiniState::InUse && PC)
	{
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		GlobeYaw = 0.f;
		UserTilt = 0.f;
		if (Pawn)
		{
			NavCenter = Pawn->GetActorLocation();
		}
	}
	if (NewState == EMiniState::Held && Pawn)
	{
		NavCenter = Pawn->GetActorLocation();
	}
	if (NewState == EMiniState::NotHeld)
	{
		if (AHandheldWorldActor* A = MiniActor.Get())
		{
			A->SetActorHiddenInGame(true);
		}
	}
	else
	{
		if (!MiniActor.IsValid() || Old == EMiniState::NotHeld)
		{
			RebuildNow(PC ? PC->GetWorld() : nullptr);
		}
		if (AHandheldWorldActor* A = MiniActor.Get())
		{
			A->SetActorHiddenInGame(false);
		}
	}
}

void FHandheldWorldModule::GiveTool(APlayerController* PC)
{
	AFGCharacterPlayer* Char = PC ? Cast<AFGCharacterPlayer>(PC->GetPawn()) : nullptr;
	UFGInventoryComponent* Inv = Char ? Char->GetInventory() : nullptr;
	if (!Inv)
	{
		return;
	}
	const TSubclassOf<UFGItemDescriptor> Desc = UHandheldDescriptor::StaticClass();
	if (Inv->HasItems(Desc, 1))
	{
		MWM_LOG("player already has the miniature tool");
		return;
	}
	const FInventoryStack Stack(1, Desc);
	const int32 Added = Inv->AddStack(Stack, false);
	MWM_LOG("gave the miniature tool to the player (added=%d)", Added);
	if (Added <= 0)
	{
		// Inventory is full: drop it at the player's feet instead so it can be picked up.
		const FVector Feet = Char->GetActorLocation() + Char->GetActorForwardVector() * 120.f;
		AFGItemPickup_Spawnable::CreateItemDrop(Char->GetWorld(), Stack, Feet, FRotator::ZeroRotator);
		MWM_LOG("inventory full: dropped the miniature tool on the ground in front of the player");
	}
}

float FHandheldWorldModule::UpdateBump(APlayerController* PC, float DeltaTime)
{
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	FVector ViewLoc;
	FRotator ViewRot;
	PC->GetPlayerViewPoint(ViewLoc, ViewRot);
	const FVector Vel = Pawn ? Pawn->GetVelocity() : FVector::ZeroVector;
	float Raw = 0.f;
	if (bHavePrev && DeltaTime > KINDA_SMALL_NUMBER)
	{
		const float Accel = (Vel - PrevVelocity).Size() / DeltaTime;                       // cm/s^2
		const float Look = (FMath::Abs(FMath::FindDeltaAngleDegrees(PrevViewRot.Yaw, ViewRot.Yaw))
			+ FMath::Abs(FMath::FindDeltaAngleDegrees(PrevViewRot.Pitch, ViewRot.Pitch))) / DeltaTime; // deg/s
		Raw = FMath::Clamp(Accel / 1500.f + Look / 240.f, 0.f, 1.f);
	}
	PrevVelocity = Vel;
	PrevViewRot = ViewRot;
	bHavePrev = true;
	BumpLevel = FMath::Max(Raw, BumpLevel * FMath::Exp(-4.f * DeltaTime));
	return BumpLevel;
}

bool FHandheldWorldModule::Tick(float DeltaTime)
{
	UWorld* World = FindPlayableWorld();
	if (!World)
	{
		return true;
	}
	APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!PC || !Pawn)
	{
		return true;
	}
	const double Now = FPlatformTime::Seconds();

	if (TrackedWorld.Get() != World)
	{
		// New world (or first one): reset everything and wait for the save to stream in.
		if (State == EMiniState::InUse)
		{
			PC->SetIgnoreMoveInput(false);
			PC->SetIgnoreLookInput(false);
		}
		TrackedWorld = World;
		WorldSeenAt = Now;
		State = EMiniState::NotHeld;
		bForced = false;
		bGranted = false;
		LastUsePress = AHandheldTool::UsePressCount;
		LastStylePress = AHandheldTool::StylePressCount;
		MiniActor.Reset();
		bHavePrev = false;
		MWM_LOG("playable world detected: %s", *World->GetName());
		return true;
	}
	if (Now - WorldSeenAt < 25.0)
	{
		return true;
	}
	if (!bGranted && CVarGrant.GetValueOnGameThread() != 0)
	{
		bGranted = true; // once per world
		GiveTool(PC);
	}
	if (CVarAutoHold.GetValueOnGameThread() != 0 && WorldSeenAt > 0.0 && !MiniActor.IsValid() && State == EMiniState::NotHeld)
	{
		WorldSeenAt = -1.0; // only auto-hold once per world
		bForced = true;
		SetState(EMiniState::Held, PC);
	}

	// The tool: held while it is the equipped arms item; primary fire toggles the navigator layer.
	const AFGCharacterPlayer* Char = Cast<AFGCharacterPlayer>(Pawn);
	const bool bToolEquipped = Char && Cast<AHandheldTool>(Char->GetEquipmentInSlot(EEquipmentSlot::ES_ARMS)) != nullptr;
	if (bToolEquipped && State == EMiniState::NotHeld)
	{
		bForced = false;
		SetState(EMiniState::Held, PC);
	}
	else if (!bToolEquipped && State != EMiniState::NotHeld && !bForced)
	{
		SetState(EMiniState::NotHeld, PC);
	}
	if (AHandheldTool::UsePressCount != LastUsePress)
	{
		LastUsePress = AHandheldTool::UsePressCount;
		if (bToolEquipped)
		{
			SetState(State == EMiniState::InUse ? EMiniState::Held : EMiniState::InUse, PC);
		}
	}

	if (AHandheldTool::StylePressCount != LastStylePress)
	{
		LastStylePress = AHandheldTool::StylePressCount;
		if (bToolEquipped)
		{
			StyleOverride = ChooseStyle() == EMiniStyle::Globe ? 2 : 1;
			RebuildNow(World);
		}
	}

	// Debug keys. F9 (style) always works; F7/F8 only with miniworld.debugkeys 1.
	if (CVarDebugKeys.GetValueOnGameThread() != 0)
	{
		if (Pressed(PC, CVarKeyHeld.GetValueOnGameThread()))
		{
			bForced = (State == EMiniState::NotHeld);
			SetState(State == EMiniState::NotHeld ? EMiniState::Held : EMiniState::NotHeld, PC);
		}
		if (Pressed(PC, CVarKeyUse.GetValueOnGameThread()))
		{
			SetState(State == EMiniState::InUse ? EMiniState::Held : EMiniState::InUse, PC);
		}
	}
	if (Pressed(PC, CVarKeyBase.GetValueOnGameThread()))
	{
		BaseDesign = (BaseDesign + 1) % AHandheldWorldActor::NumBaseDesigns;
		MWM_LOG("base design = %d", BaseDesign);
		if (State != EMiniState::NotHeld)
		{
			RebuildNow(World);
		}
	}
	if (Pressed(PC, CVarKeyStyle.GetValueOnGameThread()))
	{
		StyleOverride = (StyleOverride + 1) % 3;
		MWM_LOG("style override = %d (0 auto, 1 globe, 2 hologram)", StyleOverride);
		if (State != EMiniState::NotHeld)
		{
			RebuildNow(World);
		}
	}

	AHandheldWorldActor* A = MiniActor.Get();
	if (State == EMiniState::NotHeld || !A)
	{
		return true;
	}

	const float Radius = CVarRadiusMetres.GetValueOnGameThread() * 100.f;
	FVector ViewLoc;
	FRotator ViewRot;
	PC->GetPlayerViewPoint(ViewLoc, ViewRot);
	float NavBump = 0.f;

	const bool bUseNow = State == EMiniState::InUse;
	const float TargetYaw = bUseNow ? GlobeYaw : 0.f;
	const float TargetPitch = bUseNow ? 28.f - UserTilt : (ChooseStyle() == EMiniStyle::Hologram ? 89.f : 8.f);
	if (!bObsInit)
	{
		SmYaw = TargetYaw;
		SmPitch = TargetPitch;
		bObsInit = true;
	}
	SmYaw = FMath::FInterpTo(SmYaw, TargetYaw, DeltaTime, 7.f);
	SmPitch = FMath::FInterpTo(SmPitch, TargetPitch, DeltaTime, 7.f);
	const bool bObsMoving = FMath::Abs(SmYaw - TargetYaw) > 0.5f || FMath::Abs(SmPitch - TargetPitch) > 0.5f;

	if (State == EMiniState::Held)
	{
		// The map follows the character, and refreshes after a while or a long walk.
		NavCenter = Pawn->GetActorLocation();
		const float Refresh = CVarRefresh.GetValueOnGameThread();
		const bool bFar = FVector::Dist2D(NavCenter, LastBuildCenter) > Radius * 0.3f;
		const bool bTurned = FMath::Abs(FMath::FindDeltaAngleDegrees(ObsViewYaw, ViewRot.Yaw)) > 0.4f;
		const bool bMoved = FVector::Dist(NavCenter, LastBuildCenter) > Radius * 0.004f;
		if (bFar || ((bTurned || bMoved || bObsMoving) && Now - LastRebuildAt > 0.033) || (Refresh > 0.f && Now - LastRebuildAt > Refresh))
		{
			RebuildNow(World);
		}
	}
	else // InUse: movement input navigates the miniature; the character stays where it is.
	{
		FVector2D In(0.f, 0.f);
		if (PC->IsInputKeyDown(EKeys::W)) In.Y += 1.f;
		if (PC->IsInputKeyDown(EKeys::S)) In.Y -= 1.f;
		if (PC->IsInputKeyDown(EKeys::D)) In.X += 1.f;
		if (PC->IsInputKeyDown(EKeys::A)) In.X -= 1.f;
		float MX = 0.f, MY = 0.f;
		PC->GetInputMouseDelta(MX, MY);

		GlobeYaw += MX * 0.3f;
		UserTilt = FMath::Clamp(UserTilt + MY * CVarMouseTilt.GetValueOnGameThread(), -60.f, 25.f);
		if (!In.IsNearlyZero())
		{
			// "Forward" is whatever world direction currently appears to point away from you.
			const float Heading = FMath::DegreesToRadians(ViewRot.Yaw + GlobeYaw);
			const FVector Fwd(FMath::Cos(Heading), FMath::Sin(Heading), 0.f);
			const FVector Right(-Fwd.Y, Fwd.X, 0.f);
			NavCenter += (Fwd * In.Y + Right * In.X).GetSafeNormal() * Radius * CVarNavSpeed.GetValueOnGameThread() * DeltaTime;
		}
		NavBump = FMath::Clamp(In.Size() * 0.7f + (FMath::Abs(MX) + FMath::Abs(MY)) * 0.15f, 0.f, 1.f);

		const bool bChanging = !In.IsNearlyZero() || FMath::Abs(MX) + FMath::Abs(MY) > 0.f || bObsMoving;
		if (Now - LastRebuildAt > (bChanging ? 0.f : 0.1)) // full-rate picture while navigating
		{
			RebuildNow(World);
		}
	}

	// Pose offsets are camera-relative (cm). Tilt 90 = the map faces the eye, 0 = edge-on.
	float TDist = 50.f, TRight = 20.f, TUp = -20.f, TScale = 0.30f, TTilt = -15.f;
	if (State == EMiniState::InUse || Now < ExitHoldUntil)
	{
		if (ChooseStyle() == EMiniStyle::Globe)
		{
			TDist = 95.f; TRight = 0.f; TUp = -2.f; TScale = 1.15f; TTilt = 0.f;
		}
		else
		{
			TDist = 70.f; TRight = 0.f; TUp = 0.f; TScale = 1.0f; TTilt = 0.f;
		}
	}
	if (!bPoseInit)
	{
		PoseDist = TDist; PoseRight = TRight; PoseUp = TUp; PoseScale = TScale; PoseTilt = TTilt;
		bPoseInit = true;
	}
	const float Speed = 7.f;
	PoseDist = FMath::FInterpTo(PoseDist, TDist, DeltaTime, Speed);
	PoseRight = FMath::FInterpTo(PoseRight, TRight, DeltaTime, Speed);
	PoseUp = FMath::FInterpTo(PoseUp, TUp, DeltaTime, Speed);
	PoseScale = FMath::FInterpTo(PoseScale, TScale, DeltaTime, Speed);
	PoseTilt = FMath::FInterpTo(PoseTilt, TTilt, DeltaTime, Speed);

	const FQuat Cam = ViewRot.Quaternion();
	const float Bump = FMath::Max(UpdateBump(PC, DeltaTime), NavBump);
	FVector CamLoc = ViewLoc + Cam.RotateVector(FVector(PoseDist, PoseRight, PoseUp));
	FVector Loc = CamLoc;

	// In the hand: hover just above the right palm of the first-person arms, blending to the camera pose in use.
	PoseUse = FMath::FInterpTo(PoseUse, (State == EMiniState::InUse || Now < ExitHoldUntil) ? 1.f : 0.f, DeltaTime, Speed);
	if (const AFGCharacterPlayer* PlayerChar = Cast<AFGCharacterPlayer>(Pawn))
	{
		if (USkeletalMeshComponent* Arms = PlayerChar->GetMesh1P())
		{
			if (!bHandSearched)
			{
				bHandSearched = true;
				FString Candidates;
				for (int32 i = 0; i < Arms->GetNumBones(); ++i)
				{
					const FName B = Arms->GetBoneName(i);
					const FString L = B.ToString().ToLower();
					if (L.Contains(TEXT("hand")) || L.Contains(TEXT("palm")))
					{
						Candidates += B.ToString() + TEXT(" ");
						if (L == TEXT("hand_r")) // the arms' real right hand bone (not the ik_ helpers)
						{
							HandBone = B;
						}
					}
				}
				MWM_LOG("1P arms: %d bones; hand-ish bones: %s | chosen right hand: %s", Arms->GetNumBones(), *Candidates, *HandBone.ToString());
			}
			if (!HandBone.IsNone())
			{
				const FVector Hand = Arms->GetBoneLocation(HandBone, EBoneSpaces::WorldSpace);
				const FVector HandLoc = Hand + Cam.RotateVector(FVector(6.f, 0.f, 11.f));
				Loc = FMath::Lerp(HandLoc, CamLoc, PoseUse);
			}
		}
	}
	if (A->GetGlitchLevel() > 0.05f)
	{
		Loc += FMath::VRand() * A->GetGlitchLevel() * 1.5f * PoseScale; // static jolts: the hologram shudders
	}
	// Map "up" on screen = the direction you are facing (turned by the globe spin while navigating).
	const FQuat Tilt = FRotator(PoseTilt * CVarTiltSign.GetValueOnGameThread(), 0.f, 0.f).Quaternion();
	A->SetActorLocationAndRotation(Loc, Cam * Tilt);
	A->SetActorScale3D(FVector(PoseScale));
	A->TickEffects(DeltaTime, Bump);
	return true;
}

IMPLEMENT_MODULE(FHandheldWorldModule, HandheldWorld)

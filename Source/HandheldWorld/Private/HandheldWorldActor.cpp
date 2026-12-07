#include "HandheldWorldActor.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/PlatformTime.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<float> CVarDiscRoll(TEXT("miniworld.discroll"), 90.f, TEXT("Roll of the picture inside the globe, degrees."));

DEFINE_LOG_CATEGORY_STATIC(LogHandheldWorld, Log, All);
#define MW_LOG(Fmt, ...) UE_LOG(LogHandheldWorld, Display, TEXT("MINIWORLD| " Fmt), ##__VA_ARGS__)

namespace
{
	constexpr int32 NumFlakes = 450;
	constexpr float FlakeSize = 0.8f;
	constexpr float CaptureFov = 45.f;
	constexpr float ObserverDistanceFactor = 2.75f;

	void SetupInstanced(UInstancedStaticMeshComponent* C, USceneComponent* Root, int32 CustomFloats)
	{
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->bCastDynamicShadow = false;
		C->bAffectDistanceFieldLighting = false;
		C->SetCanEverAffectNavigation(false);
		C->NumCustomDataFloats = CustomFloats;
		C->SetupAttachment(Root);
	}

	void AddColoured(UInstancedStaticMeshComponent* Comp, const TArray<FTransform>& Transforms, const TArray<FLinearColor>& Colours)
	{
		if (!Comp || Transforms.Num() == 0)
		{
			return;
		}
		const int32 Start = Comp->GetInstanceCount();
		Comp->AddInstances(Transforms, false, false, false);
		for (int32 i = 0; i < Colours.Num() && i < Transforms.Num(); ++i)
		{
			Comp->SetCustomDataValue(Start + i, 0, Colours[i].R, false);
			Comp->SetCustomDataValue(Start + i, 1, Colours[i].G, false);
			Comp->SetCustomDataValue(Start + i, 2, Colours[i].B, false);
		}
		Comp->MarkRenderStateDirty();
	}
}

AHandheldWorldActor::AHandheldWorldActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);

	BasePivot = CreateDefaultSubobject<USceneComponent>(TEXT("BasePivot"));
	BasePivot->SetMobility(EComponentMobility::Movable);
	BasePivot->SetupAttachment(Root);
	DiscComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Disc"));
	DiscComp->SetMobility(EComponentMobility::Movable);
	DiscComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DiscComp->SetCastShadow(false);
	DiscComp->SetupAttachment(Root);
	BaseComp = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Base"));
	SetupInstanced(BaseComp, Root, 3);

	MarkerComp = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Marker"));
	SetupInstanced(MarkerComp, Root, 3);
	SnowComp = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Snow"));
	SetupInstanced(SnowComp, Root, 3);

	GlassComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Glass"));
	GlassComp->SetMobility(EComponentMobility::Movable);
	GlassComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GlassComp->SetCastShadow(false);
	GlassComp->SetupAttachment(Root);
	GlassComp->SetVisibility(false);

	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(Root);
	Capture->SetUsingAbsoluteLocation(true);
	Capture->SetUsingAbsoluteRotation(true);
	Capture->SetUsingAbsoluteScale(true);
	Capture->ProjectionType = ECameraProjectionMode::Perspective;
	Capture->FOVAngle = CaptureFov;
	Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;

}

void AHandheldWorldActor::ResetSnow()
{
	FlakePos.SetNum(NumFlakes);
	FlakeVel.SetNum(NumFlakes);
	FlakeRest.SetNum(NumFlakes);
	FlakeScale.SetNum(NumFlakes);
	for (int32 i = 0; i < NumFlakes; ++i)
	{
		const FVector2D Disc = FMath::RandPointInCircle(MiniRadius * 0.34f);
		FlakePos[i] = FVector(Disc.X, Disc.Y, -MiniRadius * FMath::FRandRange(0.89f, 0.93f));
		FlakeVel[i] = FVector::ZeroVector;
		FlakeRest[i] = 1.f; // starts settled on the floor
		FlakeScale[i] = FMath::FRandRange(0.5f, 1.5f);
	}
}

void AHandheldWorldActor::RespawnFlake(int32 i, const FVector& Down)
{
	const FVector Side = FVector::CrossProduct(Down, FVector(0.3f, 0.9f, 0.2f)).GetSafeNormal();
	const FVector Side2 = FVector::CrossProduct(Down, Side).GetSafeNormal();
	FlakePos[i] = -Down * MiniRadius * FMath::FRandRange(0.6f, 0.92f) + (Side * FMath::FRandRange(-1.f, 1.f) + Side2 * FMath::FRandRange(-1.f, 1.f)) * MiniRadius * 0.6f;
	FlakeVel[i] = FVector::ZeroVector;
	FlakeRest[i] = -1.f;
}

void AHandheldWorldActor::Rebuild(UWorld* World, const FVector& Center, float Radius, float Scale, float /*MinMiniSize*/, const APawn* Player, EMiniStyle Style, float ObsYawDeg, float ObsPitchDeg)
{
	if (!World)
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	CurrentStyle = Style;
	MiniRadius = Radius * Scale;
	const bool bGlobe = Style == EMiniStyle::Globe;

	if (!ViewMat)
	{
		ViewMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/HandheldWorld/Materials/M_MiniView.M_MiniView"));
		ColoredMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/HandheldWorld/Materials/M_MiniColored.M_MiniColored"));
		HoloMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/HandheldWorld/Materials/M_MiniHolo.M_MiniHolo"));
		BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/HandheldWorld/Materials/M_MiniBase.M_MiniBase"));
		SnowMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/HandheldWorld/Materials/M_MiniSnow.M_MiniSnow"));
		GlassMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/HandheldWorld/Materials/M_MiniGlass.M_MiniGlass"));

		ViewRT = NewObject<UTextureRenderTarget2D>(this);
		ViewRT->InitCustomFormat(CaptureRes, CaptureRes, PF_B8G8R8A8, false);
		ViewRT->UpdateResourceImmediate(true);
		Capture->TextureTarget = ViewRT;
		Capture->HiddenActors.AddUnique(this);

		if (ViewMat)
		{
			ViewMID = UMaterialInstanceDynamic::Create(ViewMat, this);
			ViewMID->SetTextureParameterValue(TEXT("View"), ViewRT);
			ViewMID->SetScalarParameterValue(TEXT("Level"), -1.0e7f);
			ViewMID->SetScalarParameterValue(TEXT("Brightness"), 1.f);
			ViewMID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.1f, 0.65f, 1.f)); // build gun hologram blue
		}
		if (HoloMat)
		{
			MarkerHoloMID = UMaterialInstanceDynamic::Create(HoloMat, this);
			MarkerHoloMID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(3.f, 1.3f, 0.15f)); // the game's orange
		}

		UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		DiscComp->SetStaticMesh(Plane);
		if (ViewMID)
		{
			DiscComp->SetMaterial(0, ViewMID);
		}
		BaseComp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		MarkerComp->SetStaticMesh(Cube);
		SnowComp->SetStaticMesh(Ball ? Ball : Cube);
		MW_LOG("assets: view=%s colored=%s holo=%s glass=%s | plane=%s cube=%s", ViewMat ? TEXT("ok") : TEXT("MISSING"),
			ColoredMat ? TEXT("ok") : TEXT("MISSING"), HoloMat ? TEXT("ok") : TEXT("MISSING"), GlassMat ? TEXT("ok") : TEXT("MISSING"),
			Plane ? TEXT("ok") : TEXT("MISSING"), Cube ? TEXT("ok") : TEXT("MISSING"));
	}

	const float Yaw = FMath::DegreesToRadians(ObsYawDeg);
	const float Pitch = FMath::DegreesToRadians(FMath::Clamp(ObsPitchDeg, 3.f, 89.f));
	const FVector Ahead(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.f);
	const float Dist = Radius * ObserverDistanceFactor;
	const FVector ObsPos = Center - Ahead * (FMath::Cos(Pitch) * Dist) + FVector(0.f, 0.f, FMath::Sin(Pitch) * Dist);
	ObsPitchTarget = FMath::RadiansToDegrees(Pitch);
	// Look-down angle: up 12 deg when level (horizon about a quarter up from the bottom), straight down from above.
	const float Look = FMath::DegreesToRadians(FMath::Lerp(-12.f, 90.f, FMath::Pow(FMath::RadiansToDegrees(Pitch) / 90.f, 1.5f)));
	const FVector Fwd = (Ahead * FMath::Cos(Look) + FVector(0.f, 0.f, -FMath::Sin(Look))).GetSafeNormal();
	Capture->SetWorldLocationAndRotation(ObsPos, FRotationMatrix::MakeFromX(Fwd).Rotator());
	Capture->CaptureScene();

	// Flat picture; in the globe it is a little smaller than the glass (radius 1.15 R).
	const float PicR = bGlobe ? MiniRadius * 1.05f : MiniRadius;
	UStaticMesh* PicMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PicMesh && DiscComp->GetStaticMesh() != PicMesh)
	{
		DiscComp->SetStaticMesh(PicMesh);
	}
	DiscComp->SetRelativeScale3D(FVector(2.f * PicR / 100.f));
	DiscComp->SetRelativeLocation(FVector::ZeroVector);
	DiscComp->SetRelativeRotation(FRotator(0.f, 0.f, CVarDiscRoll.GetValueOnGameThread()).Quaternion() * FRotator(90.f, 0.f, 0.f).Quaternion());
	if (ViewMID)
	{
		ViewMID->SetScalarParameterValue(TEXT("Holo"), bGlobe ? 0.f : 1.f);
		ViewMID->SetScalarParameterValue(TEXT("Cull"), 0.f);
	}

	MarkerComp->ClearInstances();
	UStaticMesh* Cube = MarkerComp->GetStaticMesh();
	if (Player && Cube)
	{
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd).GetSafeNormal();
		const FVector Up = FVector::CrossProduct(Fwd, Right);
		const FVector Rel = Player->GetActorLocation() - ObsPos;
		const float Depth = FVector::DotProduct(Rel, Fwd);
		const float TanHalf = FMath::Tan(FMath::DegreesToRadians(CaptureFov * 0.5f));
		if (Depth > 1.f)
		{
			const float Px = FMath::Clamp(FVector::DotProduct(Rel, Right) / (Depth * TanHalf), -1.f, 1.f) * PicR * 0.9f;
			const float Pz = FMath::Clamp(FVector::DotProduct(Rel, Up) / (Depth * TanHalf), -1.f, 1.f) * PicR * 0.9f;
			const FBoxSphereBounds BB = Cube->GetBounds();
			const FVector BlockSize = BB.BoxExtent * 2.f;
			auto Box = [&](const FVector& MiniCentre, const FVector& MiniSize)
			{
				const FVector S = MiniSize / BlockSize;
				return FTransform(FQuat::Identity, MiniCentre - BB.Origin * S, S);
			};
			const float Surf = 0.f;
			const float Stem = MiniRadius * 0.16f;
			TArray<FTransform> M;
			TArray<FLinearColor> MC;
			M.Add(Box(FVector(Surf - 0.6f, Px, Pz + Stem * 0.5f), FVector(0.8f, 0.8f, Stem)));
			MC.Add(FLinearColor(0.1f, 0.9f, 1.f));
			M.Add(Box(FVector(Surf - 0.6f, Px, Pz + Stem + 1.6f), FVector(3.2f, 3.2f, 3.2f)));
			MC.Add(FLinearColor(1.f, 1.f, 0.4f));
			AddColoured(MarkerComp, M, MC);
		}
	}
	if (bGlobe)
	{
		if (ColoredMat)
		{
			MarkerComp->SetMaterial(0, ColoredMat);
		}
	}
	else if (MarkerHoloMID)
	{
		MarkerComp->SetMaterial(0, MarkerHoloMID);
	}

	if (SnowComp->GetInstanceCount() == 0 && SnowComp->GetStaticMesh())
	{
		ResetSnow();
		const FBoxSphereBounds BB = SnowComp->GetStaticMesh()->GetBounds();
		const FVector BlockSize = BB.BoxExtent * 2.f;
		TArray<FTransform> F;
		TArray<FLinearColor> FC;
		for (int32 i = 0; i < NumFlakes; ++i)
		{
			const FVector S = FVector(FlakeSize * FlakeScale[i]) / BlockSize;
			F.Add(FTransform(FQuat::Identity, FlakePos[i] - BB.Origin * S, S));
			FC.Add(FLinearColor::White);
		}
		AddColoured(SnowComp, F, FC);
		if (ColoredMat)
		{
			SnowComp->SetMaterial(0, SnowMat ? SnowMat : ColoredMat);
		}
	}
	SnowComp->SetVisibility(bGlobe);

	UpdateBase(bGlobe);
	UpdateHoloBase(!bGlobe);

	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (bGlobe && Sphere && GlassMat)
	{
		GlassComp->SetStaticMesh(Sphere);
		GlassComp->SetMaterial(0, GlassMat);
		GlassComp->SetRelativeScale3D(FVector(MiniRadius * 1.15f / 50.f));
		GlassComp->SetRelativeLocation(FVector::ZeroVector);
		GlassComp->SetVisibility(true);
	}
	else
	{
		GlassComp->SetVisibility(false);
	}

	MW_LOG("captured (%s) yaw=%.0f pitch=%.0f around %s: radius=%.0f m (%.1f ms)", bGlobe ? TEXT("globe") : TEXT("hologram"),
		ObsYawDeg, ObsPitchDeg, *Center.ToCompactString(), Radius / 100.f, (FPlatformTime::Seconds() - T0) * 1000.0);
}

void AHandheldWorldActor::UpdateBase(bool bGlobe)
{
	const int32 Design = ((BaseDesign % NumBaseDesigns) + NumBaseDesigns) % NumBaseDesigns;
	if (Design != BuiltDesign || !FMath::IsNearlyEqual(BuiltRadius, MiniRadius, 0.05f))
	{
		for (UStaticMeshComponent* P : BaseParts)
		{
			if (P)
			{
				P->DestroyComponent();
			}
		}
		BaseParts.Reset();
		TwinkleParts.Reset();
		TwinkleScale.Reset();
		BuiltDesign = Design;
		BuiltRadius = MiniRadius;

		const float R = MiniRadius;
		const float Top = -1.0f * R;
		const float Drop = R * 0.14f;
		UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		const FString Xmas = TEXT("/Game/FactoryGame/Events/Christmas/");
		auto Mesh = [&](const FString& Path, UStaticMesh* Fallback)
		{
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *(Xmas + Path));
			return M ? M : Fallback;
		};
		UStaticMesh* OrnGold = Mesh(TEXT("Art/XmasWreath/SM_Ornament_Gold.SM_Ornament_Gold"), Ball);
		UStaticMesh* OrnRed = Mesh(TEXT("Art/XmasWreath/SM_Ornament_Red.SM_Ornament_Red"), Ball);
		UStaticMesh* OrnSilver = Mesh(TEXT("Art/XmasWreath/SM_Ornament_Silver.SM_Ornament_Silver"), Ball);
		UStaticMesh* Bow = Mesh(TEXT("Art/XmasWreath/SM_Bow.SM_Bow"), Ball);
		UStaticMesh* Star = Mesh(TEXT("Art/HubFicsmas/Mesh/SM_FicsmasStar_01.SM_FicsmasStar_01"), Ball);
		UStaticMesh* Wreath = Mesh(TEXT("Art/XmasWreath/SM_FicsmasWreath_02.SM_FicsmasWreath_02"), nullptr);
		UStaticMesh* Gift = Mesh(TEXT("Art/GiftPackaged/SM_SmallGift_01.SM_SmallGift_01"), Cyl);

		auto Metal = [&](const FLinearColor& Base, const FLinearColor& Etch, float EtchAmount, float Metallic, float TilesU, float TilesV)
		{
			UMaterialInstanceDynamic* M = BaseMat ? UMaterialInstanceDynamic::Create(BaseMat, this) : nullptr;
			if (M)
			{
				M->SetVectorParameterValue(TEXT("BaseColor"), Base);
				M->SetVectorParameterValue(TEXT("EtchColor"), Etch);
				M->SetScalarParameterValue(TEXT("EtchAmount"), EtchAmount);
				M->SetScalarParameterValue(TEXT("Metal"), Metallic);
				M->SetScalarParameterValue(TEXT("TilesU"), TilesU);
				M->SetScalarParameterValue(TEXT("TilesV"), TilesV);
			}
			return M;
		};
		auto Part = [&](UStaticMesh* M, UMaterialInterface* Mat, const FVector& Pos, const FVector& Size, const FRotator& Rot) -> UStaticMeshComponent*
		{
			if (!M)
			{
				return nullptr;
			}
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetMobility(EComponentMobility::Movable);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->SetStaticMesh(M);
			if (Mat)
			{
				C->SetMaterial(0, Mat);
			}
			const FBoxSphereBounds BB = M->GetBounds();
			const FVector Dim = BB.BoxExtent * 2.f;
			const bool bUniform = FMath::IsNearlyEqual(Size.X, Size.Y) && FMath::IsNearlyEqual(Size.Y, Size.Z);
			const FVector S = bUniform ? FVector(Size.X / FMath::Max(Dim.GetMax(), 1.f))
				: Size / FVector(FMath::Max(Dim.X, 1.f), FMath::Max(Dim.Y, 1.f), FMath::Max(Dim.Z, 1.f));
			C->SetupAttachment(BasePivot);
			C->RegisterComponent();
			C->SetRelativeScale3D(S);
			C->SetRelativeRotation(Rot);
			C->SetRelativeLocation(Pos - Rot.RotateVector(BB.Origin * S));
			BaseParts.Add(C);
			return C;
		};
		auto Disc = [&](UMaterialInterface* Mat, float Rad, float Height, float TopZ)
		{
			Part(Cyl, Mat, FVector(0.f, 0.f, TopZ - Height * 0.5f), FVector(Rad * 2.f, Rad * 2.f, Height), FRotator::ZeroRotator);
		};
		auto Uniform = [](float Size) { return FVector(Size); };
		auto FlatWreath = [&](float Dia, float Z)
		{
			if (!Wreath)
			{
				return;
			}
			const FVector Ext = Wreath->GetBounds().BoxExtent;
			const FRotator Flat = (Ext.X <= Ext.Y && Ext.X <= Ext.Z) ? FRotator(90.f, 0.f, 0.f)
				: (Ext.Y <= Ext.Z ? FRotator(0.f, 0.f, 90.f) : FRotator::ZeroRotator);
			Part(Wreath, nullptr, FVector(0.f, 0.f, Z), Uniform(Dia), Flat);
		};
		auto Twinkle = [&](UStaticMeshComponent* C)
		{
			if (C)
			{
				TwinkleParts.Add(C);
				TwinkleScale.Add(C->GetRelativeScale3D());
			}
		};
		auto Ring = [&](UStaticMesh* const* Meshes, int32 NumMeshes, int32 Count, float Rad, float Z, float Size)
		{
			for (int32 i = 0; i < Count; ++i)
			{
				const float Ang = 2.f * PI * i / Count;
				Twinkle(Part(Meshes[i % NumMeshes], nullptr, FVector(FMath::Cos(Ang) * Rad, FMath::Sin(Ang) * Rad, Z), Uniform(Size), FRotator::ZeroRotator));
			}
		};

		const FLinearColor Bronze(0.50f, 0.28f, 0.10f), BronzeDark(0.12f, 0.06f, 0.02f), Gold(0.95f, 0.68f, 0.15f);
		if (Design == 0)
		{
			UMaterialInterface* Body = Metal(Bronze, BronzeDark, 1.f, 0.85f, 14.f, 2.f);
			UMaterialInterface* Trim = Metal(Gold, Gold, 0.f, 1.f, 1.f, 1.f);
			UMaterialInstanceDynamic* TrimCut = Metal(Gold, Gold, 0.f, 1.f, 1.f, 1.f);
			if (TrimCut)
			{
				TrimCut->SetScalarParameterValue(TEXT("CutTop"), 1.f);
			}
			Disc(TrimCut, R * 0.64f, R * 0.06f + Drop, Top);
			const float T2 = Top - Drop;
			Disc(Body, R * 0.9f, R * 0.22f, T2 - R * 0.06f);
			Disc(Trim, R * 1.22f, R * 0.04f, T2 - R * 0.28f);
			Disc(Body, R * 1.2f, R * 0.14f, T2 - R * 0.32f);
			UStaticMesh* Orn[3] = { OrnGold, OrnRed, OrnSilver };
			FlatWreath(R * 2.4f, T2 - R * 0.32f + R * 0.03f);
			Ring(Orn, 3, 9, R * 1.1f, T2 - R * 0.32f + R * 0.1f, R * 0.17f);
			Part(Gift, nullptr, FVector(-R * 0.9f, R * 0.55f, T2 - R * 0.32f + R * 0.16f), Uniform(R * 0.22f), FRotator(0.f, 25.f, 0.f));
			Part(Gift, nullptr, FVector(-R * 0.9f, -R * 0.55f, T2 - R * 0.32f + R * 0.16f), Uniform(R * 0.22f), FRotator(0.f, -25.f, 0.f));
		}
		else if (Design == 1)
		{
			UMaterialInterface* Glaze = Metal(FLinearColor(0.92f, 0.88f, 0.78f), FLinearColor(0.75f, 0.12f, 0.1f), 1.f, 0.f, 16.f, 3.f);
			UMaterialInterface* Red = Metal(FLinearColor(0.6f, 0.04f, 0.04f), FLinearColor(0.6f, 0.04f, 0.04f), 0.f, 0.1f, 1.f, 1.f);
			UMaterialInterface* Trim = Metal(Gold, Gold, 0.f, 1.f, 1.f, 1.f);
			UMaterialInstanceDynamic* TrimCut = Metal(Gold, Gold, 0.f, 1.f, 1.f, 1.f);
			if (TrimCut)
			{
				TrimCut->SetScalarParameterValue(TEXT("CutTop"), 1.f);
			}
			Disc(TrimCut, R * 0.64f, R * 0.05f + Drop, Top);
			const float T2 = Top - Drop;
			Disc(Glaze, R * 0.92f, R * 0.4f, T2 - R * 0.05f);
			Disc(Red, R * 0.94f, R * 0.07f, T2 - R * 0.2f);
			Disc(Trim, R * 1.05f, R * 0.05f, T2 - R * 0.45f);
			Part(Bow, nullptr, FVector(-R * 0.96f, 0.f, T2 - R * 0.235f), Uniform(R * 0.3f), FRotator(0.f, 180.f, 0.f));
			Part(Gift, nullptr, FVector(-R * 0.75f, R * 0.7f, T2 - R * 0.45f + R * 0.16f), Uniform(R * 0.2f), FRotator(0.f, 30.f, 0.f));
			Part(Gift, nullptr, FVector(-R * 0.75f, -R * 0.7f, T2 - R * 0.45f + R * 0.16f), Uniform(R * 0.2f), FRotator(0.f, -30.f, 0.f));
		}
		else
		{
			UMaterialInterface* Green = Metal(FLinearColor(0.04f, 0.2f, 0.07f), Gold, 1.f, 0.6f, 20.f, 3.f);
			UMaterialInterface* Trim = Metal(Gold, Gold, 0.f, 1.f, 1.f, 1.f);
			UMaterialInstanceDynamic* TrimCut = Metal(Gold, Gold, 0.f, 1.f, 1.f, 1.f);
			if (TrimCut)
			{
				TrimCut->SetScalarParameterValue(TEXT("CutTop"), 1.f);
			}
			Disc(TrimCut, R * 0.64f, R * 0.06f + Drop, Top);
			const float T2 = Top - Drop;
			Disc(Green, R * 0.92f, R * 0.3f, T2 - R * 0.06f);
			Disc(Trim, R * 1.08f, R * 0.05f, T2 - R * 0.36f);
			Disc(Green, R * 1.05f, R * 0.12f, T2 - R * 0.41f);
			Twinkle(Part(Star, nullptr, FVector(-R * 0.95f, 0.f, T2 - R * 0.2f), Uniform(R * 0.26f), FRotator(0.f, 0.f, 0.f)));
			Part(Gift, nullptr, FVector(-R * 0.8f, R * 0.5f, T2 - R * 0.53f + R * 0.1f), Uniform(R * 0.2f), FRotator(0.f, 20.f, 0.f));
			Part(Gift, nullptr, FVector(-R * 0.8f, -R * 0.5f, T2 - R * 0.53f + R * 0.1f), Uniform(R * 0.2f), FRotator(0.f, -20.f, 0.f));
		}
		MW_LOG("base design %d built (%d parts)", Design, BaseParts.Num());
	}
	for (UStaticMeshComponent* P : BaseParts)
	{
		if (P)
		{
			P->SetVisibility(bGlobe);
		}
	}
}

void AHandheldWorldActor::UpdateHoloBase(bool bHolo)
{
	if (bHolo && !FMath::IsNearlyEqual(HoloBuiltRadius, MiniRadius, 0.05f))
	{
		for (UStaticMeshComponent* P : HoloParts)
		{
			if (P)
			{
				P->DestroyComponent();
			}
		}
		HoloParts.Reset();
		HoloBuiltRadius = MiniRadius;
		const float R = MiniRadius;
		UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInstanceDynamic* Metal = BaseMat ? UMaterialInstanceDynamic::Create(BaseMat, this) : nullptr;
		if (Metal)
		{
			Metal->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.05f, 0.05f, 0.06f));
			Metal->SetScalarParameterValue(TEXT("EtchAmount"), 0.f);
			Metal->SetScalarParameterValue(TEXT("Metal"), 0.7f);
		}
		UMaterialInstanceDynamic* Ring = HoloMat ? UMaterialInstanceDynamic::Create(HoloMat, this) : nullptr;
		if (Ring)
		{
			Ring->SetVectorParameterValue(TEXT("Tint"), FLinearColor(3.f, 1.3f, 0.15f));
		}
		auto Add = [&](UMaterialInterface* Mat, float Rad, float Height, float CentreZ)
		{
			if (!Cyl)
			{
				return;
			}
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetMobility(EComponentMobility::Movable);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->SetStaticMesh(Cyl);
			if (Mat)
			{
				C->SetMaterial(0, Mat);
			}
			C->SetupAttachment(Root);
			C->RegisterComponent();
			C->SetRelativeScale3D(FVector(Rad * 2.f / 100.f, Rad * 2.f / 100.f, Height / 100.f));
			C->SetRelativeLocation(FVector(0.f, 0.f, CentreZ));
			HoloParts.Add(C);
		};
		Add(Metal, R * 0.3f, R * 0.1f, -R * 1.17f);       // the projector button
		Add(Ring, R * 0.31f, R * 0.025f, -R * 1.11f);     // its emitter ring
		Add(GlassMat, R * 0.22f, R * 0.95f, -R * 0.62f);  // the projection beam
	}
	for (UStaticMeshComponent* P : HoloParts)
	{
		if (P)
		{
			P->SetVisibility(bHolo);
		}
	}
}

void AHandheldWorldActor::TickEffects(float DeltaTime, float Bump)
{
	// The stand sits at world-down as the observer sees it: below at 0 deg, behind the picture at 90.
	StandPitch = FMath::FInterpTo(StandPitch, ObsPitchTarget, DeltaTime, 10.f);
	BasePivot->SetRelativeRotation(FRotator(StandPitch, 0.f, 0.f));
	const float TwinkleT = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	for (int32 i = 0; i < TwinkleParts.Num(); ++i)
	{
		if (TwinkleParts[i])
		{
			TwinkleParts[i]->SetRelativeScale3D(TwinkleScale[i] * (1.f + 0.14f * FMath::Sin(TwinkleT * 3.f + i * 1.9f)));
		}
	}

	// The picture faces the camera and is sized to the glass outline, which perspective makes larger.
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (PC && PC->PlayerCameraManager && CurrentStyle == EMiniStyle::Globe && DiscComp->GetStaticMesh())
	{
		const float D = FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation());
		const float Rw = 1.15f * MiniRadius * GetActorScale3D().X;
		const float F = D > Rw * 1.2f ? FMath::Min(D / FMath::Sqrt(D * D - Rw * Rw), 1.3f) : 1.3f;
		DiscComp->SetRelativeScale3D(FVector(2.f * MiniRadius * 1.05f * F / 100.f));
		MarkerComp->SetRelativeScale3D(FVector(F));
		const FVector ToCam = GetActorQuat().UnrotateVector(PC->PlayerCameraManager->GetCameraLocation() - GetActorLocation()).GetSafeNormal();
		const FQuat Face = FQuat::FindBetweenNormals(FVector(-1.f, 0.f, 0.f), ToCam);
		const FQuat BaseRot = FRotator(0.f, 0.f, CVarDiscRoll.GetValueOnGameThread()).Quaternion() * FRotator(90.f, 0.f, 0.f).Quaternion();
		DiscComp->SetRelativeRotation(Face * BaseRot);
		MarkerComp->SetRelativeRotation(Face);
	}

	if (CurrentStyle == EMiniStyle::Hologram)
	{
		GlitchLevel = FMath::FInterpTo(GlitchLevel, Bump, DeltaTime, Bump > GlitchLevel ? 40.f : 5.f);
		if (ViewMID)
		{
			ViewMID->SetScalarParameterValue(TEXT("Glitch"), GlitchLevel);
		}
		if (MarkerHoloMID)
		{
			MarkerHoloMID->SetScalarParameterValue(TEXT("Glitch"), GlitchLevel);
		}
		return;
	}
	if (ViewMID)
	{
		ViewMID->SetScalarParameterValue(TEXT("Glitch"), 0.f);
	}

	// Globe: simulate snow in actor-local space. "Down" is world down expressed in the globe's frame, so the
	// snow falls the right way however the globe is tilted or turned.
	if (FlakePos.Num() != NumFlakes || SnowComp->GetInstanceCount() != NumFlakes || !SnowComp->GetStaticMesh())
	{
		return;
	}
	const FVector Down = GetActorQuat().UnrotateVector(FVector(0.f, 0.f, -1.f));
	const float R = MiniRadius;
	TArray<FTransform> Out;
	Out.Reserve(NumFlakes);
	const FBoxSphereBounds BB = SnowComp->GetStaticMesh()->GetBounds();
	const FVector BlockSize = BB.BoxExtent.IsNearlyZero() ? FVector(100.f) : BB.BoxExtent * 2.f;
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	const FVector Side = FVector::CrossProduct(Down, FVector(0.3f, 0.9f, 0.2f)).GetSafeNormal();
	const FVector Side2 = FVector::CrossProduct(Down, Side).GetSafeNormal();

	for (int32 i = 0; i < NumFlakes; ++i)
	{
		FVector& P = FlakePos[i];
		FVector& V = FlakeVel[i];
		if (Bump > 0.12f)
		{
			FlakeRest[i] = -1.f; // a shake lifts settled snow and swirls it
			V += (FMath::VRand() - Down * 0.15f) * Bump * 200.f * DeltaTime;
		}
		if (FlakeRest[i] <= 0.f)
		{
			V += Down * 6.f * DeltaTime;
			V += (Side * FMath::Sin(Now * 1.3f + i) + Side2 * FMath::Cos(Now * 0.9f + i * 1.7f)) * 2.f * DeltaTime;
			V *= FMath::Max(0.f, 1.f - 1.2f * DeltaTime);
			P += V * DeltaTime;
			const float Floor = R * (0.89f + 0.04f * FlakeScale[i] / 1.5f);
			float Depth = FVector::DotProduct(P, Down);
			if (Depth > Floor)
			{
				// Settle on the floor, sliding inward so the snow stays inside the glass.
				FVector Lateral = P - Down * Depth;
				const float MaxLat = FMath::Sqrt(FMath::Max(R * R * 0.94f - Floor * Floor, 0.f));
				if (Lateral.SizeSquared() > MaxLat * MaxLat)
				{
					Lateral = Lateral.GetSafeNormal() * MaxLat * FMath::FRandRange(0.5f, 1.f);
				}
				P = Lateral + Down * Floor;
				V = FVector::ZeroVector;
				FlakeRest[i] = 1.f; // rests until shaken
			}
			else if (P.SizeSquared() > FMath::Square(R * 0.97f))
			{
				P = P.GetSafeNormal() * R * 0.95f; // bounce off the glass
				V = -V * 0.3f;
			}
		}
		const FVector S = FVector(FlakeSize * FlakeScale[i]) / BlockSize;
		Out.Add(FTransform(FQuat::Identity, P - BB.Origin * S, S));
	}
	SnowComp->BatchUpdateInstancesTransforms(0, Out, false, true, true);
}

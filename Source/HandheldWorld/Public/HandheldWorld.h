#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Containers/Ticker.h"

class AHandheldWorldActor;
class APlayerController;

/** How the miniature is being used. */
enum class EMiniState : uint8
{
	NotHeld, // hidden
	Held,    // small, floating in the player's hand
	InUse    // navigator layer: the character stays put, movement input navigates the miniature
};

class FHandheldWorldModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	bool Tick(float DeltaTime);
	UWorld* FindPlayableWorld() const;
	void RebuildNow(UWorld* World);
	void SetState(EMiniState NewState, APlayerController* PC);
	float UpdateBump(APlayerController* PC, float DeltaTime);
	void GiveTool(APlayerController* PC);

	FTSTicker::FDelegateHandle TickHandle;
	TArray<IConsoleObject*> Commands;

	TWeakObjectPtr<UWorld> TrackedWorld;
	TWeakObjectPtr<AHandheldWorldActor> MiniActor;
	double WorldSeenAt = 0.0;
	double LastRebuildAt = 0.0;

	EMiniState State = EMiniState::NotHeld;
	bool bForced = false;        // held via debug key/command rather than by equipping the tool
	bool bGranted = false;       // the tool item was handed to the player this world
	float ZoomTarget = 1.f, ZoomMul = 1.f; // scroll / +- zoom of the radius shown
	int32 SavedHotbar = -1;
	FDelegateHandle WorldInitHandle;
	FDelegateHandle TickStartHandle;
	int32 LastUsePress = 0;      // copy of AHandheldTool::UsePressCount
	int32 BaseDesign = 0;    // globe base design, F10 cycles
	bool bShowMarker = true; // position marker in the globe, F11 toggles

	// Navigation (in use)
	FVector NavCenter = FVector::ZeroVector;
	FVector LastBuildCenter = FVector::ZeroVector;
	float GlobeYaw = 0.f; // degrees
	float UserTilt = 0.f; // degrees the observer drops toward the horizon (mouse up/down)
	float ObsViewYaw = 0.f;
	float SmYaw = 0.f, SmPitch = 8.f; // smoothed observer yaw offset and pitch
	bool bObsInit = false;
	double ExitHoldUntil = 0.0;

	// Smoothed pose
	float PoseDist = 0.f, PoseRight = 0.f, PoseUp = 0.f, PoseScale = 0.f, PoseTilt = 0.f;
	bool bPoseInit = false;
	float PoseUse = 0.f;       // 0 = in the hand, 1 = navigator pose in front of the camera
	FName HandBone;            // right hand bone of the first-person arms, found once
	bool bHandSearched = false;

	// Bump detection
	FVector PrevVelocity = FVector::ZeroVector;
	FRotator PrevViewRot = FRotator::ZeroRotator;
	bool bHavePrev = false;
	float BumpLevel = 0.f;
};

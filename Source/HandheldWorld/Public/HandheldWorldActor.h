#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HandheldWorldActor.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class USceneComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class APawn;

/** Miniature of the world: a live capture shown on a disc inside a FICSMAS snow globe. */
UCLASS(NotBlueprintable, Transient)
class AHandheldWorldActor : public AActor
{
	GENERATED_BODY()

public:
	AHandheldWorldActor();

	/** Re-capture around Center from an observer at the given yaw/pitch (degrees). */
	void Rebuild(UWorld* World, const FVector& Center, float Radius, float Scale, float MinMiniSize, const APawn* Player, float ObsYawDeg, float ObsPitchDeg, float Zoom = 1.f);

	/** Per-frame effects: stand tilt, twinkle, snow movement. Bump is 0..1. */
	void TickEffects(float DeltaTime, float Bump);

	/** Chooses the globe base design (wraps around). */
	void SetBaseDesign(int32 Design) { BaseDesign = Design; }
	void SetMarkerVisible(bool bVisible);
	static constexpr int32 NumBaseDesigns = 3;

	/** Radius of the disc in actor-local units (after the last rebuild). */
	float GetMiniRadius() const { return MiniRadius; }

private:
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> DiscComp;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ViewMID;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> BaseComp;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> MarkerComp;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> SnowComp;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> GlassComp;

	UPROPERTY(Transient)
	TObjectPtr<USceneCaptureComponent2D> Capture;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> ViewRT;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> ColoredMat;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> ViewMat;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> GlassMat;

	void ResetSnow();
	void RespawnFlake(int32 i, const FVector& Down);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SnowMat;
	TArray<float> FlakeRest;
	TArray<float> FlakeScale;
	void UpdateBase();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> BaseParts;
	TArray<TObjectPtr<UStaticMeshComponent>> TwinkleParts;
	TArray<FVector> TwinkleScale;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> BaseMat;
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> BasePivot;
	float ObsPitchTarget = 15.f;
	float StandPitch = 15.f;
	int32 BaseDesign = 0;
	int32 BuiltDesign = -1;
	float BuiltRadius = 0.f;

	float MiniRadius = 40.f;
	int32 CaptureRes = 512;

	TArray<FVector> FlakePos;
	TArray<FVector> FlakeVel;
};

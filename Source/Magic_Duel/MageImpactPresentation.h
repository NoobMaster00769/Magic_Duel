#pragma once

#include "Camera/CameraModifier.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "Subsystems/WorldSubsystem.h"
#include "MageImpactPresentation.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UNiagaraSystem;
class USkeletalMeshComponent;

// Timing is measured in seconds; envelope curves use normalized time from zero to one.
UCLASS(BlueprintType)
class MAGIC_DUEL_API UMageImpactProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UMageImpactProfile();

	UPROPERTY(EditAnywhere, Category="Trigger", meta=(ClampMin="0", ClampMax="0.3"))
	float BeatDelay = 0.0f;
	UPROPERTY(EditAnywhere, Category="Trigger", meta=(ClampMin="0", ClampMax="2000", Units="cm"))
	float FullStrengthRadius = 400.0f;
	UPROPERTY(EditAnywhere, Category="Trigger", meta=(ClampMin="100", ClampMax="4000", Units="cm"))
	float OuterRadius = 1300.0f;
	UPROPERTY(EditAnywhere, Category="Trigger", meta=(ClampMin="0.05", ClampMax="1.0"))
	float MinimumInterval = 0.22f;
	UPROPERTY(EditAnywhere, Category="Trigger", meta=(ClampMin="0", ClampMax="10"))
	int32 Priority = 1;

	UPROPERTY(EditAnywhere, Category="Hit Stop", meta=(ClampMin="0", ClampMax="0.15", Units="s"))
	float HitStopSeconds = 0.05f;
	UPROPERTY(EditAnywhere, Category="Hit Stop", meta=(ClampMin="0", ClampMax="2000", Units="cm"))
	float PoseHoldRadius = 1200.0f;
	UPROPERTY(EditAnywhere, Category="Hit Stop")
	bool bHoldCharacterPoses = true;
	UPROPERTY(EditAnywhere, Category="Hit Stop")
	bool bHoldImpactParticles = true;

	UPROPERTY(EditAnywhere, Category="Camera Shake", meta=(ClampMin="0", ClampMax="0.3", Units="s"))
	float ShakeDelay = 0.0f;
	UPROPERTY(EditAnywhere, Category="Camera Shake", meta=(ClampMin="0", ClampMax="0.7", Units="s"))
	float ShakeSeconds = 0.24f;
	UPROPERTY(EditAnywhere, Category="Camera Shake", meta=(ClampMin="0", ClampMax="24", Units="cm"))
	FVector ShakeLocation = FVector(2.0, 5.0, 4.0);
	UPROPERTY(EditAnywhere, Category="Camera Shake", meta=(ClampMin="0", ClampMax="5", Units="deg"))
	FRotator ShakeRotation = FRotator(1.5, 1.0, 0.4);
	UPROPERTY(EditAnywhere, Category="Camera Shake", meta=(ClampMin="1", ClampMax="30", Units="Hz"))
	float ShakeFrequency = 15.0f;
	UPROPERTY(EditAnywhere, Category="Camera Shake")
	FRuntimeFloatCurve ShakeEnvelope;
	// A sharp impact silhouette can override the camera's motion blur for the cue's duration.
	UPROPERTY(EditAnywhere, Category="Camera Shake")
	bool bOverrideMotionBlur = true;
	UPROPERTY(EditAnywhere, Category="Camera Shake", meta=(ClampMin="0", ClampMax="1", EditCondition="bOverrideMotionBlur"))
	float MotionBlurAmount = 0.0f;

	UPROPERTY(EditAnywhere, Category="Camera Zoom", meta=(ClampMin="0", ClampMax="0.3", Units="s"))
	float ZoomDelay = 0.0f;
	UPROPERTY(EditAnywhere, Category="Camera Zoom", meta=(ClampMin="0", ClampMax="0.8", Units="s"))
	float ZoomSeconds = 0.28f;
	// Positive values punch in; negative values pull out.
	UPROPERTY(EditAnywhere, Category="Camera Zoom", meta=(ClampMin="-12", ClampMax="12", Units="deg"))
	float ZoomDegrees = 4.0f;
	UPROPERTY(EditAnywhere, Category="Camera Zoom")
	FRuntimeFloatCurve ZoomEnvelope;

	UPROPERTY(EditAnywhere, Category="Manga Frame")
	TObjectPtr<UMaterialInterface> FrameMaterialOverride;
	UPROPERTY(EditAnywhere, Category="Manga Frame", meta=(ClampMin="0", ClampMax="0.3", Units="s"))
	float FrameDelay = 0.0f;
	UPROPERTY(EditAnywhere, Category="Manga Frame", meta=(ClampMin="0", ClampMax="0.2", Units="s"))
	float FrameSeconds = 0.07f;
	UPROPERTY(EditAnywhere, Category="Manga Frame", meta=(ClampMin="0", ClampMax="1"))
	float FrameStrength = 0.5f;
	UPROPERTY(EditAnywhere, Category="Manga Frame")
	FRuntimeFloatCurve FrameEnvelope;
};

USTRUCT(BlueprintType)
struct FMageImpactCueEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Impact")
	TObjectPtr<UNiagaraSystem> System;
	UPROPERTY(EditAnywhere, Category="Impact")
	TObjectPtr<UMageImpactProfile> Profile;
};

UCLASS(BlueprintType)
class MAGIC_DUEL_API UMageImpactPresentationLibrary : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="Global")
	bool bEnabled = true;
	UPROPERTY(EditAnywhere, Category="Global", meta=(ClampMin="0", ClampMax="2"))
	float HitStopScale = 1.0f;
	UPROPERTY(EditAnywhere, Category="Global", meta=(ClampMin="0", ClampMax="2"))
	float ShakeScale = 1.0f;
	UPROPERTY(EditAnywhere, Category="Global", meta=(ClampMin="0", ClampMax="2"))
	float ZoomScale = 1.0f;
	UPROPERTY(EditAnywhere, Category="Global", meta=(ClampMin="0", ClampMax="1"))
	float FrameScale = 1.0f;
	UPROPERTY(EditAnywhere, Category="Global")
	TObjectPtr<UMaterialInterface> FrameMaterial;
	UPROPERTY(EditAnywhere, Category="Cues")
	TArray<FMageImpactCueEntry> Cues;

	const UMageImpactProfile* Find(const UNiagaraSystem* System) const;
};

// Alters the rendered view only, after the character camera and aim calculation.
UCLASS(Transient)
class MAGIC_DUEL_API UMageImpactCameraModifier : public UCameraModifier
{
	GENERATED_BODY()

public:
	bool TryStart(const UMageImpactProfile& Profile, const UMageImpactPresentationLibrary& Library, float Strength);
	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& POV) override;
	const UMageImpactProfile* GetActiveProfile() const;

private:
	UPROPERTY(Transient) TObjectPtr<const UMageImpactProfile> ActiveProfile;
	UPROPERTY(Transient) TObjectPtr<const UMageImpactPresentationLibrary> ActiveLibrary;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FrameInstance;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> FrameParent;
	double StartTime = -100.0;
	float ActiveDuration = 0.0f;
	float Intensity = 0.0f;
};

// One cosmetic hold coordinator per world, including each separate PIE client world.
UCLASS()
class MAGIC_DUEL_API UMageImpactPresentationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UMageImpactPresentationSubsystem();
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;
	// True when a cue has a presentation profile, even when its global switch is off.
	bool HandleCue(const UNiagaraSystem* System, const FVector& Origin, UNiagaraComponent* Burst);
	const UMageImpactPresentationLibrary* GetLibrary() const { return Library; }

private:
	struct FHold
	{
		double Until = 0.0;
		bool bWasPaused = false;
	};

	void PlayBeat(const UMageImpactProfile& Profile, const FVector& Origin, UNiagaraComponent* Burst);
	void HoldPresentation(const UMageImpactProfile& Profile, const FVector& Origin, UNiagaraComponent* Burst, float Strength);
	void ReleaseExpiredHolds();
	void ReleaseAllHolds();

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	TObjectPtr<UMageImpactPresentationLibrary> Library;
	TMap<TWeakObjectPtr<USkeletalMeshComponent>, FHold> HeldMeshes;
	TMap<TWeakObjectPtr<UNiagaraComponent>, FHold> HeldBursts;
	FTimerHandle ReleaseTimer;
};

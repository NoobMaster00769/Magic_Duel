#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MageAnimationData.generated.h"

class UAnimSequenceBase;
class UCurveFloat;
class UMageSpellData;

USTRUCT(BlueprintType)
struct FMageSpellAnimation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell") FGameplayTag SpellId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Clips") TObjectPtr<UAnimSequenceBase> Anticipation;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Clips") TObjectPtr<UAnimSequenceBase> Release;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Clips") TObjectPtr<UAnimSequenceBase> Recovery;
	// Used for quick attacks whose spell definition has no explicit windup.
	UPROPERTY(EditAnywhere, Category="Timing", meta=(ClampMin="0.0", ClampMax="1.0")) float QuickAnticipation = 0.12f;
	UPROPERTY(EditAnywhere, Category="Timing", meta=(ClampMin="0.1", ClampMax="0.9")) float ReleaseFraction = 0.42f;
	UPROPERTY(EditAnywhere, Category="Timing", meta=(ClampMin="0.0", ClampMax="0.2")) float BlendIn = 0.035f;
	UPROPERTY(EditAnywhere, Category="Timing", meta=(ClampMin="0.0", ClampMax="0.2")) float BlendOut = 0.065f;
	UPROPERTY(EditAnywhere, Category="Aim", meta=(ClampMin="0.0", ClampMax="1.0")) float AimCorrection = 0.7f;
};

// Additive pose controls only. Angles are degrees, translations centimetres, times seconds.
USTRUCT(BlueprintType)
struct FMageMovementPose
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category="Blend", meta=(ClampMin="0", ClampMax="1")) float Strength = 1.f;
	UPROPERTY(EditAnywhere, Category="Blend", meta=(ClampMin="0.01", ClampMax="0.3")) float Response = .065f;
	UPROPERTY(EditAnywhere, Category="Blend", meta=(ClampMin="0", ClampMax="1")) float ArmsWhileCasting = .12f;
	UPROPERTY(EditAnywhere, Category="Flight") float LaunchLean = 13.f;
	UPROPERTY(EditAnywhere, Category="Flight") float ForwardLean = 27.f;
	UPROPERTY(EditAnywhere, Category="Flight") float Bank = 22.f;
	UPROPERTY(EditAnywhere, Category="Flight") float KneeLift = 39.f;
	UPROPERTY(EditAnywhere, Category="Flight") float LegTrail = 19.f;
	UPROPERTY(EditAnywhere, Category="Flight") float ArmSpread = 30.f;
	UPROPERTY(EditAnywhere, Category="Flight") float HoverHeight = 3.2f;
	UPROPERTY(EditAnywhere, Category="Flight", meta=(ClampMin="0", ClampMax="3")) float HoverHz = .68f;
	UPROPERTY(EditAnywhere, Category="Flight") float DiveLean = 36.f;
	UPROPERTY(EditAnywhere, Category="Dash") float DriveLean = 38.f;
	UPROPERTY(EditAnywhere, Category="Dash") float ArmSweep = 42.f;
	UPROPERTY(EditAnywhere, Category="Dash") float Stride = 33.f;
	UPROPERTY(EditAnywhere, Category="Dash") float HipDrop = 14.f;
	UPROPERTY(EditAnywhere, Category="Dash") float Windup = 9.f;
	UPROPERTY(EditAnywhere, Category="Dash", meta=(ClampMin="0", ClampMax="1.5")) float FlashWeight = .89f;
	UPROPERTY(EditAnywhere, Category="Dash", meta=(ClampMin="0", ClampMax="1.5")) float ImpactWeight = 1.08f;
	UPROPERTY(EditAnywhere, Category="Dash", meta=(ClampMin="0", ClampMax="1.5")) float CometWeight = 1.f;
	UPROPERTY(EditAnywhere, Category="Dash", meta=(ClampMin="0", ClampMax="1")) float DodgeWeight = .34f;
	UPROPERTY(EditAnywhere, Category="Recovery") float BrakeLean = 12.f;
	UPROPERTY(EditAnywhere, Category="Recovery") float LandingDrop = 12.f;
	UPROPERTY(EditAnywhere, Category="Recovery", meta=(ClampMin=".08", ClampMax=".6")) float SettleSeconds = .26f;
};

UCLASS(BlueprintType)
class MAGIC_DUEL_API UMageAnimationLibrary : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category="Movement") FMageMovementPose MovementPose;
	UPROPERTY(EditAnywhere, Category="Spells") TArray<FMageSpellAnimation> Spells;
	UPROPERTY(EditAnywhere, Category="Dodge|Clips") TObjectPtr<UAnimSequenceBase> DodgeForward;
	UPROPERTY(EditAnywhere, Category="Dodge|Clips") TObjectPtr<UAnimSequenceBase> DodgeBackward;
	UPROPERTY(EditAnywhere, Category="Dodge|Clips") TObjectPtr<UAnimSequenceBase> DodgeLeft;
	UPROPERTY(EditAnywhere, Category="Dodge|Clips") TObjectPtr<UAnimSequenceBase> DodgeRight;
	UPROPERTY(EditAnywhere, Category="Dodge|Movement") TObjectPtr<UCurveFloat> DodgeSpeedCurve;
	UPROPERTY(EditAnywhere, Category="Dodge|Movement", meta=(ClampMin="0.1", ClampMax="1.0")) float DodgeRecovery = 0.38f;
	UPROPERTY(EditAnywhere, Category="Dodge|Movement", meta=(ClampMin="0.1", ClampMax="1.0")) float DodgeTravelTime = 0.28f;
	UPROPERTY(EditAnywhere, Category="Dodge|Movement", meta=(ClampMin="100", ClampMax="2000")) float DodgeSpeed = 1050.0f;
	UPROPERTY(EditAnywhere, Category="Dodge|Timing", meta=(ClampMin="0.0", ClampMax="1.0")) float DodgeInvulnerability = 0.18f;
	UPROPERTY(EditAnywhere, Category="Dodge|Timing", meta=(ClampMin="0.1", ClampMax="5.0")) float DodgeCooldown = 1.0f;
	UPROPERTY(EditAnywhere, Category="Dodge|Timing", meta=(ClampMin="0.0", ClampMax="0.2")) float DodgeBlendIn = 0.045f;
	UPROPERTY(EditAnywhere, Category="Dodge|Timing", meta=(ClampMin="0.0", ClampMax="0.2")) float DodgeBlendOut = 0.085f;
	const FMageSpellAnimation* Find(FGameplayTag SpellId) const;
	float GetWindup(const UMageSpellData& Spell) const;
	UAnimSequenceBase* GetDodgeClip(FVector LocalDirection) const;
};

namespace MageAnimation
{
	const UMageAnimationLibrary& GetLibrary(const AActor& Source);
}

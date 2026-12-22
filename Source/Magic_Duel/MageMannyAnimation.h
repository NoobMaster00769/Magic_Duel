#pragma once

#include "Animation/AnimInstance.h"
#include "GameplayTagContainer.h"
#include "MageAnimationData.h"
#include "MageMannyAnimation.generated.h"

USTRUCT(BlueprintType)
struct FMageHandPoseTuning
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category="Pose", meta=(ClampMin="0.05")) float Duration = 0.22f;
	UPROPERTY(EditAnywhere, Category="Pose", meta=(ClampMin="0.01")) float BlendIn = 0.055f;
	UPROPERTY(EditAnywhere, Category="Pose", meta=(ClampMin="0.01")) float BlendOut = 0.09f;
	UPROPERTY(EditAnywhere, Category="Pose", meta=(ClampMin="0", ClampMax="75")) float Reach = 65.0f;
	UPROPERTY(EditAnywhere, Category="Pose") float HandSeparation = 11.0f;
	UPROPERTY(EditAnywhere, Category="Pose") float HeightOffset = 0.0f;
	UPROPERTY(EditAnywhere, Category="Pose") float ElbowOut = 38.0f;
	UPROPERTY(EditAnywhere, Category="Pose") float ElbowDown = 44.0f;
	UPROPERTY(EditAnywhere, Category="Pose") bool bEnabled = true;
};

UCLASS()
class MAGIC_DUEL_API UMageMannyAnimation : public UAnimInstance
{
	GENERATED_BODY()

public:
	UMageMannyAnimation();
	void BeginCast(FGameplayTag SpellId, const FVector& AimDirection);
	void EndCast();
	bool PlayPreparation(const FMageSpellAnimation& Entry, const FVector& Direction, float Seconds);
	bool PlayRelease(const FMageSpellAnimation& Entry, const FVector& Direction, float Seconds);
	void CancelPresentation(FGameplayTag SpellId = FGameplayTag());
	void PlayDodgeClip(UAnimSequenceBase* Clip, float Seconds, float BlendIn, float BlendOut);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Mage|Procedural Pose") FMageHandPoseTuning ArcBoltPose;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Mage|Procedural Pose") FMageHandPoseTuning SeedPose;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
	virtual void NativeUninitializeAnimation() override;

private:
	bool PlayPhase(UAnimSequenceBase* Clip, float Seconds, float BlendIn, float BlendOut);
	void BeginRecovery();
	void SetAuthoredAim(const FVector& Direction, float Strength, float Seconds);
	friend struct FMageMannyAnimProxy;
	FVector CastDirection = FVector::ForwardVector;
	double CastStart = 0.0;
	bool bCasting = false;
	bool bTwoHanded = false;
	bool bAuthoredAim = false;
	float AuthoredAimStrength = 0.0f;
	double AuthoredAimStart = 0.0;
	double AuthoredAimUntil = 0.0;
	FGameplayTag ActiveSpell;
	UPROPERTY(Transient) TObjectPtr<UAnimMontage> ActiveMontage;
	UPROPERTY(Transient) TObjectPtr<UAnimSequenceBase> RecoveryClip;
	float RecoverySeconds = 0.0f;
	float RecoveryBlendOut = 0.065f;
	FTimerHandle RecoveryTimer;
};

#pragma once

#include "MageCharacter.h"
#include "MageMannyCharacter.generated.h"

class UAnimSequence;
class UNiagaraComponent;

UCLASS()
class MAGIC_DUEL_API AMageMannyCharacter : public AMageCharacter
{
	GENERATED_BODY()

public:
	AMageMannyCharacter();
	virtual void PlayDodgePresentation(FVector Direction = FVector::ForwardVector, float Duration = 0.38f) override;

protected:
	virtual void ApplyCastPose(FGameplayTag SpellId, const FVector& AimDirection) override;
	virtual void ApplyCastPreparation(FGameplayTag SpellId, const FVector& AimDirection, float Duration) override;
	virtual bool ApplyCastRelease(FGameplayTag SpellId, const FVector& AimDirection, float Recovery) override;
	virtual void ApplyCastCancellation(FGameplayTag SpellId) override;

private:
	UPROPERTY(EditAnywhere, Category = "Animation") TObjectPtr<UAnimSequence> DodgeSequence;
	UPROPERTY(EditAnywhere, Category="Animation|Casting") TObjectPtr<UMageSpellPresentationLibrary> HandChargeLibrary;
	UPROPERTY(EditAnywhere, Category="Animation|Casting") bool bShowHandCharge = true;
	UPROPERTY(EditAnywhere, Category="Animation|Casting", meta=(ClampMin="0", ClampMax="2")) float SupportChargeScale = 0.78f;
	UPROPERTY(EditAnywhere, Category="Animation|Casting") FVector RightPalmOffset = FVector(-6,0,0);
	UPROPERTY(EditAnywhere, Category="Animation|Casting") FVector LeftPalmOffset = FVector(6,0,0);

	void ClearHandCharge();
	TArray<TWeakObjectPtr<UNiagaraComponent>> HandCharges;
	FTimerHandle ChargeExpiry;
	FGameplayTag ChargingSpell;
};

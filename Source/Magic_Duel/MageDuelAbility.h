#pragma once

#include "Abilities/GameplayAbility.h"
#include "MageDuelAbility.generated.h"

class AMageCharacter;
class AMageGameMode;
class UMageSpellData;

UCLASS()
class UMageDuelAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UMageDuelAbility();

protected:
	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	bool CastSpell(AMageCharacter& Character, UAbilitySystemComponent& AbilitySystem, const AMageGameMode& Mode,
		const UMageSpellData& Spell, const FGameplayEventData& EventData);
	UFUNCTION() void FinishWindup();
	UPROPERTY() TObjectPtr<const UMageSpellData> PendingSpell;
	FVector PendingDirection = FVector::ForwardVector;
	bool bPendingReleased = false;
};

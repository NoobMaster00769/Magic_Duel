#pragma once

#include "GameplayEffect.h"
#include "MageCombatEffect.generated.h"

UCLASS()
class UMageHealthDelta : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UMageHealthDelta();
};

UCLASS()
class UMageManaDelta : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UMageManaDelta();
};

UCLASS()
class UMageTimedState : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UMageTimedState();
};

UCLASS()
class UMageResonanceDelta : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UMageResonanceDelta();
};

namespace MageCombat
{
	void ApplyDelta(UAbilitySystemComponent& Source, UAbilitySystemComponent& Target,
		TSubclassOf<UGameplayEffect> EffectClass, float Delta);
	void ApplyTimedState(UAbilitySystemComponent& AbilitySystem, FGameplayTag Tag, float Seconds);
	bool DamageActor(UAbilitySystemComponent& Source, AActor* Target, float Damage);
	void InterruptChannel(AActor* Actor);
}

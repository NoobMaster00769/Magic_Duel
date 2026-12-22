#include "MageCombatEffect.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "MageCombatAttributes.h"
#include "MageSpellData.h"
#include "MageDuelAbility.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TagMagnitudeDelta, "Data.Combat.Delta");

namespace
{
	FGameplayModifierInfo DeltaModifier(FGameplayAttribute Attribute)
	{
		FSetByCallerFloat Delta;
		Delta.DataTag = TagMagnitudeDelta;
		FGameplayModifierInfo Modifier;
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::Additive;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Delta);
		return Modifier;
	}
}

UMageHealthDelta::UMageHealthDelta()
{
	Modifiers.Add(DeltaModifier(UMageCombatAttributes::GetHealthAttribute()));
}

UMageManaDelta::UMageManaDelta()
{
	Modifiers.Add(DeltaModifier(UMageCombatAttributes::GetManaAttribute()));
}

UMageTimedState::UMageTimedState()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(1.0f));
}

UMageResonanceDelta::UMageResonanceDelta()
{
	Modifiers.Add(DeltaModifier(UMageCombatAttributes::GetResonanceAttribute()));
}

void MageCombat::ApplyDelta(UAbilitySystemComponent& Source, UAbilitySystemComponent& Target,
	TSubclassOf<UGameplayEffect> EffectClass, float Delta)
{
	const FGameplayEffectSpecHandle Spec = Source.MakeOutgoingSpec(EffectClass, 1.0f, Source.MakeEffectContext());
	Spec.Data->SetSetByCallerMagnitude(TagMagnitudeDelta, Delta);
	Source.ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), &Target);
}

void MageCombat::ApplyTimedState(UAbilitySystemComponent& AbilitySystem, FGameplayTag Tag, float Seconds)
{
	if (!Tag.IsValid() || Seconds <= 0.0f)
	{
		return;
	}
	const FGameplayEffectSpecHandle Spec = AbilitySystem.MakeOutgoingSpec(UMageTimedState::StaticClass(), 1.0f, AbilitySystem.MakeEffectContext());
	Spec.Data->DynamicGrantedTags.AddTag(Tag);
	Spec.Data->SetDuration(Seconds, true);
	AbilitySystem.ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
}

bool MageCombat::DamageActor(UAbilitySystemComponent& Source, AActor* Target, float Damage)
{
	UAbilitySystemComponent* TargetSystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!TargetSystem || TargetSystem == &Source || Damage <= 0.0f
		|| TargetSystem->HasMatchingGameplayTag(MageTags::DodgeInvulnerable)
		|| TargetSystem->GetNumericAttribute(UMageCombatAttributes::GetHealthAttribute()) <= 0.0f)
	{
		return false;
	}
	ApplyDelta(Source, *TargetSystem, UMageHealthDelta::StaticClass(), -Damage);
	ApplyDelta(Source, Source, UMageResonanceDelta::StaticClass(), FMath::Clamp(Damage * 0.5f, 2.0f, 12.0f));
	return true;
}

void MageCombat::InterruptChannel(AActor* Actor)
{
	UAbilitySystemComponent* System = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
	if (System && System->HasMatchingGameplayTag(MageTags::Channeling))
	{
		if (const FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromClass(UMageDuelAbility::StaticClass()))
		{
			System->CancelAbilityHandle(Spec->Handle);
		}
	}
}

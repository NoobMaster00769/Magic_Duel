#include "MageCombatAttributes.h"

#include "Net/UnrealNetwork.h"

UMageCombatAttributes::UMageCombatAttributes()
	: Health(1000.0f), MaxHealth(1000.0f), Mana(100.0f), MaxMana(100.0f), Resonance(0.0f)
{
}

void UMageCombatAttributes::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetManaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxMana());
	}
	else if (Attribute == GetResonanceAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 100.0f);
	}
}

void UMageCombatAttributes::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION_NOTIFY(UMageCombatAttributes, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMageCombatAttributes, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMageCombatAttributes, Mana, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMageCombatAttributes, MaxMana, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMageCombatAttributes, Resonance, COND_None, REPNOTIFY_Always);
}

void UMageCombatAttributes::OnRep_Resonance(const FGameplayAttributeData& PreviousValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMageCombatAttributes, Resonance, PreviousValue);
}

void UMageCombatAttributes::OnRep_Health(const FGameplayAttributeData& PreviousValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMageCombatAttributes, Health, PreviousValue);
}

void UMageCombatAttributes::OnRep_MaxHealth(const FGameplayAttributeData& PreviousValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMageCombatAttributes, MaxHealth, PreviousValue);
}

void UMageCombatAttributes::OnRep_Mana(const FGameplayAttributeData& PreviousValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMageCombatAttributes, Mana, PreviousValue);
}

void UMageCombatAttributes::OnRep_MaxMana(const FGameplayAttributeData& PreviousValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMageCombatAttributes, MaxMana, PreviousValue);
}

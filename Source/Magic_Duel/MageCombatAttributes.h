#pragma once

#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "MageCombatAttributes.generated.h"

UCLASS()
class MAGIC_DUEL_API UMageCombatAttributes : public UAttributeSet
{
	GENERATED_BODY()

public:
	UMageCombatAttributes();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;

	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UMageCombatAttributes, Health)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(Health)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UMageCombatAttributes, MaxHealth)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(MaxHealth)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UMageCombatAttributes, Mana)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(Mana)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UMageCombatAttributes, MaxMana)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(MaxMana)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UMageCombatAttributes, Resonance)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(Resonance)

private:
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Health;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxHealth;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Mana, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Mana;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxMana, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxMana;
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Resonance, Category = "Combat", meta=(AllowPrivateAccess="true"))
	FGameplayAttributeData Resonance;
	UFUNCTION() void OnRep_Resonance(const FGameplayAttributeData& PreviousValue);

	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& PreviousValue);
	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& PreviousValue);
	UFUNCTION()
	void OnRep_Mana(const FGameplayAttributeData& PreviousValue);
	UFUNCTION()
	void OnRep_MaxMana(const FGameplayAttributeData& PreviousValue);
};

#pragma once

#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagContainer.h"
#include "MagePlayerState.generated.h"

class UMageCombatAttributes;
class UMageSpellData;

UCLASS()
class MAGIC_DUEL_API AMagePlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AMagePlayerState();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	FGameplayTag GetSecondaryDiscipline() const { return SecondaryDiscipline; }
	FGameplayTag GetPrimaryDiscipline() const { return PrimaryDiscipline; }
	int32 GetSpellSlot() const { return SpellSlot; }
	void SelectSlot(int32 Slot);
	void RecordProjectile(const UMageSpellData& Spell, FVector Direction);
	void ClearProjectileMemory();
	void NotifyCastCommitted();
	const UMageSpellData* GetRememberedSpell() const { return RememberedSpell; }
	FVector GetRememberedDirection() const { return RememberedDirection; }
	void SetNextSecondaryDiscipline(FGameplayTag InPrimaryDiscipline);
	void InitializeSecondaryDiscipline(FGameplayTag InPrimaryDiscipline);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UMageCombatAttributes> CombatAttributes;

	UPROPERTY(Replicated) FGameplayTag SecondaryDiscipline;
	UPROPERTY(Replicated) FGameplayTag PrimaryDiscipline;
	UPROPERTY(Replicated) int32 SpellSlot = 0;
	UPROPERTY() TObjectPtr<const UMageSpellData> RememberedSpell;
	FVector RememberedDirection = FVector::ForwardVector;
	void RegenerateMana();
	FTimerHandle ManaTimer;
	double LastCastAt = 0.0;
	UPROPERTY(EditDefaultsOnly, Category="Combat", meta=(ClampMin="0")) float ManaRegeneration = 5.0f;
};

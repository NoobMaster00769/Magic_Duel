#pragma once

#include "GameFramework/GameModeBase.h"
#include "GameplayTagContainer.h"
#include "ArcaneWeaving.h"
#include "MageGameMode.generated.h"

class UMageArenaProfile;
class UMageSpellData;
class UMageSpellLibrary;
class UMageInteractionRules;
class UMageSpellPresentationLibrary;
class UMageAnimationLibrary;

UCLASS()
class MAGIC_DUEL_API AMageGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMageGameMode();
 UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Arcane Weaving") FWeaveRules WeaveRules;
 UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Arcane Weaving") TObjectPtr<UInscriptionPreset> InscriptionPreset;
 UPROPERTY(EditDefaultsOnly,Category="Presentation") TObjectPtr<UInkCollection> SpellArtwork;
	const UMageSpellData* GetPrimarySpell() const;
	const UMageSpellData* GetSecondarySpell(FGameplayTag Discipline) const;
	float GetFieldRadiusScale(FGameplayTag Discipline) const;
	const UMageSpellData* GetSpell(FGameplayTag Discipline, int32 Slot) const;
	const UMageInteractionRules& GetRules() const;
	float GetResonanceScale(FGameplayTag Discipline) const;
	const UMageSpellPresentationLibrary* GetPresentationLibrary() const { return PresentationLibrary; }
	const UMageAnimationLibrary* GetAnimationLibrary() const { return AnimationLibrary; }

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Duel") TObjectPtr<UMageSpellData> PrimarySpell;
	UPROPERTY(EditDefaultsOnly, Category = "Duel") TArray<TObjectPtr<UMageSpellData>> SecondarySpells;
	UPROPERTY(EditDefaultsOnly, Category = "Duel") TObjectPtr<UMageArenaProfile> ArenaProfile;
	UPROPERTY(EditDefaultsOnly, Category = "Duel") TObjectPtr<UMageSpellLibrary> SpellLibrary;
	UPROPERTY(EditDefaultsOnly, Category = "Duel") TObjectPtr<UMageInteractionRules> InteractionRules;
	UPROPERTY(EditDefaultsOnly, Category = "Presentation") TObjectPtr<UMageSpellPresentationLibrary> PresentationLibrary;
	UPROPERTY(EditDefaultsOnly, Category = "Presentation|Animation") TObjectPtr<UMageAnimationLibrary> AnimationLibrary;
};

#include "MageGameMode.h"

#include "MageCharacter.h"
#include "MagePlayerState.h"
#include "MageSpellData.h"
#include "MageSpellVfx.h"
#include "MageAnimationData.h"
#include "UObject/ConstructorHelpers.h"

AMageGameMode::AMageGameMode()
{
	DefaultPawnClass = AMageCharacter::StaticClass();
	PlayerStateClass = AMagePlayerState::StaticClass();
 static ConstructorHelpers::FObjectFinderOptional<UInkCollection> Ink(TEXT("/Game/VFX/Chosen/DA_SpellArtwork.DA_SpellArtwork"));
 SpellArtwork=Ink.Get();
	static ConstructorHelpers::FObjectFinderOptional<UMageSpellPresentationLibrary> DefaultLooks(TEXT("/Game/VFX/AnimeInk/Action/Rokoko/DA_RokokoPresentationLibrary.DA_RokokoPresentationLibrary"));
	PresentationLibrary = DefaultLooks.Get();
	static ConstructorHelpers::FObjectFinderOptional<UMageAnimationLibrary> DefaultAnimation(TEXT("/Game/Characters/Mannequins/Anims/Combat/Rokoko/DA_RokokoAnimationLibrary.DA_RokokoAnimationLibrary"));
	AnimationLibrary = DefaultAnimation.Get();
}

const UMageSpellData* AMageGameMode::GetPrimarySpell() const
{
	return PrimarySpell;
}

const UMageSpellData* AMageGameMode::GetSecondarySpell(FGameplayTag Discipline) const
{
	for (const UMageSpellData* Spell : SecondarySpells)
	{
		if (Spell && Spell->Discipline == Discipline && (!PrimarySpell || Discipline != PrimarySpell->Discipline))
		{
			return Spell;
		}
	}
	return nullptr;
}

float AMageGameMode::GetFieldRadiusScale(FGameplayTag Discipline) const
{
	return ArenaProfile && ArenaProfile->DominantDiscipline == Discipline
		? FMath::Clamp(ArenaProfile->MatchingFieldRadiusScale, 0.5f, 2.0f) : 1.0f;
}

const UMageSpellData* AMageGameMode::GetSpell(FGameplayTag Discipline, int32 Slot) const
{
	if (SpellLibrary)
	{
		return SpellLibrary->Find(Discipline, Slot);
	}
	if (Slot != 0)
	{
		return nullptr;
	}
	return PrimarySpell && PrimarySpell->Discipline == Discipline ? PrimarySpell.Get() : GetSecondarySpell(Discipline);
}

const UMageInteractionRules& AMageGameMode::GetRules() const
{
	return InteractionRules ? *InteractionRules : *GetDefault<UMageInteractionRules>();
}

float AMageGameMode::GetResonanceScale(FGameplayTag Discipline) const
{
	return ArenaProfile && ArenaProfile->DominantDiscipline == Discipline ? FMath::Clamp(GetRules().ResonanceScale, 1.0f, 1.5f) : 1.0f;
}

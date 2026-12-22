#include "MageAnimationData.h"

#include "Animation/AnimSequenceBase.h"
#include "GameFramework/GameStateBase.h"
#include "MageGameMode.h"
#include "MageSpellData.h"

const FMageSpellAnimation* UMageAnimationLibrary::Find(FGameplayTag SpellId) const
{
	return Spells.FindByPredicate([SpellId](const FMageSpellAnimation& Entry) { return Entry.SpellId == SpellId; });
}

float UMageAnimationLibrary::GetWindup(const UMageSpellData& Spell) const
{
	if (Spell.Windup > 0.0f) { return Spell.Windup; }
	const FMageSpellAnimation* Entry = Find(Spell.SpellId);
	return Entry ? Entry->QuickAnticipation : 0.0f;
}

UAnimSequenceBase* UMageAnimationLibrary::GetDodgeClip(FVector LocalDirection) const
{
	if (FMath::Abs(LocalDirection.X) >= FMath::Abs(LocalDirection.Y))
	{
		return LocalDirection.X >= 0.0f ? DodgeForward.Get() : DodgeBackward.Get();
	}
	return LocalDirection.Y >= 0.0f ? DodgeRight.Get() : DodgeLeft.Get();
}

const UMageAnimationLibrary& MageAnimation::GetLibrary(const AActor& Source)
{
	const UWorld* World = Source.GetWorld();
	const AMageGameMode* Mode = World ? World->GetAuthGameMode<AMageGameMode>() : nullptr;
	if (!Mode && World)
	{
		if (const AGameStateBase* State = World->GetGameState()) { Mode = State->GetDefaultGameMode<AMageGameMode>(); }
	}
	if (!Mode) { Mode = GetDefault<AMageGameMode>(); }
	const UMageAnimationLibrary* Library = Mode->GetAnimationLibrary();
	return Library ? *Library : *GetDefault<UMageAnimationLibrary>();
}

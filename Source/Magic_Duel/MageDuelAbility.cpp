#include "MageDuelAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "MageCharacter.h"
#include "MageAnimationData.h"
#include "MageCombatAttributes.h"
#include "MageCombatEffect.h"
#include "MageGameMode.h"
#include "MagePlayerState.h"
#include "MageSpellActors.h"
#include "MageSpellData.h"
#include "MageSpellExecution.h"

UMageDuelAbility::UMageDuelAbility()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	for (const FGameplayTag& Tag : { FGameplayTag(MageTags::CastPrimary), FGameplayTag(MageTags::CastSecondary),
		FGameplayTag(MageTags::SwitchSecondary), FGameplayTag(MageTags::Dodge) })
	{
		FAbilityTriggerData Trigger;
		Trigger.TriggerTag = Tag;
		Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
		AbilityTriggers.Add(Trigger);
	}
	ActivationBlockedTags.AddTag(MageTags::Casting);
	ActivationBlockedTags.AddTag(MageTags::Channeling);
	ActivationBlockedTags.AddTag(MageTags::HitStun);
	ActivationBlockedTags.AddTag(MageTags::DodgeRecovery);
}

void UMageDuelAbility::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AMageCharacter* Character = Cast<AMageCharacter>(ActorInfo->AvatarActor.Get());
	UAbilitySystemComponent* AbilitySystem = ActorInfo->AbilitySystemComponent.Get();
	if (Character && AbilitySystem && Character->HasAuthority() && TriggerEventData
		&& AbilitySystem->GetNumericAttribute(UMageCombatAttributes::GetHealthAttribute()) > 0.0f)
	{
		const FGameplayTag Input = TriggerEventData->EventTag;
		if (Input == MageTags::Dodge && !AbilitySystem->HasMatchingGameplayTag(MageTags::DodgeCooldown))
		{
			FVector Direction = Character->GetVelocity().GetSafeNormal2D();
			if (Direction.IsNearlyZero())
			{
				Direction = Character->GetControlRotation().Vector().GetSafeNormal2D();
			}
			const UMageAnimationLibrary& Animation = MageAnimation::GetLibrary(*Character);
			MageCombat::ApplyTimedState(*AbilitySystem, MageTags::DodgeInvulnerable, Animation.DodgeInvulnerability);
			MageCombat::ApplyTimedState(*AbilitySystem, MageTags::DodgeRecovery, Animation.DodgeRecovery);
			MageCombat::ApplyTimedState(*AbilitySystem, MageTags::DodgeCooldown, Animation.DodgeCooldown);
			Character->StartDodgeMotion(Direction, Animation);
		}
		else if (Input != MageTags::Dodge)
		{
			const AMageGameMode* Mode = Character->GetWorld()->GetAuthGameMode<AMageGameMode>();
			AMagePlayerState* PlayerState = Character->GetPlayerState<AMagePlayerState>();
			if (Mode && PlayerState && PlayerState->GetPrimaryDiscipline().IsValid())
			{
				if (Input == MageTags::SwitchSecondary)
				{
					if (!AbilitySystem->HasMatchingGameplayTag(MageTags::SwitchCooldown))
					{
						PlayerState->SetNextSecondaryDiscipline(PlayerState->GetPrimaryDiscipline());
						MageCombat::ApplyTimedState(*AbilitySystem, MageTags::SwitchCooldown, 4.0f);
					}
				}
				else if (const UMageSpellData* Spell = Mode->GetSpell(Input == MageTags::CastPrimary
					? PlayerState->GetPrimaryDiscipline() : PlayerState->GetSecondaryDiscipline(), PlayerState->GetSpellSlot()))
				{
					if (CastSpell(*Character, *AbilitySystem, *Mode, *Spell, *TriggerEventData)) { return; }
				}
			}
		}
	}
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

bool UMageDuelAbility::CastSpell(AMageCharacter& Character, UAbilitySystemComponent& AbilitySystem,
	const AMageGameMode& Mode, const UMageSpellData& Spell, const FGameplayEventData& EventData)
{
	const FHitResult* Aim = EventData.ContextHandle.GetHitResult();
	if (!Aim || !Spell.SpellId.IsValid() || !Spell.CooldownTag.IsValid()
		|| AbilitySystem.HasMatchingGameplayTag(Spell.CooldownTag)
		|| AbilitySystem.GetNumericAttribute(UMageCombatAttributes::GetManaAttribute()) < Spell.ManaCost
		|| AbilitySystem.GetNumericAttribute(UMageCombatAttributes::GetResonanceAttribute()) < Spell.ResonanceCost)
	{
		return false;
	}
	const FVector Direction = (Aim->TraceEnd - Aim->TraceStart).GetSafeNormal();
	if (Direction.IsNearlyZero() || Direction.ContainsNaN())
	{
		return false;
	}
	if (Spell.Execution == EMageSpellExecution::Replay && !Character.GetPlayerState<AMagePlayerState>()->GetRememberedSpell()) { return false; }
	const float Windup = MageAnimation::GetLibrary(Character).GetWindup(Spell);
	if (Windup > 0.0f)
	{
		PendingSpell = &Spell;
		PendingDirection = Direction;
		bPendingReleased = false;
		const float Delay = FMath::Clamp(Windup, 0.05f, 3.0f);
		MageCombat::ApplyTimedState(AbilitySystem, MageTags::Channeling, Delay + 0.15f);
		Character.PlaySpellPreparation(Spell.SpellId, Direction, Delay);
		UAbilityTask_WaitDelay* Task = UAbilityTask_WaitDelay::WaitDelay(this, Delay);
		Task->OnFinish.AddDynamic(this, &UMageDuelAbility::FinishWindup);
		Task->ReadyForActivation();
		return true;
	}
	Character.PlaySpellPresentation(Spell.SpellId, Direction, MageVfx::Resolve(Character, Spell), Spell.CastAnimation, Spell.Recovery);
	if (MageExecution::Cast(Character, Mode, Spell, Direction))
	{
		Character.GetPlayerState<AMagePlayerState>()->NotifyCastCommitted();
		MageCombat::ApplyDelta(AbilitySystem, AbilitySystem, UMageManaDelta::StaticClass(), -Spell.ManaCost);
		MageCombat::ApplyDelta(AbilitySystem, AbilitySystem, UMageResonanceDelta::StaticClass(), -Spell.ResonanceCost);
		MageCombat::ApplyTimedState(AbilitySystem, Spell.CooldownTag, Spell.Cooldown);
		MageCombat::ApplyTimedState(AbilitySystem, MageTags::Casting, Spell.Recovery);
	}
	return false;
}

void UMageDuelAbility::FinishWindup()
{
	AMageCharacter* Character = Cast<AMageCharacter>(GetAvatarActorFromActorInfo());
	UAbilitySystemComponent* System = GetAbilitySystemComponentFromActorInfo();
	const AMageGameMode* Mode = Character ? MageExecution::Mode(*Character) : nullptr;
	const UMageSpellData* Spell = PendingSpell;
	if (Character && System && Mode && Spell && System->GetNumericAttribute(UMageCombatAttributes::GetHealthAttribute()) > 0.0f
		&& System->GetNumericAttribute(UMageCombatAttributes::GetManaAttribute()) >= Spell->ManaCost
		&& System->GetNumericAttribute(UMageCombatAttributes::GetResonanceAttribute()) >= Spell->ResonanceCost)
	{
		Character->PlaySpellPresentation(Spell->SpellId, PendingDirection, MageVfx::Resolve(*Character, *Spell), Spell->CastAnimation, Spell->Recovery);
		bPendingReleased = MageExecution::Cast(*Character, *Mode, *Spell, PendingDirection);
		if (bPendingReleased)
		{
			Character->GetPlayerState<AMagePlayerState>()->NotifyCastCommitted();
			MageCombat::ApplyDelta(*System, *System, UMageManaDelta::StaticClass(), -Spell->ManaCost);
			MageCombat::ApplyDelta(*System, *System, UMageResonanceDelta::StaticClass(), -Spell->ResonanceCost);
			MageCombat::ApplyTimedState(*System, Spell->CooldownTag, Spell->Cooldown);
			MageCombat::ApplyTimedState(*System, MageTags::Casting, Spell->Recovery);
		}
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UMageDuelAbility::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (PendingSpell && ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		if (!bPendingReleased)
		{
			if (AMageCharacter* Character = Cast<AMageCharacter>(ActorInfo->AvatarActor.Get()))
			{
				Character->CancelSpellPresentation(PendingSpell->SpellId);
			}
		}
		ActorInfo->AbilitySystemComponent->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(MageTags::Channeling));
	}
	PendingSpell = nullptr;
	bPendingReleased = false;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

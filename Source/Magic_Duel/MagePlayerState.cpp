#include "MagePlayerState.h"

#include "AbilitySystemComponent.h"
#include "MageCombatAttributes.h"
#include "MageDuelAbility.h"
#include "MageGameMode.h"
#include "MageSpellData.h"
#include "MageCombatEffect.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"

AMagePlayerState::AMagePlayerState()
{
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	AbilitySystem->SetIsReplicated(true);
	AbilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	CombatAttributes = CreateDefaultSubobject<UMageCombatAttributes>(TEXT("CombatAttributes"));
}

void AMagePlayerState::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		const AMageGameMode* Mode = GetWorld()->GetAuthGameMode<AMageGameMode>();
		if (const UMageSpellData* Primary = Mode ? Mode->GetPrimarySpell() : nullptr)
		{
			InitializeSecondaryDiscipline(Primary->Discipline);
		}
	}
}

void AMagePlayerState::NotifyCastCommitted()
{
	LastCastAt = GetWorld()->GetTimeSeconds();
}

void AMagePlayerState::RegenerateMana()
{
	if (GetWorld()->GetTimeSeconds() - LastCastAt >= 3.0 && CombatAttributes->GetHealth() > 0.0f
		&& CombatAttributes->GetMana() < CombatAttributes->GetMaxMana() && !AbilitySystem->HasMatchingGameplayTag(MageTags::Channeling))
	{
		MageCombat::ApplyDelta(*AbilitySystem, *AbilitySystem, UMageManaDelta::StaticClass(), ManaRegeneration);
	}
}

void AMagePlayerState::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ManaTimer);
	Super::EndPlay(EndPlayReason);
}

void AMagePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMagePlayerState, SecondaryDiscipline);
	DOREPLIFETIME(AMagePlayerState, PrimaryDiscipline);
	DOREPLIFETIME(AMagePlayerState, SpellSlot);
}

void AMagePlayerState::InitializeSecondaryDiscipline(FGameplayTag InPrimaryDiscipline)
{
	if (HasAuthority())
	{
		PrimaryDiscipline = InPrimaryDiscipline;
		SecondaryDiscipline = InPrimaryDiscipline == MageTags::Gravity ? MageTags::Storm : MageTags::Gravity;
		SpellSlot = 0;
		ForceNetUpdate();
	}
}

void AMagePlayerState::SelectSlot(int32 Slot)
{
	if (HasAuthority())
	{
		SpellSlot = FMath::Clamp(Slot, 0, 3);
		ForceNetUpdate();
	}
}

void AMagePlayerState::RecordProjectile(const UMageSpellData& Spell, FVector Direction)
{
	RememberedSpell = &Spell;
	RememberedDirection = Direction;
}

void AMagePlayerState::ClearProjectileMemory()
{
	RememberedSpell = nullptr;
}

void AMagePlayerState::SetNextSecondaryDiscipline(FGameplayTag InPrimaryDiscipline)
{
	if (!HasAuthority())
	{
		return;
	}
	const TArray<FGameplayTag, TInlineAllocator<4>> Order{ MageTags::Storm, MageTags::Gravity, MageTags::Prism, MageTags::Echo };
	const int32 CurrentIndex = Order.IndexOfByKey(SecondaryDiscipline);
	int32 NextIndex = (CurrentIndex + 1) % Order.Num();
	if (Order[NextIndex] == InPrimaryDiscipline)
	{
		NextIndex = (NextIndex + 1) % Order.Num();
	}
	SecondaryDiscipline = Order[NextIndex];
	ForceNetUpdate();
}

UAbilitySystemComponent* AMagePlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

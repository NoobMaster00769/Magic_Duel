#pragma once

#include "Engine/DataAsset.h"
#include "NativeGameplayTags.h"
#include "MageSpellData.generated.h"

class UMaterialInterface;
class UMageSpellVfx;
class UAnimSequenceBase;

namespace MageTags
{
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Storm);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Gravity);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Prism);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Echo);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(ArcBolt);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(SingularitySeed);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CastPrimary);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CastSecondary);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(SwitchSecondary);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Dodge);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Casting);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Channeling);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitStun);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DodgeRecovery);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DodgeInvulnerable);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DodgeCooldown);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(SwitchCooldown);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(ArcBoltCooldown);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(SeedCooldown);
}

UENUM(BlueprintType)
enum class EMageSpellExecution : uint8
{
	Projectile, Spread, Line, ConductiveField, Repulse, Orbit, Horizon,
	Reflector, Lattice, Cathedral, Pulse, Replay, Disrupt, Crescendo, Array
};

UCLASS(BlueprintType)
class MAGIC_DUEL_API UMageSpellData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spell") FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spell") FGameplayTag SpellId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spell") FGameplayTag Discipline;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spell") FGameplayTag CooldownTag;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spell", meta=(ClampMin="0", ClampMax="3")) int32 Slot = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spell") EMageSpellExecution Execution = EMageSpellExecution::Projectile;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spell") FText Description;
	UPROPERTY(EditAnywhere, Category = "Casting", meta=(ClampMin="0", ClampMax="3")) float Windup = 0.0f;
	UPROPERTY(EditAnywhere, Category = "Casting", meta=(ClampMin="0", ClampMax="100")) float ResonanceCost = 0.0f;
	UPROPERTY(EditAnywhere, Category = "Execution", meta=(ClampMin="100", ClampMax="3000")) float Range = 1800.0f;
	UPROPERTY(EditAnywhere, Category = "Execution", meta=(ClampMin="1", ClampMax="8")) int32 Count = 1;
	UPROPERTY(EditAnywhere, Category = "Execution", meta=(ClampMin="0", ClampMax="30")) float SpreadDegrees = 10.0f;
	UPROPERTY(EditAnywhere, Category = "Execution", meta=(ClampMin="0.1", ClampMax="2")) float PulseSeconds = 0.55f;
	UPROPERTY(EditAnywhere, Category = "Casting", meta = (ClampMin = "0")) float ManaCost = 12.0f;
	UPROPERTY(EditAnywhere, Category = "Casting", meta = (ClampMin = "0.1")) float Cooldown = 1.0f;
	UPROPERTY(EditAnywhere, Category = "Casting", meta = (ClampMin = "0")) float Recovery = 0.23f;
	UPROPERTY(EditAnywhere, Category = "Projectile", meta = (ClampMin = "1")) float Speed = 1550.0f;
	UPROPERTY(EditAnywhere, Category = "Projectile", meta = (ClampMin = "0")) float GravityScale = 0.0f;
	UPROPERTY(EditAnywhere, Category = "Projectile", meta = (ClampMin = "1")) float ProjectileRadius = 23.0f;
	UPROPERTY(EditAnywhere, Category = "Impact", meta = (ClampMin = "0")) float Damage = 20.0f;
	UPROPERTY(EditAnywhere, Category = "Impact", meta = (ClampMin = "0")) float ChainRadius = 0.0f;
	UPROPERTY(EditAnywhere, Category = "Impact", meta = (ClampMin = "0")) float ChainDamage = 0.0f;
	UPROPERTY(EditAnywhere, Category = "Field", meta = (ClampMin = "0")) float FieldRadius = 0.0f;
	UPROPERTY(EditAnywhere, Category = "Field", meta = (ClampMin = "0.1")) float FieldSeconds = 2.75f;
	UPROPERTY(EditAnywhere, Category = "Field", meta = (ClampMin = "0")) float PullSpeed = 100.0f;
	UPROPERTY(EditAnywhere, Category = "Field", meta = (ClampMin = "0")) float CollapseDamage = 28.0f;
	UPROPERTY(EditAnywhere, Category = "Presentation") TObjectPtr<UMaterialInterface> VisualMaterial;
	UPROPERTY(EditAnywhere, Category = "Presentation") FLinearColor Tint = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation") TObjectPtr<UMageSpellVfx> SpellVfx;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation|Animation") TObjectPtr<UAnimSequenceBase> CastAnimation;
};

UCLASS(BlueprintType)
class MAGIC_DUEL_API UMageSpellLibrary : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spells") TArray<TObjectPtr<UMageSpellData>> Spells;
	const UMageSpellData* Find(FGameplayTag Discipline, int32 Slot) const;
};

UCLASS(BlueprintType)
class MAGIC_DUEL_API UMageInteractionRules : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category="Conductive Lattice", meta=(ClampMin="100", ClampMax="1800")) float LinkRange = 780.0f;
	UPROPERTY(EditAnywhere, Category="Conductive Lattice", meta=(ClampMin="1", ClampMax="4")) int32 MaxRelayNodes = 3;
	UPROPERTY(EditAnywhere, Category="Conductive Lattice") float RelayDamage = 18.0f;
	UPROPERTY(EditAnywhere, Category="Resonant Discharge", meta=(ClampMin="0.1", ClampMax="2")) float DischargeDelay = 0.40f;
	UPROPERTY(EditAnywhere, Category="Resonance Implosion", meta=(ClampMin="2", ClampMax="4")) int32 CompressionThreshold = 2;
	UPROPERTY(EditAnywhere, Category="Fractured Orbit", meta=(ClampMin="0.1", ClampMax="1.5")) float OrbitSeconds = 0.55f;
	UPROPERTY(EditAnywhere, Category="Harmonic Refraction", meta=(ClampMin="0", ClampMax="2")) int32 MaxPulseBounces = 1;
	UPROPERTY(EditAnywhere, Category="Arena", meta=(ClampMin="1", ClampMax="1.5")) float ResonanceScale = 1.15f;
};

UCLASS(BlueprintType)
class MAGIC_DUEL_API UMageArenaProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Arena") FGameplayTag DominantDiscipline;
	UPROPERTY(EditAnywhere, Category = "Arena", meta = (ClampMin = "0.5", ClampMax = "2")) float MatchingFieldRadiusScale = 1.0f;
};

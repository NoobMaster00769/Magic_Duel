#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MageSpellVfx.generated.h"

class UMaterialInterface;
class UNiagaraSystem;
class UMageSpellData;
class UStaticMesh;

USTRUCT(BlueprintType)
struct FMageNiagaraLook
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	TObjectPtr<UNiagaraSystem> System;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0.05", ClampMax = "10"))
	float Scale = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Impact Frame", meta=(ClampMin="0.0", ClampMax="1.0"))
	float ImpactFrameStrength = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Impact Frame", meta=(ClampMin="0.03", ClampMax="0.2"))
	float ImpactFrameSeconds = 0.08f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Impact Frame", meta=(ClampMin="100", ClampMax="2000", Units="cm"))
	float ImpactFrameRange = 1000.0f;
};

UCLASS(BlueprintType)
class MAGIC_DUEL_API UMageSpellVfx : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cast") FMageNiagaraLook Cast;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cast") FName CastingHand = TEXT("hand_r");
	// Leave this empty for one-handed spell presentation.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cast") FName SupportingHand;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cast", meta = (ClampMin = "0", ClampMax = "40", Units = "cm"))
	float PalmForwardOffset = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Release") FMageNiagaraLook Release;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Release", meta=(ClampMin="60", ClampMax="600", Units="cm"))
	float LineSpacing = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile") FMageNiagaraLook Flight;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile") FMageNiagaraLook Impact;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile") TObjectPtr<UStaticMesh> FlightMesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile") TObjectPtr<UMaterialInterface> FlightMeshMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile") FVector FlightMeshScale = FVector::OneVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field") FMageNiagaraLook Field;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field") TObjectPtr<UMaterialInterface> FieldRingMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Collapse") FMageNiagaraLook Collapse;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Collapse") FMageNiagaraLook Implosion;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field", meta=(ClampMin="0.01"))
	float FieldReferenceRadius = 375.0f;
};

USTRUCT(BlueprintType)
struct FMageSpellLookEntry
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category="Spell") FGameplayTag SpellId;
	UPROPERTY(EditAnywhere, Category="Spell") TObjectPtr<UMageSpellVfx> Look;
};

UCLASS(BlueprintType)
class MAGIC_DUEL_API UMageSpellPresentationLibrary : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category="Spell Looks") TArray<FMageSpellLookEntry> SpellLooks;
	UPROPERTY(EditAnywhere, Category="Interactions") FMageNiagaraLook ConductiveLattice;
	UPROPERTY(EditAnywhere, Category="Interactions") FMageNiagaraLook ResonantCharge;
	UPROPERTY(EditAnywhere, Category="Interactions") FMageNiagaraLook ResonantDischarge;
	UPROPERTY(EditAnywhere, Category="Interactions") FMageNiagaraLook FracturedOrbit;
	UPROPERTY(EditAnywhere, Category="Interactions") FMageNiagaraLook HarmonicRefraction;
	const UMageSpellVfx* Find(FGameplayTag SpellId) const;
};

namespace MageVfx
{
	const UMageSpellPresentationLibrary& GetLibrary(const AActor& Source);
	const UMageSpellVfx* Resolve(const AActor& Source, const UMageSpellData& Spell);
	void SpawnBurst(UWorld& World, const FMageNiagaraLook& Look, const FVector& Origin, const FRotator& Rotation,
		float RadiusScale = 1.0f);
	void Broadcast(AActor& Source, const FMageNiagaraLook& Look, const FVector& Origin, const FVector& Direction,
		float Scale = 1.0f);
}

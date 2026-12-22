#pragma once

#include "GameFramework/Actor.h"
#include "MageSpellZone.generated.h"

class UMageSpellData;
class AMageSpellProjectile;
class UStaticMeshComponent;
class USphereComponent;
class UBoxComponent;
class UStaticMesh;
class UNiagaraComponent;

// A single temporary, replicated gameplay volume for structures, fields and waves.
UCLASS(Blueprintable)
class AMageSpellZone : public AActor
{
	GENERATED_BODY()
public:
	AMageSpellZone();
	void Initialize(const UMageSpellData& Definition, float InRadius, int32 InDepth = 0);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	const UMageSpellData* GetSpell() const { return Spell; }
	float GetRadius() const { return Radius; }
	int32 GetDepth() const { return Depth; }
	bool IsConductive() const;
	bool IsReflector() const;
	void Discharge(float Damage, TSet<AActor*>& HitTargets);
	void ScheduleDischarge(float Delay, float Damage, APawn* TriggeringMage);
	bool CaptureProjectile(AMageSpellProjectile& Projectile, float Seconds);
protected:
	virtual void BeginPlay() override;
	// Assign a zone-type spell definition to an actor placed by the level designer.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena") TObjectPtr<UMageSpellData> ArenaDefinition;
private:
	UFUNCTION() void UpdateVisual();
	void Advance();
	void TriggerScheduledDischarge();
	bool IsWave() const;
	UPROPERTY() TObjectPtr<USphereComponent> Volume;
	UPROPERTY() TObjectPtr<UBoxComponent> ReflectVolume;
	UPROPERTY() TObjectPtr<UStaticMesh> WallMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Marker;
	UPROPERTY() TObjectPtr<UNiagaraComponent> ZoneVfx;
	UPROPERTY(ReplicatedUsing=UpdateVisual) TObjectPtr<const UMageSpellData> Spell;
	UPROPERTY(ReplicatedUsing=UpdateVisual) float Radius = 0.0f;
	UPROPERTY(ReplicatedUsing=UpdateVisual) float CurrentRadius = 0.0f;
	int32 Depth = 0;
	int32 WaveIndex = -1;
	int32 CapturedProjectiles = 0;
	double Started = 0.0;
	float ScheduledDamage = 0.0f;
	TWeakObjectPtr<APawn> ScheduledCredit;
	FTimerHandle AdvanceTimer;
	FTimerHandle DischargeTimer;
	TSet<AActor*> HitThisWave;
	TSet<TWeakObjectPtr<AActor>> TouchedMagic;
};

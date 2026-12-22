#pragma once

#include "GameFramework/Actor.h"
#include "MageSpellActors.generated.h"

class UMageSpellData;
class UMageSpellVfx;
class UNiagaraComponent;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

UENUM()
enum class EMageFieldCollapse : uint8
{
	None,
	Electromagnetic,
	Implosion
};

UCLASS()
class AMageSpellProjectile : public AActor
{
	GENERATED_BODY()

public:
	AMageSpellProjectile();
	void Initialize(const UMageSpellData& InSpell, float InFieldScale, const UMageSpellVfx* InReplayLook = nullptr);
	const UMageSpellData* GetSpell() const { return Spell; }
	float GetFieldScale() const { return FieldScale; }
	bool Redirect(FVector Direction, APawn* NewOwner = nullptr);
	bool BeginOrbit(AActor& Center, float Seconds);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION() void OnImpact(const FHitResult& Hit);
	UFUNCTION() void OnOverlap(UPrimitiveComponent* Component, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		int32 BodyIndex, bool bFromSweep, const FHitResult& Hit);
	UFUNCTION() void OnRep_Spell();
	void UpdateFlightVfxOffset();
	void TickOrbit();
	void FinishOrbit();

	UPROPERTY() TObjectPtr<USphereComponent> Collision;
	UPROPERTY() TObjectPtr<UProjectileMovementComponent> Movement;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Visual;
	UPROPERTY() TObjectPtr<UNiagaraComponent> FlightVfx;
	UPROPERTY(ReplicatedUsing = OnRep_Spell) TObjectPtr<const UMageSpellData> Spell;
	UPROPERTY() TObjectPtr<const UMageSpellVfx> ReplayLook;
	UPROPERTY(EditDefaultsOnly, Category="Presentation") TObjectPtr<const UMageSpellVfx> ClashVfx;
	float FieldScale = 1.0f;
	FTimerHandle FlightOffsetTimer;
	FVector LaunchVfxOffset = FVector::ZeroVector;
	double LaunchVfxStart = 0.0;
	int32 Redirects = 0;
	bool bHasOrbited = false;
	TWeakObjectPtr<AActor> OrbitCenter;
	FVector OrbitAnchor = FVector::ZeroVector;
	FVector OrbitDirection = FVector::ForwardVector;
	double OrbitStart = 0.0;
	float OrbitDuration = 0.0f;
	FTimerHandle OrbitTimer;
};

UCLASS()
class AMageGravityField : public AActor
{
	GENERATED_BODY()

public:
	AMageGravityField();
	void Initialize(const UMageSpellData& InSpell, float InRadiusScale, bool bInCollapsed);
	void TryCollapse(AMageSpellProjectile& Bolt, const UMageSpellData& BoltSpell);
	void AddCompression(int32 Threshold);
	bool CaptureShard(AMageSpellProjectile& Projectile, float Seconds);
	bool IsCollapsed() const { return CollapseKind != EMageFieldCollapse::None; }
	float GetFieldRadius() const { return Radius; }
	const UMageSpellData* GetSpell() const { return Spell; }
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION() void OnRep_Field();
	void PullNearby();
	void ApplyCollapse();

	UPROPERTY() TObjectPtr<USphereComponent> Volume;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Visual;
	UPROPERTY() TObjectPtr<UNiagaraComponent> FieldVfx;
	UPROPERTY(ReplicatedUsing = OnRep_Field) TObjectPtr<const UMageSpellData> Spell;
	UPROPERTY(ReplicatedUsing = OnRep_Field) float Radius = 0.0f;
	UPROPERTY(ReplicatedUsing = OnRep_Field) EMageFieldCollapse CollapseKind = EMageFieldCollapse::None;
	bool bPlayedCollapseVfx = false;
	FTimerHandle PullTimer;
	int32 Compression = 0;
	int32 CapturedShards = 0;
};

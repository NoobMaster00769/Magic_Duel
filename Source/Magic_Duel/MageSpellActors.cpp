#include "MageSpellActors.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "MageCharacter.h"
#include "MageCombatEffect.h"
#include "MageInteractionResolver.h"
#include "MageSpellZone.h"
#include "MageSpellData.h"
#include "MageSpellVfx.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 MaxAreaTargets = 8;

	void ApplyVisual(UStaticMeshComponent& Mesh, const UMageSpellData& Spell, FLinearColor Tint)
	{
		if (Spell.VisualMaterial)
		{
			if (UMaterialInstanceDynamic* Instance = Mesh.CreateDynamicMaterialInstance(0, Spell.VisualMaterial))
			{
				Instance->SetVectorParameterValue(TEXT("Tint"), Tint);
			}
		}
	}

	AMageGravityField* SpawnField(AActor& Projectile, const UMageSpellData& Spell, FVector Center, float Scale, bool bCollapse)
	{
		const FTransform Transform(FRotator::ZeroRotator, Center + FVector(0.0, 0.0, 8.0));
		AMageGravityField* Field = Projectile.GetWorld()->SpawnActorDeferred<AMageGravityField>(
			AMageGravityField::StaticClass(), Transform, Projectile.GetOwner(), Projectile.GetInstigator(),
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Field)
		{
			Field->Initialize(Spell, Scale, bCollapse);
			Field->FinishSpawning(Transform);
		}
		return Field;
	}

	void TryChain(AActor& Projectile, AActor& InitialTarget, UAbilitySystemComponent& Source, const UMageSpellData& Spell)
	{
		if (Spell.ChainRadius <= 0.0f || Spell.ChainDamage <= 0.0f)
		{
			return;
		}
		const FVector Center = InitialTarget.GetActorLocation();
		FCollisionQueryParams Query;
		Query.AddIgnoredActor(&InitialTarget);
		Query.AddIgnoredActor(Projectile.GetInstigator());
		TArray<FOverlapResult> Results;
		Projectile.GetWorld()->OverlapMultiByObjectType(Results, Center, FQuat::Identity,
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Spell.ChainRadius), Query);
		Results.RemoveAll([](const FOverlapResult& Result) { return !IsValid(Result.GetActor()); });
		Results.Sort([Center](const FOverlapResult& Left, const FOverlapResult& Right)
		{
			return FVector::DistSquared(Center, Left.GetActor()->GetActorLocation())
				< FVector::DistSquared(Center, Right.GetActor()->GetActorLocation());
		});
		for (const FOverlapResult& Result : Results)
		{
			AActor* Target = Result.GetActor();
			FCollisionQueryParams SightQuery(Query);
			SightQuery.AddIgnoredActor(Target);
			if (Target && !Projectile.GetWorld()->LineTraceTestByChannel(Center, Target->GetActorLocation(), ECC_Visibility, SightQuery)
				&& MageCombat::DamageActor(Source, Target, Spell.ChainDamage))
			{
				if (const UMageSpellVfx* Look = MageVfx::Resolve(Projectile, Spell))
				{
					MageVfx::Broadcast(Projectile, Look->Impact, Target->GetActorLocation(), (Target->GetActorLocation() - Center).GetSafeNormal());
				}
				return;
			}
		}
	}
}

AMageSpellProjectile::AMageSpellProjectile()
{
	bReplicates = true;
	SetReplicateMovement(true);
	InitialLifeSpan = 4.0f;
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(23.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	Collision->OnComponentBeginOverlap.AddDynamic(this, &AMageSpellProjectile::OnOverlap);
	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Collision);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Visual->SetStaticMesh(Sphere.Object);
	FlightVfx = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FlightVfx"));
	FlightVfx->SetupAttachment(Collision);
	FlightVfx->SetAutoActivate(false);
	static ConstructorHelpers::FObjectFinderOptional<UMageSpellVfx> ClashLook(
		TEXT("/Game/VFX/AnimeInk/Action/Interactions/ProjectileClash/DA_ProjectileClashVfx.DA_ProjectileClashVfx"));
	ClashVfx = ClashLook.Get();

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->SetUpdatedComponent(Collision);
	Movement->bRotationFollowsVelocity = true;
	Movement->bSimulationEnabled = false;
	Movement->OnProjectileStop.AddDynamic(this, &AMageSpellProjectile::OnImpact);
}

void AMageSpellProjectile::Initialize(const UMageSpellData& InSpell, float InFieldScale, const UMageSpellVfx* InReplayLook)
{
	Spell = &InSpell;
	ReplayLook = InReplayLook;
	FieldScale = InFieldScale;
	Collision->SetSphereRadius(InSpell.ProjectileRadius);
	Collision->IgnoreActorWhenMoving(GetInstigator(), true);
	Movement->ProjectileGravityScale = InSpell.GravityScale;
	Movement->Velocity = GetActorForwardVector() * InSpell.Speed;
	Movement->bInitialVelocityInLocalSpace = false;
	Movement->bSimulationEnabled = true;
}

void AMageSpellProjectile::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
	{
		Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	OnRep_Spell();
}

void AMageSpellProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMageSpellProjectile, Spell);
}

void AMageSpellProjectile::OnRep_Spell()
{
	if (!Spell || GetNetMode() == NM_DedicatedServer || !HasActorBegunPlay())
	{
		return;
	}
	const UMageSpellVfx* Style = MageVfx::Resolve(*this, *Spell);
	if (!Style || !Style->Flight.System)
	{
		Visual->SetRelativeScale3D(FVector(Spell->ProjectileRadius / 50.0f));
		ApplyVisual(*Visual, *Spell, Spell->Tint);
		return;
	}
	if (FlightVfx->GetAsset() == Style->Flight.System)
	{
		return;
	}
	Visual->SetVisibility(Style->FlightMesh != nullptr);
	if (Style->FlightMesh)
	{
		Visual->SetStaticMesh(Style->FlightMesh);
		Visual->SetRelativeScale3D(Style->FlightMeshScale);
		if (Style->FlightMeshMaterial) { Visual->SetMaterial(0, Style->FlightMeshMaterial); }
	}
	FlightVfx->SetAsset(Style->Flight.System);
	FlightVfx->SetRelativeScale3D(FVector(Style->Flight.Scale));
	FVector Palm;
	const AMageCharacter* Caster = Cast<AMageCharacter>(GetOwner());
	if (Caster && Caster->GetCastingHandOrigin(*Style, GetActorForwardVector(), Palm))
	{
		// Only the rendering component starts at the palm. It meets the collision trajectory across the launch flash.
		LaunchVfxOffset = GetActorTransform().InverseTransformPosition(Palm).GetClampedToMaxSize(170.0);
		LaunchVfxStart = GetWorld()->GetTimeSeconds();
		FlightVfx->SetRelativeLocation(LaunchVfxOffset);
		Visual->SetRelativeLocation(LaunchVfxOffset);
		GetWorldTimerManager().SetTimer(FlightOffsetTimer, this, &AMageSpellProjectile::UpdateFlightVfxOffset, 1.0f / 60.0f, true);
	}
	FlightVfx->Activate();
}

void AMageSpellProjectile::UpdateFlightVfxOffset()
{
	constexpr double ReleaseBlend = 0.075;
	const double Progress = FMath::Clamp((GetWorld()->GetTimeSeconds() - LaunchVfxStart) / ReleaseBlend, 0.0, 1.0);
	FlightVfx->SetRelativeLocation(LaunchVfxOffset * (1.0 - Progress));
	Visual->SetRelativeLocation(LaunchVfxOffset * (1.0 - Progress));
	if (Progress >= 1.0)
	{
		GetWorldTimerManager().ClearTimer(FlightOffsetTimer);
	}
}

void AMageSpellProjectile::OnImpact(const FHitResult& Hit)
{
	if (!HasAuthority() || IsActorBeingDestroyed() || !Spell)
	{
		return;
	}
	UAbilitySystemComponent* Source = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetInstigator());
	AActor* Target = Hit.GetActor();
	if (Source && Target && MageCombat::DamageActor(*Source, Target, Spell->Damage))
	{
		TryChain(*this, *Target, *Source, *Spell);
	}
	if (Spell->FieldRadius > 0.0f)
	{
		SpawnField(*this, *Spell, Hit.ImpactPoint, FieldScale, false);
	}
	if (const UMageSpellVfx* Look = MageVfx::Resolve(*this, *Spell))
	{
		if (AMageCharacter* Caster = Cast<AMageCharacter>(GetOwner()))
		{
			Caster->PlaySpellImpact(*Look, Hit.ImpactPoint, Hit.ImpactNormal);
		}
	}
	if (ReplayLook)
	{
		MageVfx::Broadcast(*this, ReplayLook->Impact, Hit.ImpactPoint, Hit.ImpactNormal);
	}
	Destroy();
}

void AMageSpellProjectile::OnOverlap(UPrimitiveComponent* Component, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool bFromSweep, const FHitResult& Hit)
{
	if (!HasAuthority() || IsActorBeingDestroyed() || !Spell)
	{
		return;
	}
	if (AMageSpellProjectile* Other = Cast<AMageSpellProjectile>(OtherActor))
	{
		if (!Other->Spell || Other->IsActorBeingDestroyed())
		{
			return;
		}
		const bool bThisIsSeed = Spell->SpellId == MageTags::SingularitySeed;
		const bool bOtherIsSeed = Other->Spell->SpellId == MageTags::SingularitySeed;
		const bool bCollapse = (bThisIsSeed && Other->Spell->SpellId == MageTags::ArcBolt)
			|| (bOtherIsSeed && Spell->SpellId == MageTags::ArcBolt);
		if (!bCollapse && GetInstigator() == Other->GetInstigator())
		{
			return;
		}
		if (bCollapse)
		{
			AMageSpellProjectile* Seed = bThisIsSeed ? this : Other;
			SpawnField(*Seed, *Seed->Spell, (GetActorLocation() + Other->GetActorLocation()) * 0.5,
				Seed->FieldScale, true);
		}
		else
		{
			const FVector Center = (GetActorLocation() + Other->GetActorLocation()) * 0.5;
			const UMageSpellVfx* OwnLook = MageVfx::Resolve(*this, *Spell);
			const UMageSpellVfx* OtherLook = MageVfx::Resolve(*Other, *Other->Spell);
			AMageSpellProjectile& Credit = GetInstigator() ? *this : *Other;
			if (ClashVfx)
			{
				MageVfx::Broadcast(Credit, ClashVfx->Impact, Center, GetActorForwardVector());
			}
			if (OwnLook)
			{
				MageVfx::Broadcast(Credit, OwnLook->Impact, Center, GetActorForwardVector(), 0.75f);
			}
			if (OtherLook && OtherLook != OwnLook)
			{
				MageVfx::Broadcast(Credit, OtherLook->Impact, Center, Other->GetActorForwardVector(), 0.75f);
			}
		}
		Other->Destroy();
		Destroy();
	}
	else if (AMageGravityField* Field = Cast<AMageGravityField>(OtherActor))
	{
		MageInteractions::ProjectileMeetsSeed(*this, *Field);
	}
	else if (AMageSpellZone* Zone = Cast<AMageSpellZone>(OtherActor))
	{
		MageInteractions::ProjectileMeetsZone(*this, *Zone);
	}
}

bool AMageSpellProjectile::Redirect(FVector Direction, APawn* NewOwner)
{
	if (!HasAuthority() || !Spell || Redirects >= 2 || IsActorBeingDestroyed() || Direction.IsNearlyZero())
	{
		return false;
	}
	++Redirects;
	Direction.Normalize();
	if (NewOwner)
	{
		Collision->ClearMoveIgnoreActors();
		SetOwner(NewOwner);
		SetInstigator(NewOwner);
		Collision->IgnoreActorWhenMoving(NewOwner, true);
	}
	Movement->Velocity = Direction * FMath::Max(100.0, Movement->Velocity.Size());
	SetActorRotation(Direction.Rotation());
	ForceNetUpdate();
	return true;
}

bool AMageSpellProjectile::BeginOrbit(AActor& Center, float Seconds)
{
	if (!HasAuthority() || bHasOrbited || IsActorBeingDestroyed())
	{
		return false;
	}
	bHasOrbited = true;
	OrbitCenter = &Center;
	OrbitAnchor = Center.GetActorLocation();
	OrbitDirection = GetActorForwardVector();
	OrbitStart = GetWorld()->GetTimeSeconds();
	OrbitDuration = FMath::Clamp(Seconds, 0.1f, 1.5f);
	Movement->bSimulationEnabled = false;
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetWorldTimerManager().SetTimer(OrbitTimer, this, &AMageSpellProjectile::TickOrbit, 0.04f, true);
	return true;
}

void AMageSpellProjectile::TickOrbit()
{
	const double Elapsed = GetWorld()->GetTimeSeconds() - OrbitStart;
	if (Elapsed >= OrbitDuration || !OrbitCenter.IsValid())
	{
		FinishOrbit();
		return;
	}
	OrbitAnchor = OrbitCenter->GetActorLocation();
	const FVector Offset = OrbitDirection.RotateAngleAxis(Elapsed * 540.0, FVector::UpVector).GetSafeNormal2D() * 105.0;
	SetActorLocation(OrbitAnchor + Offset + FVector(0.0, 0.0, 55.0));
}

void AMageSpellProjectile::FinishOrbit()
{
	GetWorldTimerManager().ClearTimer(OrbitTimer);
	const FVector Outward = (GetActorLocation() - OrbitAnchor).GetSafeNormal2D();
	Movement->Velocity = (OrbitDirection + Outward * 0.35).GetSafeNormal() * Spell->Speed;
	if (OrbitCenter.IsValid()) { Collision->IgnoreActorWhenMoving(OrbitCenter.Get(), true); }
	Movement->bSimulationEnabled = true;
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

AMageGravityField::AMageGravityField()
{
	bReplicates = true;
	Volume = CreateDefaultSubobject<USphereComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->InitSphereRadius(1.0f);
	Volume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Volume->SetCollisionObjectType(ECC_WorldDynamic);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Volume);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	Visual->SetStaticMesh(Plane.Object);
	FieldVfx = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FieldVfx"));
	FieldVfx->SetupAttachment(Volume);
	FieldVfx->SetAutoActivate(false);
}

void AMageGravityField::Initialize(const UMageSpellData& InSpell, float InRadiusScale, bool bInCollapsed)
{
	Spell = &InSpell;
	Radius = InSpell.FieldRadius * InRadiusScale;
	CollapseKind = bInCollapsed ? EMageFieldCollapse::Electromagnetic : EMageFieldCollapse::None;
	Volume->SetSphereRadius(Radius);
}

void AMageGravityField::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Field();
	if (HasAuthority() && Spell)
	{
		if (IsCollapsed())
		{
			ApplyCollapse();
		}
		else
		{
			SetLifeSpan(Spell->FieldSeconds);
			GetWorldTimerManager().SetTimer(PullTimer, this, &AMageGravityField::PullNearby, 0.15f, true);
			Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		}
	}
}

void AMageGravityField::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMageGravityField, Spell);
	DOREPLIFETIME(AMageGravityField, Radius);
	DOREPLIFETIME(AMageGravityField, CollapseKind);
}

void AMageGravityField::OnRep_Field()
{
	if (!Spell || Radius <= UE_SMALL_NUMBER || GetNetMode() == NM_DedicatedServer || !HasActorBegunPlay())
	{
		return;
	}
	const UMageSpellVfx* Style = MageVfx::Resolve(*this, *Spell);
	Visual->SetRelativeScale3D(FVector(Radius / 50.0f, Radius / 50.0f, 1.0f));
	if (IsCollapsed())
	{
		if (!bPlayedCollapseVfx)
		{
			bPlayedCollapseVfx = true;
			FieldVfx->DeactivateImmediate();
			Visual->SetVisibility(false);
			if (Style)
			{
				const FMageNiagaraLook& Look = CollapseKind == EMageFieldCollapse::Implosion && Style->Implosion.System ? Style->Implosion : Style->Collapse;
				const FVector BurstOrigin = GetActorLocation() + FVector(0, 0, FMath::Clamp(Radius * 0.20f, 50.0f, 100.0f));
				MageVfx::SpawnBurst(*GetWorld(), Look, BurstOrigin, GetActorRotation(), Radius / FMath::Max(1.0f, Style->FieldReferenceRadius));
			}
		}
		return;
	}
	if (Style && Style->FieldRingMaterial)
	{
		Visual->SetMaterial(0, Style->FieldRingMaterial);
	}
	else
	{
		ApplyVisual(*Visual, *Spell, Spell->Tint);
	}
	if (Style && Style->Field.System && FieldVfx->GetAsset() != Style->Field.System)
	{
		FieldVfx->SetAsset(Style->Field.System);
		FieldVfx->SetRelativeScale3D(FVector(Style->Field.Scale * Radius / FMath::Max(1.0f, Style->FieldReferenceRadius)));
		FieldVfx->Activate();
	}
}

void AMageGravityField::TryCollapse(AMageSpellProjectile& Bolt, const UMageSpellData& BoltSpell)
{
	if (HasAuthority() && !IsCollapsed() && Spell && BoltSpell.SpellId == MageTags::ArcBolt)
	{
		CollapseKind = EMageFieldCollapse::Electromagnetic;
		Bolt.Destroy();
		ApplyCollapse();
	}
}

void AMageGravityField::AddCompression(int32 Threshold)
{
	if (HasAuthority() && !IsCollapsed() && Spell && ++Compression >= FMath::Clamp(Threshold, 2, 4))
	{
		CollapseKind = EMageFieldCollapse::Implosion;
		ApplyCollapse();
	}
}

bool AMageGravityField::CaptureShard(AMageSpellProjectile& Projectile, float Seconds)
{
	if (!IsCollapsed() && CapturedShards < 4 && Projectile.BeginOrbit(*this, Seconds))
	{
		++CapturedShards;
		return true;
	}
	return false;
}

void AMageGravityField::ApplyCollapse()
{
	GetWorldTimerManager().ClearTimer(PullTimer);
	Volume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetLifeSpan(0.4f);
	OnRep_Field();
	ForceNetUpdate();
	if (UAbilitySystemComponent* Source = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetInstigator()))
	{
		FCollisionQueryParams Query;
		Query.AddIgnoredActor(GetInstigator());
		TArray<FOverlapResult> Results;
		GetWorld()->OverlapMultiByObjectType(Results, GetActorLocation(), FQuat::Identity,
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Query);
		TSet<AActor*> Processed;
		for (const FOverlapResult& Result : Results)
		{
			AActor* Target = Result.GetActor();
			if (Target && !Processed.Contains(Target))
			{
				Processed.Add(Target);
				MageCombat::DamageActor(*Source, Target, Spell->CollapseDamage);
				if (Processed.Num() >= MaxAreaTargets)
				{
					break;
				}
			}
		}
	}
}

void AMageGravityField::PullNearby()
{
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(GetInstigator());
	TArray<FOverlapResult> Results;
	GetWorld()->OverlapMultiByObjectType(Results, GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Query);
	TSet<ACharacter*> Processed;
	for (const FOverlapResult& Result : Results)
	{
		ACharacter* Target = Cast<ACharacter>(Result.GetActor());
		if (Target && !Processed.Contains(Target))
		{
			Processed.Add(Target);
			const FVector Offset = GetActorLocation() - Target->GetActorLocation();
			if (Offset.SizeSquared2D() > FMath::Square(65.0))
			{
				Target->GetCharacterMovement()->AddImpulse(Offset.GetSafeNormal2D() * Spell->PullSpeed, true);
			}
			if (Processed.Num() >= MaxAreaTargets)
			{
				break;
			}
		}
	}
}

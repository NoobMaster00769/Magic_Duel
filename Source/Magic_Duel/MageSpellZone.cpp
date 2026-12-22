#include "MageSpellZone.h"

#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MageCombatEffect.h"
#include "MageGameMode.h"
#include "MageInteractionResolver.h"
#include "MageSpellActors.h"
#include "MageSpellData.h"
#include "MageSpellExecution.h"
#include "MageSpellVfx.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AMageSpellZone::AMageSpellZone()
{
	bReplicates = true;
	SetNetUpdateFrequency(20.0f);
	Volume = CreateDefaultSubobject<USphereComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Volume->SetCollisionObjectType(ECC_WorldDynamic);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	ReflectVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("DirectionalReflector"));
	ReflectVolume->SetupAttachment(Volume);
	ReflectVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ReflectVolume->SetCollisionObjectType(ECC_WorldDynamic);
	ReflectVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	ReflectVolume->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	Marker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EditableMarker"));
	Marker->SetupAttachment(Volume);
	Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Marker->SetStaticMesh(Cylinder.Object);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	WallMesh = Cube.Object;
	ZoneVfx = CreateDefaultSubobject<UNiagaraComponent>(TEXT("ZoneVfx"));
	ZoneVfx->SetupAttachment(Volume);
	ZoneVfx->SetAutoActivate(false);
}

void AMageSpellZone::Initialize(const UMageSpellData& Definition, float InRadius, int32 InDepth)
{
	Spell = &Definition;
	Radius = FMath::Clamp(InRadius, 30.0f, 1000.0f);
	Depth = InDepth;
	CurrentRadius = IsWave() ? 1.0f : Radius;
}

bool AMageSpellZone::IsWave() const
{
	return Spell && (Spell->Execution == EMageSpellExecution::Pulse || Spell->Execution == EMageSpellExecution::Crescendo);
}

bool AMageSpellZone::IsConductive() const
{
	return Spell && (Spell->Execution == EMageSpellExecution::ConductiveField || Spell->Execution == EMageSpellExecution::Lattice);
}

bool AMageSpellZone::IsReflector() const
{
	return Spell && (Spell->Execution == EMageSpellExecution::Reflector || Spell->Execution == EMageSpellExecution::Cathedral);
}

void AMageSpellZone::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && !Spell && ArenaDefinition)
	{
		Initialize(*ArenaDefinition, ArenaDefinition->FieldRadius);
	}
	UpdateVisual();
	if (HasAuthority() && Spell)
	{
		Started = GetWorld()->GetTimeSeconds();
		if (IsReflector())
		{
			ReflectVolume->SetBoxExtent(FVector(12.0, Radius, 90.0));
			ReflectVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		}
		else if (!IsWave())
		{
			Volume->SetSphereRadius(Radius);
			Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		}
		// A field may opt in to a one-shot release at its actual formation point.
		if (!IsWave() && !ArenaDefinition)
		{
			if (const UMageSpellVfx* Look = MageVfx::Resolve(*this, *Spell))
			{
				const FVector Origin = GetActorLocation() + FVector(0, 0, IsReflector() ? 0.0f : 45.0f);
				const FVector Direction = IsReflector() ? GetActorForwardVector() : FVector::UpVector;
				MageVfx::Broadcast(*this, Look->Release, Origin, Direction, Radius / FMath::Max(1.0f, Look->FieldReferenceRadius));
			}
		}
		if (!ArenaDefinition || IsWave()) { SetLifeSpan(IsWave() ? FMath::Clamp(Spell->PulseSeconds, 0.1f, 2.0f) *
			(Spell->Execution == EMageSpellExecution::Crescendo ? FMath::Clamp(Spell->Count, 1, 3) : 1) + 0.15f
			: FMath::Clamp(Spell->FieldSeconds, 0.2f, 8.0f)); }
		GetWorldTimerManager().SetTimer(AdvanceTimer, this, &AMageSpellZone::Advance, 0.045f, true);
	}
}

void AMageSpellZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMageSpellZone, Spell);
	DOREPLIFETIME(AMageSpellZone, Radius);
	DOREPLIFETIME(AMageSpellZone, CurrentRadius);
}

void AMageSpellZone::UpdateVisual()
{
	if (!Spell) { return; }
	if (IsReflector())
	{
		Marker->SetStaticMesh(WallMesh);
		Marker->SetRelativeScale3D(FVector(0.24, Radius / 50.0, 1.8));
	}
	else
	{
		Marker->SetRelativeScale3D(FVector(CurrentRadius / 50.0, CurrentRadius / 50.0, 0.018));
	}
	if (Spell->VisualMaterial) { Marker->SetMaterial(0, Spell->VisualMaterial); }
	const UMageSpellVfx* Style = MageVfx::Resolve(*this, *Spell);
	if (Style && GetNetMode() != NM_DedicatedServer)
	{
		if (Style->FieldRingMaterial) { Marker->SetMaterial(0, Style->FieldRingMaterial); }
		if (Style->Field.System)
		{
			ZoneVfx->SetRelativeScale3D(FVector(Style->Field.Scale * FMath::Max(0.01f, CurrentRadius / FMath::Max(1.0f, Style->FieldReferenceRadius))));
			if (ZoneVfx->GetAsset() != Style->Field.System) { ZoneVfx->SetAsset(Style->Field.System); ZoneVfx->Activate(); }
		}
	}
}

void AMageSpellZone::Discharge(float Damage, TSet<AActor*>& HitTargets)
{
	MageExecution::DamageArea(*this, GetActorLocation(), Radius, Damage, HitTargets);
}

void AMageSpellZone::ScheduleDischarge(float Delay, float Damage, APawn* TriggeringMage)
{
	if (HasAuthority() && !GetWorldTimerManager().IsTimerActive(DischargeTimer))
	{
		ScheduledDamage = Damage;
		ScheduledCredit = GetInstigator() ? GetInstigator() : TriggeringMage;
		if (ScheduledCredit.IsValid())
		{
			MageVfx::Broadcast(*ScheduledCredit.Get(), MageVfx::GetLibrary(*this).ResonantCharge, GetActorLocation(), FVector::UpVector, Radius / 240.0f);
		}
		GetWorldTimerManager().SetTimer(DischargeTimer, this, &AMageSpellZone::TriggerScheduledDischarge, FMath::Clamp(Delay, 0.1f, 2.0f), false);
	}
}

void AMageSpellZone::TriggerScheduledDischarge()
{
	TSet<AActor*> Hit;
	if (ScheduledCredit.IsValid())
	{
		MageExecution::DamageArea(*ScheduledCredit.Get(), GetActorLocation(), Radius, ScheduledDamage, Hit);
		MageVfx::Broadcast(*ScheduledCredit.Get(), MageVfx::GetLibrary(*this).ResonantDischarge, GetActorLocation(), FVector::UpVector, Radius / 240.0f);
	}
}

bool AMageSpellZone::CaptureProjectile(AMageSpellProjectile& Projectile, float Seconds)
{
	if (CapturedProjectiles < 4 && Projectile.BeginOrbit(*this, Seconds))
	{
		++CapturedProjectiles;
		return true;
	}
	return false;
}

void AMageSpellZone::Advance()
{
	if (!Spell) { Destroy(); return; }
	const UMageSpellVfx* Look = MageVfx::Resolve(*this, *Spell);
	if (IsWave())
	{
		const float Period = FMath::Clamp(Spell->PulseSeconds, 0.1f, 2.0f);
		const double Elapsed = GetWorld()->GetTimeSeconds() - Started;
		const int32 Count = Spell->Execution == EMageSpellExecution::Crescendo ? FMath::Clamp(Spell->Count, 1, 3) : 1;
		const int32 Wave = FMath::Min(FMath::FloorToInt(Elapsed / Period), Count - 1);
		if (Wave != WaveIndex)
		{
			WaveIndex = Wave;
			HitThisWave.Reset();
			TouchedMagic.Reset();
			if (Look)
			{
				MageVfx::Broadcast(*this, Look->Release, GetActorLocation() + FVector(0, 0, 45.0f),
					FVector::UpVector, Radius / FMath::Max(1.0f, Look->FieldReferenceRadius));
			}
		}
		CurrentRadius = Radius * FMath::Clamp((Elapsed - Wave * Period) / Period, 0.0, 1.0);
		UpdateVisual();
		const TSet<AActor*> Before = HitThisWave;
		MageExecution::DamageArea(*this, GetActorLocation(), CurrentRadius, Spell->Damage * (1.0f + Wave * 0.25f), HitThisWave);
		if (Look)
		{
			for (AActor* Hit : HitThisWave) { if (IsValid(Hit) && !Before.Contains(Hit)) { MageVfx::Broadcast(*this, Look->Impact, Hit->GetActorLocation(), FVector::UpVector); } }
		}
		for (TActorIterator<AMageGravityField> Seed(GetWorld()); Seed; ++Seed)
		{
			if (!TouchedMagic.Contains(*Seed) && FVector::Dist2D(Seed->GetActorLocation(), GetActorLocation()) <= CurrentRadius + Seed->GetFieldRadius())
			{
				TouchedMagic.Add(*Seed);
				MageInteractions::PulseMeetsSeed(*this, **Seed);
			}
		}
		for (TActorIterator<AMageSpellZone> Zone(GetWorld()); Zone; ++Zone)
		{
			if (*Zone != this && !TouchedMagic.Contains(*Zone) && FVector::Dist2D(Zone->GetActorLocation(), GetActorLocation()) <= CurrentRadius + Zone->GetRadius())
			{
				TouchedMagic.Add(*Zone);
				MageInteractions::PulseMeetsZone(*this, **Zone);
			}
		}
	}
	else if (Spell->Execution == EMageSpellExecution::Lattice || Spell->Execution == EMageSpellExecution::ConductiveField)
	{
		const TSet<AActor*> PreviouslyHit = HitThisWave;
		Discharge(Spell->Damage, HitThisWave);
		if (Look)
		{
			for (AActor* Hit : HitThisWave) { if (IsValid(Hit) && !PreviouslyHit.Contains(Hit)) { MageVfx::Broadcast(*this, Look->Impact, Hit->GetActorLocation(), FVector::UpVector); } }
		}
		if (Spell->Execution == EMageSpellExecution::Lattice && HitThisWave.Num() > PreviouslyHit.Num())
		{
			for (AActor* Hit : HitThisWave)
			{
				if (ACharacter* Target = Cast<ACharacter>(Hit); IsValid(Target) && !PreviouslyHit.Contains(Hit))
				{
					Target->GetCharacterMovement()->StopMovementImmediately();
					if (UAbilitySystemComponent* System = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target))
					{
						MageCombat::ApplyTimedState(*System, MageTags::HitStun, 0.55f);
					}
				}
			}
		}
	}
}

#include "MageSpellExecution.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "MageCharacter.h"
#include "MageCombatEffect.h"
#include "MageGameMode.h"
#include "MageInteractionResolver.h"
#include "MagePlayerState.h"
#include "MageSpellActors.h"
#include "MageSpellData.h"
#include "MageSpellZone.h"
#include "MageSpellVfx.h"

namespace
{
	constexpr int32 MaxTargets = 8;
	AActor* GetCaster(AActor& Source) { return Source.GetInstigator() ? Source.GetInstigator() : &Source; }

	FVector AimGround(AMageCharacter& Caster, FVector Direction, float Range)
	{
		const FVector Start = Caster.GetPawnViewLocation();
		FVector End = Start + Direction * Range;
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(MageGround), false, &Caster);
		if (Caster.GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query)) { End = Hit.ImpactPoint; }
		if (Caster.GetWorld()->LineTraceSingleByObjectType(Hit, End + FVector(0,0,180), End - FVector(0,0,650),
			FCollisionObjectQueryParams(ECC_WorldStatic), Query)) { End = Hit.ImpactPoint; }
		else { End.Z = Caster.GetActorLocation().Z - 80.0; }
		return End + FVector(0,0,12);
	}

	bool SpawnProjectiles(AMageCharacter& Caster, const AMageGameMode& Mode, const UMageSpellData& Spell, FVector Direction, const UMageSpellVfx* ReplayLook = nullptr)
	{
		const int32 Count = Spell.Execution == EMageSpellExecution::Spread ? FMath::Clamp(Spell.Count, 1, 7) : 1;
		bool bSpawned = false;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Offset = Count == 1 ? 0.0f : (Index / static_cast<float>(Count - 1) - 0.5f) * FMath::Clamp(Spell.SpreadDegrees, 0.0f, 30.0f);
			const FVector Flight = Direction.RotateAngleAxis(Offset, FVector::UpVector);
			const FTransform Transform(Flight.Rotation(), Caster.GetPawnViewLocation());
			if (AMageSpellProjectile* Projectile = Caster.GetWorld()->SpawnActorDeferred<AMageSpellProjectile>(AMageSpellProjectile::StaticClass(),
				Transform, &Caster, &Caster, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				Projectile->Initialize(Spell, Mode.GetFieldRadiusScale(Spell.Discipline), ReplayLook);
				Projectile->FinishSpawning(Transform);
				bSpawned = true;
			}
		}
		return bSpawned;
	}
}

const AMageGameMode* MageExecution::Mode(const AActor& Source)
{
	return Source.GetWorld()->GetAuthGameMode<AMageGameMode>();
}

void MageExecution::DamageArea(AActor& Source, FVector Center, float Radius, float Damage, TSet<AActor*>& HitTargets)
{
	if (!Source.HasAuthority() || HitTargets.Num() >= MaxTargets || Radius <= 0) { return; }
	AActor* Caster = GetCaster(Source);
	UAbilitySystemComponent* System = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Caster);
	if (!System) { return; }
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MageArea), false, Caster);
	Query.AddIgnoredActor(&Source);
	TArray<FOverlapResult> Results;
	Source.GetWorld()->OverlapMultiByObjectType(Results, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(FMath::Min(Radius, 1000.0f)), Query);
	for (const FOverlapResult& Result : Results)
	{
		AActor* Target = Result.GetActor();
		if (!Target || HitTargets.Contains(Target)) { continue; }
		const AMageSpellZone* Zone = Cast<AMageSpellZone>(&Source);
		if (Zone && Zone->GetDepth() > 0 && FVector::DotProduct((Target->GetActorLocation() - Center).GetSafeNormal2D(), Source.GetActorForwardVector()) < 0.25f)
		{
			continue;
		}
		FCollisionQueryParams Sight(Query);
		Sight.AddIgnoredActor(Target);
		if (!Source.GetWorld()->LineTraceTestByChannel(Center, Target->GetActorLocation(), ECC_Visibility, Sight)
			&& MageCombat::DamageActor(*System, Target, Damage))
		{
			HitTargets.Add(Target);
			if (HitTargets.Num() >= MaxTargets) { break; }
		}
	}
}

AMageSpellZone* MageExecution::SpawnZone(AActor& Source, const UMageSpellData& Spell, FVector Center, FVector Forward, float Radius, int32 Depth)
{
	APawn* Caster = Cast<APawn>(GetCaster(Source));
	if (!Source.HasAuthority() || !Caster || Depth > 2) { return nullptr; }
	int32 Count = 0;
	for (TActorIterator<AMageSpellZone> Existing(Source.GetWorld()); Existing; ++Existing)
	{
		if (Existing->GetInstigator() == Caster) { ++Count; }
	}
	if (Count >= 12) { return nullptr; }
	const FTransform Transform(Forward.GetSafeNormal2D().Rotation(), Center);
	AMageSpellZone* Zone = Source.GetWorld()->SpawnActorDeferred<AMageSpellZone>(AMageSpellZone::StaticClass(), Transform,
		Caster, Caster, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Zone)
	{
		Zone->Initialize(Spell, Radius, Depth);
		Zone->FinishSpawning(Transform);
	}
	return Zone;
}

bool MageExecution::Cast(AMageCharacter& Caster, const AMageGameMode& GameMode, const UMageSpellData& Spell, FVector Direction)
{
	UAbilitySystemComponent* System = Caster.GetAbilitySystemComponent();
	AMagePlayerState* State = Caster.GetPlayerState<AMagePlayerState>();
	if (!Caster.HasAuthority() || !System || !State) { return false; }
	const float Range = FMath::Clamp(Spell.Range, 100.0f, 3000.0f);
	const float Radius = FMath::Clamp(Spell.FieldRadius * GameMode.GetFieldRadiusScale(Spell.Discipline), 100.0f, 1000.0f);
	const float Resonance = GameMode.GetResonanceScale(Spell.Discipline);
	const UMageSpellVfx* Look = MageVfx::Resolve(Caster, Spell);
	switch (Spell.Execution)
	{
	case EMageSpellExecution::Projectile:
	case EMageSpellExecution::Spread:
		if (SpawnProjectiles(Caster, GameMode, Spell, Direction)) { State->RecordProjectile(Spell, Direction); return true; }
		return false;
	case EMageSpellExecution::Replay:
		if (const UMageSpellData* Last = State->GetRememberedSpell())
		{
			if (!SpawnProjectiles(Caster, GameMode, *Last, State->GetRememberedDirection(), Look)) { return false; }
			if (Look)
			{
				FVector Origin = Caster.GetPawnViewLocation();
				Caster.GetCastingHandOrigin(*Look, State->GetRememberedDirection(), Origin);
				Caster.PlayVisualBurst(Look->Release, Origin, State->GetRememberedDirection(), 1.0f);
			}
			return true;
		}
		return false;
	case EMageSpellExecution::Line:
	case EMageSpellExecution::Disrupt:
	{
		const FVector Start = Caster.GetPawnViewLocation();
		FVector End = Start + Direction * Range;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(MageLine), false, &Caster);
		FHitResult Wall;
		if (Caster.GetWorld()->LineTraceSingleByObjectType(Wall, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Query)) { End = Wall.ImpactPoint; }
		if (Look) { Caster.PlayVisualLine(*Look, Start, End); }
		TArray<FHitResult> Hits;
		Caster.GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
			FCollisionShape::MakeSphere(FMath::Clamp(Spell.ProjectileRadius, 10.0f, 90.0f)), Query);
		TSet<AActor*> Applied;
		for (const FHitResult& Hit : Hits)
		{
			if (AActor* Target = Hit.GetActor(); Target && !Applied.Contains(Target) && MageCombat::DamageActor(*System, Target, Spell.Damage * Resonance))
			{
				Applied.Add(Target);
				if (Look) { Caster.PlaySpellImpact(*Look, Hit.ImpactPoint, Hit.ImpactNormal); }
				if (Spell.Execution == EMageSpellExecution::Disrupt) { MageCombat::InterruptChannel(Target); break; }
				if (Applied.Num() >= MaxTargets) { break; }
			}
		}
		return true;
	}
	case EMageSpellExecution::Repulse:
	{
		if (Look) { Caster.PlayVisualBurst(Look->Release, Caster.GetActorLocation() - FVector(0,0,75), FVector::UpVector, Radius / FMath::Max(1.0f, Look->FieldReferenceRadius)); }
		TSet<AActor*> Hit;
		DamageArea(Caster, Caster.GetActorLocation(), Radius, Spell.Damage, Hit);
		for (AActor* Actor : Hit)
		{
			if (Look) { Caster.PlaySpellImpact(*Look, Actor->GetActorLocation(), FVector::UpVector); }
			if (ACharacter* Target = Cast<ACharacter>(Actor)) { Target->LaunchCharacter((Target->GetActorLocation() - Caster.GetActorLocation()).GetSafeNormal2D() * FMath::Clamp(Spell.PullSpeed * Resonance, 0.0f, 900.0f), true, false); }
		}
		return true;
	}
	case EMageSpellExecution::Array:
	{
		for (TActorIterator<AMageSpellZone> Zone(Caster.GetWorld()); Zone; ++Zone)
		{
			if (Zone->GetInstigator() == &Caster && Zone->IsConductive())
			{
				MageInteractions::DischargeNetwork(Caster, **Zone, Spell.Damage * Resonance, Look);
				return true;
			}
		}
		return false;
	}
	case EMageSpellExecution::Pulse:
	case EMageSpellExecution::Crescendo:
	case EMageSpellExecution::Orbit:
		return SpawnZone(Caster, Spell, Caster.GetActorLocation() - FVector(0,0,80), Direction, Radius) != nullptr;
	case EMageSpellExecution::Cathedral:
	{
		const FVector Center = AimGround(Caster, Direction, Range) + FVector(0,0,90);
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal2D();
		bool bAny = false;
		for (int32 Index = -1; Index <= 1; ++Index)
		{
			bAny |= SpawnZone(Caster, Spell, Center + Side * (Index * Radius * 1.6), Direction.RotateAngleAxis(Index * 32.0f, FVector::UpVector), Radius) != nullptr;
		}
		return bAny;
	}
	case EMageSpellExecution::Reflector:
		return SpawnZone(Caster, Spell, AimGround(Caster, Direction, Range) + FVector(0,0,90), Direction, Radius) != nullptr;
	default:
		return SpawnZone(Caster, Spell, AimGround(Caster, Direction, Range), Direction, Radius) != nullptr;
	}
}

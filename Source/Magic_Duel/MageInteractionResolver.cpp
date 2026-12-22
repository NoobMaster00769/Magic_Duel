#include "MageInteractionResolver.h"

#include "EngineUtils.h"
#include "MageGameMode.h"
#include "MageSpellActors.h"
#include "MageSpellData.h"
#include "MageSpellExecution.h"
#include "MageSpellZone.h"
#include "MageSpellVfx.h"

namespace
{
	const UMageInteractionRules& Rules(const AActor& Source)
	{
		const AMageGameMode* Mode = MageExecution::Mode(Source);
		return Mode ? Mode->GetRules() : *GetDefault<UMageInteractionRules>();
	}
}

void MageInteractions::DischargeNetwork(AActor& Source, AMageSpellZone& Start, float Damage, const UMageSpellVfx* Look)
{
	const UMageInteractionRules& Config = Rules(Source);
	const FMageNiagaraLook& RelayLook = Look && Look->Release.System ? Look->Release : MageVfx::GetLibrary(Source).ConductiveLattice;
	const int32 Budget = FMath::Clamp(Config.MaxRelayNodes, 1, 4);
	TArray<AMageSpellZone*> Network{&Start};
	for (int32 Index = 0; Index < Network.Num() && Network.Num() < Budget; ++Index)
	{
		TArray<AMageSpellZone*> Neighbors;
		for (TActorIterator<AMageSpellZone> Node(Source.GetWorld()); Node; ++Node)
		{
			if (Node->IsConductive() && !Network.Contains(*Node) && FVector::Distance(Node->GetActorLocation(), Network[Index]->GetActorLocation()) <= FMath::Clamp(Config.LinkRange, 100.0f, 1800.0f))
			{
				Neighbors.Add(*Node);
			}
		}
		Neighbors.Sort([Origin = Network[Index]->GetActorLocation()](const AMageSpellZone& A, const AMageSpellZone& B)
		{
			const double DA = FVector::DistSquared(A.GetActorLocation(), Origin);
			const double DB = FVector::DistSquared(B.GetActorLocation(), Origin);
			return DA == DB ? A.GetFName().LexicalLess(B.GetFName()) : DA < DB;
		});
		for (AMageSpellZone* Node : Neighbors)
		{
			const FVector From = Network[Index]->GetActorLocation() + FVector(0,0,35);
			const FVector To = Node->GetActorLocation() + FVector(0,0,35);
			for (float Fraction : {0.33f, 0.67f})
			{
				MageVfx::Broadcast(Source, RelayLook, FMath::Lerp(From, To, Fraction), (To - From).GetSafeNormal(), 0.5f);
			}
			Network.Add(Node);
			if (Network.Num() >= Budget) { break; }
		}
	}
	TSet<AActor*> HitTargets;
	for (AMageSpellZone* Node : Network)
	{
		MageVfx::Broadcast(Source, RelayLook, Node->GetActorLocation() + FVector(0,0,25), FVector::UpVector, Node->GetRadius() / 240.0f);
		MageExecution::DamageArea(Source, Node->GetActorLocation(), Node->GetRadius(), Damage, HitTargets);
	}
	if (Look)
	{
		for (AActor* Target : HitTargets)
		{
			if (IsValid(Target)) { MageVfx::Broadcast(Source, Look->Impact, Target->GetActorLocation(), FVector::UpVector); }
		}
	}
}

void MageInteractions::ProjectileMeetsSeed(AMageSpellProjectile& Projectile, AMageGravityField& Seed)
{
	const UMageSpellData* Spell = Projectile.GetSpell();
	if (!Spell || Seed.IsCollapsed()) { return; }
	if (Spell->Discipline == MageTags::Storm)
	{
		Seed.TryCollapse(Projectile, *Spell);
	}
	else if (Spell->Discipline == MageTags::Prism)
	{
		if (Seed.CaptureShard(Projectile, Rules(Seed).OrbitSeconds))
		{
			MageVfx::Broadcast(Projectile, MageVfx::GetLibrary(Seed).FracturedOrbit, Seed.GetActorLocation() + FVector(0,0,70), FVector::UpVector, 0.8f);
		}
	}
}

void MageInteractions::ProjectileMeetsZone(AMageSpellProjectile& Projectile, AMageSpellZone& Zone)
{
	const UMageSpellData* Bolt = Projectile.GetSpell();
	const UMageSpellData* Field = Zone.GetSpell();
	if (!Bolt || !Field || Projectile.IsActorBeingDestroyed()) { return; }
	const UMageSpellVfx* Look = MageVfx::Resolve(Zone, *Field);
	if (Zone.IsConductive() && Bolt->Discipline == MageTags::Storm)
	{
		DischargeNetwork(Projectile, Zone, Rules(Zone).RelayDamage);
		Projectile.Destroy();
	}
	else if (Zone.IsReflector() && Projectile.GetInstigator() != Zone.GetInstigator())
	{
		const FVector Direction = Projectile.GetActorForwardVector();
		const FVector Normal = Zone.GetActorForwardVector();
		if (FVector::DotProduct(Direction, Normal) < -0.15)
		{
			if (Projectile.Redirect(FMath::GetReflectionVector(Direction, Normal), Zone.GetInstigator()) && Look)
			{
				MageVfx::Broadcast(Projectile, Look->Impact, Projectile.GetActorLocation(), Normal);
			}
		}
	}
	else if (Field->Execution == EMageSpellExecution::Orbit)
	{
		if (Zone.CaptureProjectile(Projectile, Rules(Zone).OrbitSeconds) && Look)
		{
			MageVfx::Broadcast(Projectile, Look->Impact, Projectile.GetActorLocation(), FVector::UpVector);
		}
	}
	else if (Field->Execution == EMageSpellExecution::Horizon)
	{
		const FVector Inward = (Zone.GetActorLocation() - Projectile.GetActorLocation()).GetSafeNormal2D();
		if (Projectile.Redirect((Projectile.GetActorForwardVector() + Inward * 0.65).GetSafeNormal()) && Look)
		{
			MageVfx::Broadcast(Projectile, Look->Impact, Projectile.GetActorLocation(), Inward);
		}
	}
}

void MageInteractions::PulseMeetsSeed(AMageSpellZone& Pulse, AMageGravityField& Seed)
{
	if (Pulse.GetSpell() && Pulse.GetSpell()->Discipline == MageTags::Echo)
	{
		Seed.AddCompression(Rules(Seed).CompressionThreshold);
	}
}

void MageInteractions::PulseMeetsZone(AMageSpellZone& Pulse, AMageSpellZone& Zone)
{
	const UMageSpellData* Echo = Pulse.GetSpell();
	const UMageSpellData* Target = Zone.GetSpell();
	if (!Echo || !Target || Echo->Discipline != MageTags::Echo) { return; }
	const UMageInteractionRules& Config = Rules(Zone);
	if (Target->Execution == EMageSpellExecution::ConductiveField)
	{
		Zone.ScheduleDischarge(Config.DischargeDelay, Config.RelayDamage, Pulse.GetInstigator());
	}
	else if (Zone.IsReflector() && Pulse.GetDepth() < FMath::Clamp(Config.MaxPulseBounces, 0, 2))
	{
		const FVector Incoming = (Zone.GetActorLocation() - Pulse.GetActorLocation()).GetSafeNormal2D();
		const FVector Reflected = FMath::GetReflectionVector(Incoming, Zone.GetActorForwardVector());
		const int32 Branches = Target->Execution == EMageSpellExecution::Cathedral ? 2 : 1;
		for (int32 Index = 0; Index < Branches; ++Index)
		{
			const FVector Direction = Reflected.RotateAngleAxis(Branches == 1 ? 0.0f : (Index == 0 ? -22.0f : 22.0f), FVector::UpVector);
			if (MageExecution::SpawnZone(Pulse, *Echo, Zone.GetActorLocation() + Direction * 80.0,
				Direction, Pulse.GetRadius() * 0.70f, Pulse.GetDepth() + 1))
			{
				MageVfx::Broadcast(Pulse, MageVfx::GetLibrary(Pulse).HarmonicRefraction, Zone.GetActorLocation(), Direction);
			}
		}
	}
}

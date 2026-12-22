#include "MageSpellVfx.h"

#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"
#include "MageCharacter.h"
#include "MageGameMode.h"
#include "ArcaneWeaving.h"
#include "MageImpactPresentation.h"
#include "MageSpellData.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

const UMageSpellVfx* UMageSpellPresentationLibrary::Find(FGameplayTag SpellId) const
{
	for (const FMageSpellLookEntry& Entry : SpellLooks)
	{
		if (Entry.SpellId == SpellId && Entry.Look) { return Entry.Look; }
	}
	return nullptr;
}

const UMageSpellPresentationLibrary& MageVfx::GetLibrary(const AActor& Source)
{
	const UWorld* World = Source.GetWorld();
	const AMageGameMode* Mode = World ? World->GetAuthGameMode<AMageGameMode>() : nullptr;
	if (!Mode && World)
	{
		if (const AGameStateBase* State = World->GetGameState()) { Mode = State->GetDefaultGameMode<AMageGameMode>(); }
	}
	if (!Mode) { Mode = GetDefault<AMageGameMode>(); }
	const UMageSpellPresentationLibrary* Library = Mode->GetPresentationLibrary();
	return Library ? *Library : *GetDefault<UMageSpellPresentationLibrary>();
}

const UMageSpellVfx* MageVfx::Resolve(const AActor& Source, const UMageSpellData& Spell)
{
	if (const UMageSpellVfx* Look = GetLibrary(Source).Find(Spell.SpellId)) { return Look; }
	return Spell.SpellVfx;
}

void MageVfx::Broadcast(AActor& Source, const FMageNiagaraLook& Look, const FVector& Origin, const FVector& Direction, float Scale)
{
	if (!Source.HasAuthority() || !Look.System) { return; }
	AMageCharacter* Caster = Cast<AMageCharacter>(&Source);
	if (!Caster) { Caster = Cast<AMageCharacter>(Source.GetInstigator()); }
	if (Caster) { Caster->PlayVisualBurst(Look, Origin, Direction, Scale); }
}

void MageVfx::SpawnBurst(UWorld& World, const FMageNiagaraLook& Look, const FVector& Origin,
	const FRotator& Rotation, float RadiusScale)
{
	if (!Look.System || World.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UNiagaraComponent* Burst = UNiagaraFunctionLibrary::SpawnSystemAtLocation(&World, Look.System, Origin,
		Rotation, FVector(Look.Scale * RadiusScale));
	if (Burst)
	{
		// A one-shot slot remains bounded if a looping system is assigned to it while tuning the VFX.
		float Window = 3.f;
		const AMageGameMode* ActiveMode = World.GetAuthGameMode<AMageGameMode>();
		if (!ActiveMode && World.GetGameState()) { ActiveMode = World.GetGameState()->GetDefaultGameMode<AMageGameMode>(); }
		if (ActiveMode && ActiveMode->SpellArtwork)
		{
			for (const FInkCue& Art : ActiveMode->SpellArtwork->Spells)
				if (Art.Burst == Look.System) { Window = FMath::Clamp(Art.BurstWindow, .08f, 3.f); break; }
		}
		FTimerHandle Cleanup;
		World.GetTimerManager().SetTimer(Cleanup, FTimerDelegate::CreateWeakLambda(Burst, [Burst]
		{
			Burst->DestroyComponent();
		}), Window, false);
	}
	if (UMageImpactPresentationSubsystem* Impact = World.GetSubsystem<UMageImpactPresentationSubsystem>();
		Impact && Impact->HandleCue(Look.System, Origin, Burst))
	{
		return;
	}
	if (Look.ImpactFrameStrength > 0.0f)
	{
		for (FConstPlayerControllerIterator Controller = World.GetPlayerControllerIterator(); Controller; ++Controller)
		{
			APlayerController* Player = Controller->Get();
			AMageCharacter* Mage = Player && Player->IsLocalController() ? Player->GetPawn<AMageCharacter>() : nullptr;
			if (Mage && FVector::DistSquared(Mage->GetActorLocation(), Origin) <= FMath::Square(Look.ImpactFrameRange))
			{
				Mage->PlayMangaImpact(Look.ImpactFrameStrength, Look.ImpactFrameSeconds);
			}
		}
	}
}

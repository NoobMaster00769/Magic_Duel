#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "../MageCharacter.h"
#include "../MageAnimationData.h"
#include "../MageCombatAttributes.h"
#include "../MageCombatEffect.h"
#include "../MageImpactPresentation.h"
#include "../MageInteractionResolver.h"
#include "../MagePlayerState.h"
#include "../MageSandbox.h"
#include "../MageSpellActors.h"
#include "../MageSpellData.h"
#include "../MageSpellExecution.h"
#include "../MageSpellZone.h"
#include "../MageSpellVfx.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "PlayInEditorDataTypes.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"
#include "TimerManager.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMageCatalogueTest, "MagicDuel.Sandbox.FullSpellCatalogue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
	UWorld* GetPlayWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.World() && Context.World()->GetNetMode() == NM_Standalone) { return Context.World(); }
		}
		return nullptr;
	}
	AMageSpellProjectile* SpawnTestProjectile(AMageCharacter& Caster, const UMageSpellData& Spell)
	{
		const FTransform Transform(FRotator(0,180,0), Caster.GetActorLocation() + FVector(0,0,400));
		AMageSpellProjectile* Projectile = Caster.GetWorld()->SpawnActorDeferred<AMageSpellProjectile>(AMageSpellProjectile::StaticClass(), Transform,
			&Caster, &Caster, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Projectile) { Projectile->Initialize(Spell, 1.0f); Projectile->FinishSpawning(Transform); }
		return Projectile;
	}

	bool HasEffect(const UWorld& World, const FMageNiagaraLook& Look)
	{
		if (!Look.System) { return false; }
		for (TObjectIterator<UNiagaraComponent> Effect; Effect; ++Effect)
		{
			if (Effect->GetWorld() == &World && Effect->GetAsset() == Look.System && Effect->IsActive()) { return true; }
		}
		return false;
	}
}

bool FMageCatalogueTest::RunTest(const FString& Parameters)
{
	if (GEditor->PlayWorld) { AddError(TEXT("Stop PIE first.")); return false; }
	ULevelEditorPlaySettings* Settings = DuplicateObject(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
	Settings->SetPlayNetMode(PIE_Standalone);
	Settings->SetRunUnderOneProcess(true);
	Settings->SetPlayNumberOfClients(1);
	FRequestPlaySessionParams Request;
	Request.EditorPlaySettings = Settings;
	Request.GlobalMapOverride = TEXT("/Game/Tests/L_MageSandbox");
	Request.bAllowOnlineSubsystem = false;
	GEditor->RequestPlaySession(Request);

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Index=0, bCast=false, bSawCast=false, bComboStarted=false,
		bCommitted=false, bSawPreparation=false, bSawRelease=false, bSawRecovery=false, bSawSignatureFx=false, bSawSignatureImpact=false, bCheckedCancel=false,
		Deadline=FPlatformTime::Seconds()+60.0, StepDeadline=0.0, DischargeTime=0.0]() mutable
	{
		if (FPlatformTime::Seconds() > Deadline) { AddError(TEXT("Catalogue test timed out.")); return true; }
		UWorld* World = GetPlayWorld();
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		AMageCharacter* Caster = Controller ? Controller->GetPawn<AMageCharacter>() : nullptr;
		AMageSandboxGameMode* Mode = World ? World->GetAuthGameMode<AMageSandboxGameMode>() : nullptr;
		AMagePlayerState* State = Caster ? Caster->GetPlayerState<AMagePlayerState>() : nullptr;
		UAbilitySystemComponent* System = Caster ? Caster->GetAbilitySystemComponent() : nullptr;
		if (!Mode || !State || !System || System->GetAvatarActor() != Caster) { return false; }
		TActorIterator<AMagePracticeTarget> Target(World);
		if (!Target) { AddError(TEXT("Missing practice target.")); return true; }
		const FGameplayTag Disciplines[] = {MageTags::Storm, MageTags::Gravity, MageTags::Prism, MageTags::Echo};
		const FVector Direction = (Target->GetActorLocation() - Caster->GetPawnViewLocation()).GetSafeNormal();
		const FVector Center = Target->GetActorLocation();
		const bool bCheckGestures = FParse::Param(FCommandLine::Get(), TEXT("MageGesturePreview"));
		auto ChargeSockets = [Caster]()
		{
			TArray<FName> Result;
			for (USceneComponent* Child : Caster->GetMesh()->GetAttachChildren())
			{
				if (IsValid(Child) && Child->ComponentHasTag(TEXT("MageHandCharge")) && Child->IsActive())
				{
					Result.Add(Child->GetAttachSocketName());
				}
			}
			return Result;
		};
		const UMageSpellData* Arc = Mode->GetSpell(MageTags::Storm,0);
		const UMageSpellData* Conductive = Mode->GetSpell(MageTags::Storm,1);
		if (!Arc || !Conductive) { AddError(TEXT("Spell library isn't wired into the sandbox mode.")); return true; }
		if (Index < 16)
		{
			const FGameplayTag Discipline = Disciplines[Index / 4];
			const UMageSpellData* Spell = Mode->GetSpell(Discipline, Index % 4);
			if (!Spell) { AddError(FString::Printf(TEXT("Missing spell slot %d"),Index)); return true; }
			const UMageSpellVfx* Look = MageVfx::Resolve(*Caster, *Spell);
			const FMageSpellAnimation* Animation = MageAnimation::GetLibrary(*Caster).Find(Spell->SpellId);
			if (!Look || !Look->Cast.System || !Look->Impact.System)
			{
				AddError(FString::Printf(TEXT("Missing presentation for %s"), *Spell->DisplayName.ToString()));
				return true;
			}
			if (!Animation || !Animation->Anticipation || !Animation->Release || !Animation->Recovery)
			{
				AddError(FString::Printf(TEXT("Missing three-phase animation for %s"), *Spell->DisplayName.ToString()));
				return true;
			}
			const bool bSignature = Spell->ResonanceCost > 0.0f;
			const UMageImpactPresentationSubsystem* Impact = World->GetSubsystem<UMageImpactPresentationSubsystem>();
			const UMageImpactProfile* SignatureImpact = bSignature && Impact && Impact->GetLibrary()
				? Impact->GetLibrary()->Find(Look->Release.System) : nullptr;
			if (bSignature && !SignatureImpact)
			{
				AddError(FString::Printf(TEXT("Missing signature impact profile for %s"), *Spell->DisplayName.ToString()));
				return true;
			}
			const auto ActiveClip = [Caster]() -> const UAnimSequenceBase*
			{
				const UAnimInstance* Instance = Caster->GetMesh()->GetAnimInstance();
				const UAnimMontage* Montage = Instance ? Instance->GetCurrentActiveMontage() : nullptr;
				return Montage ? Montage->GetFirstAnimReference() : nullptr;
			};
			if (!bCast)
			{
				Mode->ResetPractice();
				State->InitializeSecondaryDiscipline(Discipline);
				State->SelectSlot(Index % 4);
				if (Spell->Execution == EMageSpellExecution::Array) { MageExecution::SpawnZone(*Caster,*Conductive,Center,Direction,240); }
				if (Spell->Execution == EMageSpellExecution::Replay) { State->RecordProjectile(*Arc,Direction); }
				FGameplayEventData Event;
				Event.EventTag = MageTags::CastPrimary;
				Event.ContextHandle = System->MakeEffectContext();
				FHitResult Aim;
				Aim.TraceStart = Caster->GetPawnViewLocation();
				Aim.TraceEnd = Aim.TraceStart + Direction * 10000.0;
				Event.ContextHandle.AddHitResult(Aim);
				System->HandleGameplayEvent(Event.EventTag,&Event);
				bSawCast = HasEffect(*World, Look->Cast);
				bSawPreparation = ActiveClip() == Animation->Anticipation;
				if (bCheckGestures)
				{
					const TArray<FName> Sockets = ChargeSockets();
					TestTrue(TEXT("Retargeted gesture assigned"), Animation->Release->GetName().StartsWith(TEXT("AS_RK_")));
					TestTrue(TEXT("Primary charge attached"), Sockets.Contains(Look->CastingHand));
					TestTrue(TEXT("Supporting charge attached"), Look->SupportingHand.IsNone() || Sockets.Contains(Look->SupportingHand));
					TestEqual(TEXT("No duplicate charge"), Sockets.Num(), Look->SupportingHand.IsNone() ? 1 : 2);
					const FString Filename = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() /
						(FString(TEXT("Gesture_")) + Spell->DisplayName.ToString().Replace(TEXT(" "),TEXT("")) + TEXT(".png")));
					FTimerHandle Capture;
					World->GetTimerManager().SetTimer(Capture, FTimerDelegate::CreateLambda([Filename]
					{
						FScreenshotRequest::RequestScreenshot(Filename, false, false);
					}), MageAnimation::GetLibrary(*Caster).GetWindup(*Spell)*0.80f, false);
				}
				bSawRelease = false;
				bSawRecovery = false;
				bSawSignatureFx = false;
				bSawSignatureImpact = false;
				bCommitted = false;
				StepDeadline = FPlatformTime::Seconds()+4.0;
				bCast = true;
			}
			else
			{
				const UAnimSequenceBase* Clip = ActiveClip();
				bSawPreparation |= Clip == Animation->Anticipation;
				bSawRelease |= Clip == Animation->Release;
				bSawRecovery |= Clip == Animation->Recovery;
				bSawCast |= HasEffect(*World, Look->Cast);
				if (bSignature && Controller->PlayerCameraManager)
				{
					const UMageImpactCameraModifier* Modifier = Cast<UMageImpactCameraModifier>(
						Controller->PlayerCameraManager->FindCameraModifierByClass(UMageImpactCameraModifier::StaticClass()));
					bSawSignatureImpact |= Modifier && Modifier->GetActiveProfile() == SignatureImpact;
				}
				if (Spell->ResonanceCost > 0.0f && !bSawSignatureFx && HasEffect(*World, Look->Release))
				{
					bSawSignatureFx = true;
					if (FParse::Param(FCommandLine::Get(), TEXT("MageMangaActionPreview")))
					{
						const FString Filename = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() /
							(FString(TEXT("MangaAction_")) + Spell->DisplayName.ToString().Replace(TEXT(" "), TEXT("")) + TEXT(".png")));
						FTimerHandle PreviewTimer;
						World->GetTimerManager().SetTimer(PreviewTimer, FTimerDelegate::CreateLambda([Filename]
						{
							FScreenshotRequest::RequestScreenshot(Filename, false, false);
						}), 0.15f, false);
					}
				}
				if (!bCommitted && System->HasMatchingGameplayTag(Spell->CooldownTag))
				{
					bCommitted = true;
					if (bCheckGestures)
					{
						TestTrue(TEXT("Charge removed on commit"), ChargeSockets().IsEmpty());
						int32 Flashes = 0;
						for (TObjectIterator<UNiagaraComponent> FX; FX; ++FX)
						{
							if (FX->GetWorld() == World && FX->GetAsset() == Look->Cast.System && FX->IsActive()) { ++Flashes; }
						}
						AddInfo(FString::Printf(TEXT("Gesture %s released %d palm flashes"), *Spell->DisplayName.ToString(), Flashes));
						TestTrue(TEXT("Bounded palm flashes"), Flashes >= 1 && Flashes <= 2);
						if (Spell->Execution == EMageSpellExecution::Cathedral)
						{
							TestEqual(TEXT("Wide cathedral gesture flashes at both hands"), Flashes, 2);
						}
					}
					if ((Index == 0 || Index == 4 || Index == 8 || Index == 12) && FParse::Param(FCommandLine::Get(),TEXT("MageAnimationPreview")))
					{
						const FString Filename = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() /
							(FString(TEXT("AnimationPreview_")) + Spell->DisplayName.ToString().Replace(TEXT(" "),TEXT("")) + TEXT(".png")));
						FScreenshotRequest::RequestScreenshot(Filename,false,false);
					}
					TestTrue(FString::Printf(TEXT("%s starts cast Niagara"), *Spell->DisplayName.ToString()), bSawCast);
					TestEqual(FString::Printf(TEXT("%s pays mana"), *Spell->DisplayName.ToString()),System->GetNumericAttribute(UMageCombatAttributes::GetManaAttribute()),100.0f-Spell->ManaCost);
					if (Spell->ResonanceCost > 0.0f) { TestTrue(TEXT("Signature consumes resonance"),System->GetNumericAttribute(UMageCombatAttributes::GetResonanceAttribute())<100.0f); }
				}
				if (bCommitted && bSawRecovery && (!bSignature || bSawSignatureImpact))
				{
					TestTrue(FString::Printf(TEXT("%s plays anticipation"), *Spell->DisplayName.ToString()), bSawPreparation);
					TestTrue(FString::Printf(TEXT("%s plays release"), *Spell->DisplayName.ToString()), bSawRelease);
					if (Spell->ResonanceCost > 0.0f)
					{
						TestTrue(FString::Printf(TEXT("%s plays its signature release effect"), *Spell->DisplayName.ToString()), bSawSignatureFx);
						TestTrue(FString::Printf(TEXT("%s activates its impact presentation profile"), *Spell->DisplayName.ToString()), bSawSignatureImpact);
					}
					AddInfo(FString::Printf(TEXT("Cast and all three animation phases verified: %s"),*Spell->DisplayName.ToString()));
					++Index; bCast=false;
				}
				else if (FPlatformTime::Seconds()>StepDeadline)
				{
					AddError(FString::Printf(TEXT("Cast or recovery did not complete: %s"),*Spell->DisplayName.ToString()));
					return true;
				}
			}
			return false;
		}
		if (!bCheckedCancel)
		{
			Mode->ResetPractice();
			const UMageSpellData* Signature = Mode->GetSpell(MageTags::Echo,3);
			State->InitializeSecondaryDiscipline(MageTags::Echo);
			State->SelectSlot(3);
			FGameplayEventData Event;
			Event.EventTag = MageTags::CastPrimary;
			Event.ContextHandle = System->MakeEffectContext();
			FHitResult Aim;
			Aim.TraceStart = Caster->GetPawnViewLocation();
			Aim.TraceEnd = Aim.TraceStart + Direction * 10000.0;
			Event.ContextHandle.AddHitResult(Aim);
			System->HandleGameplayEvent(Event.EventTag,&Event);
			TestTrue(TEXT("Signature is in interruptible preparation"),System->HasMatchingGameplayTag(MageTags::Channeling));
			MageCombat::InterruptChannel(Caster);
			if (bCheckGestures) { TestTrue(TEXT("Charge removed on interruption"), ChargeSockets().IsEmpty()); }
			TestFalse(TEXT("Cancel removes the channel"),System->HasMatchingGameplayTag(MageTags::Channeling));
			TestFalse(TEXT("Interrupted cast does not incur cooldown"),System->HasMatchingGameplayTag(Signature->CooldownTag));
			TestEqual(TEXT("Interrupted cast does not consume mana"),System->GetNumericAttribute(UMageCombatAttributes::GetManaAttribute()),100.0f);
			bCheckedCancel = true;
			return false;
		}
		if (!bComboStarted)
		{
			Mode->ResetPractice();
			const UMageSpellData* SeedDef = Mode->GetSpell(MageTags::Gravity,0);
			const UMageSpellData* Shard = Mode->GetSpell(MageTags::Prism,0);
			const UMageSpellData* Lattice = Mode->GetSpell(MageTags::Prism,2);
			const UMageSpellData* WallDef = Mode->GetSpell(MageTags::Prism,1);
			const UMageSpellData* PulseDef = Mode->GetSpell(MageTags::Echo,0);
			AMageSpellZone* Node = MageExecution::SpawnZone(*Caster,*Lattice,Center,Direction,200);
			AMageSpellProjectile* Bolt = SpawnTestProjectile(*Caster,*Arc);
			if (TestNotNull(TEXT("Relay node"),Node) && TestNotNull(TEXT("Relay bolt"),Bolt))
			{
				MageInteractions::ProjectileMeetsZone(*Bolt,*Node);
				TestTrue(TEXT("Conductive Lattice plays relay Niagara"), HasEffect(*World, MageVfx::GetLibrary(*Caster).ConductiveLattice));
				TestTrue(TEXT("Conductive Lattice consumes the bolt and routes damage"),Bolt->IsActorBeingDestroyed() || !IsValid(Bolt));
				TestTrue(TEXT("Relay damages opponent"),Target->GetAbilitySystemComponent()->GetNumericAttribute(UMageCombatAttributes::GetHealthAttribute())<100);
			}
			Mode->ResetPractice();
			const FTransform FieldTransform(FRotator::ZeroRotator,Center + FVector(0,0,200));
			AMageGravityField* Field = World->SpawnActorDeferred<AMageGravityField>(AMageGravityField::StaticClass(),FieldTransform,Caster,Caster,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			Field->Initialize(*SeedDef,1,false); Field->FinishSpawning(FieldTransform);
			AMageSpellProjectile* Crystal = SpawnTestProjectile(*Caster,*Shard);
			MageInteractions::ProjectileMeetsSeed(*Crystal,*Field);
			TestTrue(TEXT("Fractured Orbit plays capture Niagara"), HasEffect(*World, MageVfx::GetLibrary(*Caster).FracturedOrbit));
			TestEqual(TEXT("Fractured Orbit captures crystal collision"),Cast<UPrimitiveComponent>(Crystal->GetRootComponent())->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
			AMageSpellZone* Pulse = MageExecution::SpawnZone(*Caster,*PulseDef,Center + FVector(0,0,150),Direction,400);
			MageInteractions::PulseMeetsSeed(*Pulse,*Field);
			TestFalse(TEXT("First pulse does not implode"),Field->IsCollapsed());
			MageInteractions::PulseMeetsSeed(*Pulse,*Field);
			TestTrue(TEXT("Second compression creates Resonance Implosion"),Field->IsCollapsed());
			const UMageSpellVfx* SeedLook = MageVfx::Resolve(*Caster, *SeedDef);
			TestTrue(TEXT("Implosion plays a distinct Niagara burst"), SeedLook && HasEffect(*World, SeedLook->Implosion));
			AMageSpellZone* Wall = MageExecution::SpawnZone(*Caster,*WallDef,Center+FVector(400,0,100),FVector::ForwardVector,145);
			MageInteractions::PulseMeetsZone(*Pulse,*Wall);
			TestTrue(TEXT("Harmonic Refraction plays branch Niagara"), HasEffect(*World, MageVfx::GetLibrary(*Caster).HarmonicRefraction));
			bool bRefraction = false;
			for (TActorIterator<AMageSpellZone> Zone(World); Zone; ++Zone) { bRefraction |= Zone->GetDepth()>0; }
			TestTrue(TEXT("Harmonic Refraction spawns a bounded redirected wave"),bRefraction);
			Mode->ResetPractice();
			AMageSpellZone* Static = MageExecution::SpawnZone(*Caster,*Conductive,Center,Direction,240);
			Pulse = MageExecution::SpawnZone(*Caster,*PulseDef,Center+FVector(0,0,800),Direction,200);
			MageInteractions::PulseMeetsZone(*Pulse,*Static);
			TestTrue(TEXT("Resonant Discharge telegraphs the delayed detonation"), HasEffect(*World, MageVfx::GetLibrary(*Caster).ResonantCharge));
			DischargeTime = World->GetTimeSeconds()+0.65;
			bComboStarted = true;
			return false;
		}
		if (World->GetTimeSeconds() < DischargeTime) { return false; }
		TestTrue(TEXT("Resonant Discharge plays detonation Niagara"), HasEffect(*World, MageVfx::GetLibrary(*Caster).ResonantDischarge));
		TestTrue(TEXT("Resonant Discharge deals delayed node damage"),Target->GetAbilitySystemComponent()->GetNumericAttribute(UMageCombatAttributes::GetHealthAttribute())<=76.0f);
		Mode->ResetPractice();
		AMageSpellProjectile* First = SpawnTestProjectile(*Caster, *Arc);
		if (TestNotNull(TEXT("First clash projectile"), First))
		{
			const FTransform Transform(FRotator::ZeroRotator, First->GetActorLocation());
			AMageSpellProjectile* Second = World->SpawnActorDeferred<AMageSpellProjectile>(AMageSpellProjectile::StaticClass(),
				Transform, Caster, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (TestNotNull(TEXT("Opposing clash projectile"), Second))
			{
				Second->Initialize(*Arc, 1.0f);
				Second->FinishSpawning(Transform);
				const UMageSpellVfx* Clash = LoadObject<UMageSpellVfx>(nullptr,
					TEXT("/Game/VFX/AnimeInk/Action/Interactions/ProjectileClash/DA_ProjectileClashVfx.DA_ProjectileClashVfx"));
				TestTrue(TEXT("Opposed projectiles play the dedicated clash effect"), Clash && HasEffect(*World, Clash->Impact));
				TestTrue(TEXT("Ordinary clash still consumes both projectiles"),
					First->IsActorBeingDestroyed() && Second->IsActorBeingDestroyed());
			}
		}
		Mode->ResetPractice();
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}
#endif

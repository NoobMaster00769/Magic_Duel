#include "MageImpactPresentation.h"

#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "MageCharacter.h"
#include "MageGameMode.h"
#include "MageSpellVfx.h"
#include "GameFramework/GameStateBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	float Envelope(const FRuntimeFloatCurve& Curve, float Elapsed, float Delay, float Duration, float MaxDuration)
	{
		const float LocalTime = Elapsed - FMath::Clamp(Delay, 0.0f, 0.3f);
		const float Length = FMath::Clamp(Duration, 0.0f, MaxDuration);
		if (Length <= 0.0f || LocalTime < 0.0f || LocalTime >= Length) { return 0.0f; }
		return FMath::Clamp(Curve.GetRichCurveConst()->Eval(LocalTime / Length), 0.0f, 1.0f);
	}

	float EndTime(float Delay, float Duration, float MaxDuration)
	{
		return FMath::Clamp(Delay, 0.0f, 0.3f) + FMath::Clamp(Duration, 0.0f, MaxDuration);
	}
}

UMageImpactProfile::UMageImpactProfile()
{
	FRichCurve* Shake = ShakeEnvelope.GetRichCurve();
	Shake->AddKey(0.0f, 1.0f);
	Shake->AddKey(0.22f, 0.85f);
	Shake->AddKey(0.58f, 0.28f);
	Shake->AddKey(1.0f, 0.0f);

	FRichCurve* Zoom = ZoomEnvelope.GetRichCurve();
	Zoom->AddKey(0.0f, 0.0f);
	Zoom->AddKey(0.12f, 1.0f);
	Zoom->AddKey(0.32f, 0.82f);
	Zoom->AddKey(1.0f, 0.0f);

	FRichCurve* Frame = FrameEnvelope.GetRichCurve();
	Frame->AddKey(0.0f, 1.0f);
	Frame->AddKey(0.45f, 1.0f);
	Frame->AddKey(1.0f, 0.0f);
}

const UMageImpactProfile* UMageImpactPresentationLibrary::Find(const UNiagaraSystem* System) const
{
	for (const FMageImpactCueEntry& Entry : Cues)
	{
		if (Entry.System == System && Entry.Profile) { return Entry.Profile; }
	}
	return nullptr;
}

bool UMageImpactCameraModifier::TryStart(const UMageImpactProfile& Profile,
	const UMageImpactPresentationLibrary& Library, float Strength)
{
	if (!CameraOwner || !CameraOwner->GetWorld() || Strength <= 0.0f) { return false; }
	const double Now = CameraOwner->GetWorld()->GetTimeSeconds();
	const double SinceLast = Now - StartTime;
	// A major collision can replace a light contact. Repeated relay and pulse cues never stack camera offsets.
	if (ActiveProfile &&
		((SinceLast < FMath::Clamp(ActiveProfile->MinimumInterval, 0.05f, 1.0f) && Profile.Priority <= ActiveProfile->Priority)
		|| (SinceLast < ActiveDuration && Profile.Priority < ActiveProfile->Priority)))
	{
		return false;
	}
	ActiveProfile = &Profile;
	ActiveLibrary = &Library;
	Intensity = FMath::Clamp(Strength, 0.0f, 1.0f);
	StartTime = Now;
	ActiveDuration = FMath::Max3(
		EndTime(Profile.ShakeDelay, Profile.ShakeSeconds, 0.7f),
		EndTime(Profile.ZoomDelay, Profile.ZoomSeconds, 0.8f),
		EndTime(Profile.FrameDelay, Profile.FrameSeconds, 0.2f));
	UMaterialInterface* Parent = Profile.FrameMaterialOverride ? Profile.FrameMaterialOverride.Get() : Library.FrameMaterial.Get();
	if (FrameParent != Parent)
	{
		FrameParent = Parent;
		FrameInstance = Parent ? UMaterialInstanceDynamic::Create(Parent, this) : nullptr;
	}
	return true;
}

const UMageImpactProfile* UMageImpactCameraModifier::GetActiveProfile() const
{
	return CameraOwner && CameraOwner->GetWorld() && CameraOwner->GetWorld()->GetTimeSeconds() - StartTime < ActiveDuration
		? ActiveProfile.Get() : nullptr;
}

bool UMageImpactCameraModifier::ModifyCamera(float DeltaTime, FMinimalViewInfo& POV)
{
	const UMageImpactProfile* Profile = GetActiveProfile();
	if (!Profile || !ActiveLibrary || !ActiveLibrary->bEnabled) { return false; }
	const float Elapsed = static_cast<float>(CameraOwner->GetWorld()->GetTimeSeconds() - StartTime);
	const float Shake = Envelope(Profile->ShakeEnvelope, Elapsed, Profile->ShakeDelay, Profile->ShakeSeconds, 0.7f)
		* Intensity * FMath::Clamp(ActiveLibrary->ShakeScale, 0.0f, 2.0f);
	if (Shake > 0.0f)
	{
		const float T = (Elapsed - FMath::Clamp(Profile->ShakeDelay, 0.0f, 0.3f)) * FMath::Clamp(Profile->ShakeFrequency, 1.0f, 30.0f) * UE_TWO_PI;
		const FVector Oscillation(FMath::Sin(T), FMath::Cos(T * 1.11f), FMath::Sin(T * 0.83f + 0.6f));
		const FVector Offset = (Profile->ShakeLocation * Oscillation * Shake).GetClampedToMaxSize(24.0f);
		POV.Location += POV.Rotation.RotateVector(Offset);
		POV.Rotation += FRotator(
			FMath::Clamp(Profile->ShakeRotation.Pitch * Oscillation.Z * Shake, -5.0, 5.0),
			FMath::Clamp(Profile->ShakeRotation.Yaw * Oscillation.Y * Shake, -5.0, 5.0),
			FMath::Clamp(Profile->ShakeRotation.Roll * Oscillation.X * Shake, -3.0, 3.0));
	}
	const float Zoom = Envelope(Profile->ZoomEnvelope, Elapsed, Profile->ZoomDelay, Profile->ZoomSeconds, 0.8f)
		* Intensity * FMath::Clamp(ActiveLibrary->ZoomScale, 0.0f, 2.0f);
	// A fresh POV arrives every camera update; no accumulating camera transform or FOV changes.
	if (Zoom > 0.0f)
	{
		POV.FOV = FMath::Clamp(POV.FOV - FMath::Clamp(Profile->ZoomDegrees * Zoom, -12.0f, 12.0f), 5.0f, 170.0f);
	}
	const float Frame = Envelope(Profile->FrameEnvelope, Elapsed, Profile->FrameDelay, Profile->FrameSeconds, 0.2f)
		* Intensity * FMath::Clamp(ActiveLibrary->FrameScale, 0.0f, 1.0f) * Profile->FrameStrength;
	const bool bShowFrame = FrameInstance && Frame > 0.0f;
	if (bShowFrame || Profile->bOverrideMotionBlur)
	{
		FPostProcessSettings Settings;
		if (bShowFrame)
		{
			FrameInstance->SetScalarParameterValue(TEXT("FrameStrength"), FMath::Clamp(Frame, 0.0f, 1.0f));
			Settings.WeightedBlendables.Array.Emplace(1.0f, FrameInstance);
		}
		if (Profile->bOverrideMotionBlur)
		{
			Settings.bOverride_MotionBlurAmount = true;
			Settings.MotionBlurAmount = FMath::Clamp(Profile->MotionBlurAmount, 0.0f, 1.0f);
		}
		CameraOwner->AddCachedPPBlend(Settings, 1.0f, VTBlendOrder_Override);
	}
	return false;
}

UMageImpactPresentationSubsystem::UMageImpactPresentationSubsystem()
{
	static ConstructorHelpers::FObjectFinderOptional<UMageImpactPresentationLibrary> Default(
		TEXT("/Game/VFX/AnimeInk/Action/Impact/DA_MageImpactPresentationLibrary.DA_MageImpactPresentationLibrary"));
	Library = Default.Get();
}

bool UMageImpactPresentationSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::GamePreview;
}

bool UMageImpactPresentationSubsystem::HandleCue(const UNiagaraSystem* System, const FVector& Origin, UNiagaraComponent* Burst)
{
	const UMageImpactProfile* Profile = Library ? Library->Find(System) : nullptr;
	// A directly assigned beat wins. Styled systems otherwise inherit the source presentation's timing.
	if (!Profile && Library && System && GetWorld())
	{
		const AMageGameMode* Mode = GetWorld()->GetAuthGameMode<AMageGameMode>();
		if (!Mode && GetWorld()->GetGameState()) { Mode = GetWorld()->GetGameState()->GetDefaultGameMode<AMageGameMode>(); }
		if (Mode && Mode->SpellArtwork && Mode->GetPresentationLibrary())
		{
			const auto& Rules = Mode->InscriptionPreset ? Mode->InscriptionPreset->Rules : Mode->WeaveRules;
			for (const FInkCue& Art : Mode->SpellArtwork->Spells)
			{
				if (!Art.Look || !Rules.Techniques.IsValidIndex(int32(Art.Spell))) { continue; }
				const bool Contact = Art.Burst == System || Art.Look->Impact.System == System;
				if (!Contact && Art.Look->Cast.System != System && Art.Look->Release.System != System) { continue; }
				const FName Tag = Rules.Techniques[int32(Art.Spell)].AnimationTag;
				if (const auto* Original = Mode->GetPresentationLibrary()->Find(FGameplayTag::RequestGameplayTag(Tag, false)))
				{
					const auto& Cue = Contact ? Original->Impact : Art.Look->Cast.System == System ? Original->Cast : Original->Release;
					Profile = Library->Find(Cue.System);
				}
				break;
			}
		}
	}
	if (!Profile) { return false; }
	if (!Library->bEnabled || !GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) { return true; }
	const float Delay = FMath::Clamp(Profile->BeatDelay, 0.0f, 0.3f);
	if (Delay > 0.0f)
	{
		FTimerHandle BeatTimer;
		const TWeakObjectPtr<const UMageImpactProfile> WeakProfile(Profile);
		const TWeakObjectPtr<UNiagaraComponent> WeakBurst(Burst);
		GetWorld()->GetTimerManager().SetTimer(BeatTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakProfile, WeakBurst, Origin]
		{
			if (const UMageImpactProfile* DelayedProfile = WeakProfile.Get())
			{
				PlayBeat(*DelayedProfile, Origin, WeakBurst.Get());
			}
		}), Delay, false);
	}
	else
	{
		PlayBeat(*Profile, Origin, Burst);
	}
	return true;
}

void UMageImpactPresentationSubsystem::PlayBeat(const UMageImpactProfile& Profile, const FVector& Origin, UNiagaraComponent* Burst)
{
	UWorld* World = GetWorld();
	if (!World || !Library || !Library->bEnabled) { return; }
	const float OuterRadius = FMath::Clamp(Profile.OuterRadius, 100.0f, 4000.0f);
	const float FullRadius = FMath::Clamp(Profile.FullStrengthRadius, 0.0f, OuterRadius - 1.0f);
	float AcceptedStrength = 0.0f;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Player = It->Get();
		const AMageCharacter* Mage = Player && Player->IsLocalController() ? Player->GetPawn<AMageCharacter>() : nullptr;
		if (!Mage || !Player->PlayerCameraManager) { continue; }
		const float Distance = FVector::Dist(Mage->GetActorLocation(), Origin);
		if (Distance >= OuterRadius) { continue; }
		const float Strength = 1.0f - FMath::SmoothStep(FullRadius, OuterRadius, Distance);
		APlayerCameraManager* Manager = Player->PlayerCameraManager;
		UMageImpactCameraModifier* Modifier = Cast<UMageImpactCameraModifier>(Manager->FindCameraModifierByClass(UMageImpactCameraModifier::StaticClass()));
		if (!Modifier)
		{
			Modifier = Cast<UMageImpactCameraModifier>(Manager->AddNewCameraModifier(UMageImpactCameraModifier::StaticClass()));
		}
		if (Modifier && Modifier->TryStart(Profile, *Library, Strength))
		{
			AcceptedStrength = FMath::Max(AcceptedStrength, Strength);
		}
	}
	if (AcceptedStrength > 0.0f)
	{
		HoldPresentation(Profile, Origin, Burst, AcceptedStrength);
	}
}

void UMageImpactPresentationSubsystem::HoldPresentation(const UMageImpactProfile& Profile, const FVector& Origin,
	UNiagaraComponent* Burst, float Strength)
{
	UWorld* World = GetWorld();
	const float Duration = FMath::Clamp(Profile.HitStopSeconds * FMath::Clamp(Library->HitStopScale, 0.0f, 2.0f) * Strength, 0.0f, 0.15f);
	if (Duration <= 0.0f) { return; }
	const double Until = World->GetTimeSeconds() + Duration;
	if (Profile.bHoldCharacterPoses)
	{
		const float Radius = FMath::Clamp(Profile.PoseHoldRadius, 0.0f, 2000.0f);
		for (TActorIterator<AMageCharacter> Mage(World); Mage; ++Mage)
		{
			USkeletalMeshComponent* Mesh = Mage->GetMesh();
			if (!Mesh || !Mesh->GetSkeletalMeshAsset() || Mage->IsPlayingRootMotion()
				|| FVector::DistSquared(Mage->GetActorLocation(), Origin) > FMath::Square(Radius))
			{
				continue;
			}
			FHold* Existing = HeldMeshes.Find(Mesh);
			if (Existing) { Existing->Until = FMath::Max(Existing->Until, Until); }
			else { HeldMeshes.Add(Mesh, FHold{Until, static_cast<bool>(Mesh->bPauseAnims)}); }
			Mesh->bPauseAnims = true;
		}
	}
	if (Profile.bHoldImpactParticles && IsValid(Burst) && Burst->IsActive())
	{
		FHold* Existing = HeldBursts.Find(Burst);
		if (Existing) { Existing->Until = FMath::Max(Existing->Until, Until); }
		else { HeldBursts.Add(Burst, FHold{Until, Burst->IsPaused()}); }
		Burst->SetPaused(true);
	}
	if ((!HeldMeshes.IsEmpty() || !HeldBursts.IsEmpty()) && !World->GetTimerManager().IsTimerActive(ReleaseTimer))
	{
		World->GetTimerManager().SetTimer(ReleaseTimer, this, &UMageImpactPresentationSubsystem::ReleaseExpiredHolds, 0.01f, true);
	}
}

void UMageImpactPresentationSubsystem::ReleaseExpiredHolds()
{
	const double Now = GetWorld()->GetTimeSeconds();
	for (auto It = HeldMeshes.CreateIterator(); It; ++It)
	{
		USkeletalMeshComponent* Mesh = It.Key().Get();
		if (!Mesh || Now >= It.Value().Until)
		{
			if (Mesh) { Mesh->bPauseAnims = It.Value().bWasPaused; }
			It.RemoveCurrent();
		}
	}
	for (auto It = HeldBursts.CreateIterator(); It; ++It)
	{
		UNiagaraComponent* Burst = It.Key().Get();
		if (!Burst || Now >= It.Value().Until)
		{
			if (Burst) { Burst->SetPaused(It.Value().bWasPaused); }
			It.RemoveCurrent();
		}
	}
	if (HeldMeshes.IsEmpty() && HeldBursts.IsEmpty()) { GetWorld()->GetTimerManager().ClearTimer(ReleaseTimer); }
}

void UMageImpactPresentationSubsystem::ReleaseAllHolds()
{
	for (const auto& Entry : HeldMeshes)
	{
		if (USkeletalMeshComponent* Mesh = Entry.Key.Get()) { Mesh->bPauseAnims = Entry.Value.bWasPaused; }
	}
	for (const auto& Entry : HeldBursts)
	{
		if (UNiagaraComponent* Burst = Entry.Key.Get()) { Burst->SetPaused(Entry.Value.bWasPaused); }
	}
	HeldMeshes.Reset();
	HeldBursts.Reset();
}

void UMageImpactPresentationSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld()) { World->GetTimerManager().ClearAllTimersForObject(this); }
	ReleaseAllHolds();
	Super::Deinitialize();
}

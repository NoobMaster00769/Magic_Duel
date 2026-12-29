#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "../ArcaneWeaving.h"
#include "InputKeyEventArgs.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Editor.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "../MageCharacter.h"
#include "../MageCombatAttributes.h"
#include "../MageImpactPresentation.h"
#include "../MageMannyCharacter.h"
#include "../MagePlayerState.h"
#include "../MageSandbox.h"
#include "../MageSpellActors.h"
#include "../MageSpellData.h"
#include "../MageSpellVfx.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "PlayInEditorDataTypes.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMageFoundationTest, "MagicDuel.Foundation.ListenServer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMageSandboxCombatTest, "MagicDuel.Sandbox.Combat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMageMannyAnimationTest, "MagicDuel.Sandbox.MannyAnimation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMageImpactPresentationTest, "MagicDuel.Sandbox.ImpactPresentation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
	UWorld* FindPIEWorld(ENetMode NetMode)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.World();
			if (Context.WorldType == EWorldType::PIE && World && World->GetNetMode() == NetMode)
			{
				return World;
			}
		}
		return nullptr;
	}

	bool HasInitializedAvatar(const AMageCharacter* Pawn)
	{
		const UAbilitySystemComponent* AbilitySystem = Pawn ? Pawn->GetAbilitySystemComponent() : nullptr;
		return AbilitySystem && AbilitySystem->GetOwnerActor() == Pawn->GetPlayerState()
			&& AbilitySystem->GetAvatarActor() == Pawn
			&& AbilitySystem->GetSet<UMageCombatAttributes>() != nullptr;
	}
}

bool FMageFoundationTest::RunTest(const FString& Parameters)
{
	if (GEditor->PlayWorld)
	{
		AddError(TEXT("Stop the current Play In Editor session before running the foundation smoke test."));
		return false;
	}

	ULevelEditorPlaySettings* PlaySettings = DuplicateObject(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
	PlaySettings->SetPlayNetMode(PIE_ListenServer);
	PlaySettings->SetRunUnderOneProcess(true);
	PlaySettings->SetPlayNumberOfClients(2);
	FRequestPlaySessionParams PlayParams;
	PlayParams.EditorPlaySettings = PlaySettings;
	PlayParams.GlobalMapOverride = TEXT("/Engine/Maps/Templates/Template_Default");
	PlayParams.bAllowOnlineSubsystem = false;
	GEditor->RequestPlaySession(PlayParams);

	constexpr float TestHealth = 65.0f;
	constexpr float TestMana = 40.0f;
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([
		this, Deadline = FPlatformTime::Seconds() + 45.0, StartedInput = false, Regen = 0.f, RestRegen = 0.f,
		StartPosition = FVector::ZeroVector, StartYaw = 0.0, bSentImpact = false, SawImpact = false, ImpactDeadline = 0.0]() mutable
	{
		UWorld* Server = FindPIEWorld(NM_ListenServer);
		UWorld* Client = FindPIEWorld(NM_Client);
		APlayerController* Controller = Client ? Client->GetFirstPlayerController() : nullptr;
		AMageCharacter* ClientPawn = Controller ? Controller->GetPawn<AMageCharacter>() : nullptr;
		const AGameStateBase* GameState = Server ? Server->GetGameState() : nullptr;
		AMageCharacter* ServerPawn = nullptr;
		if (GameState && GameState->PlayerArray.Num() == 2 && HasInitializedAvatar(ClientPawn))
		{
			for (APlayerState* PlayerState : GameState->PlayerArray)
			{
				if (PlayerState->GetPlayerId() == ClientPawn->GetPlayerState()->GetPlayerId())
				{
					ServerPawn = PlayerState->GetPawn<AMageCharacter>();
					break;
				}
			}
		}

		if (HasInitializedAvatar(ServerPawn))
		{
			UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer());
			const UInputMappingContext* Mapping = FindObjectFast<UInputMappingContext>(ClientPawn, TEXT("MoveLookMapping"));
			const UInputAction* MoveAction = FindObjectFast<UInputAction>(ClientPawn, TEXT("MoveAction"));
			const UInputAction* LookAction = FindObjectFast<UInputAction>(ClientPawn, TEXT("MouseLookAction"));
			if (!Input || !Mapping || !MoveAction || !LookAction || !Input->HasMappingContext(Mapping))
			{
				if (FPlatformTime::Seconds() >= Deadline)
				{
					AddError(FString::Printf(TEXT("The owning client has no active Mage controls (subsystem=%d, mapping=%d, move=%d, look=%d)."),
						Input != nullptr, Mapping != nullptr, MoveAction != nullptr, LookAction != nullptr));
					return true;
				}
				return false;
			}
			const UMageCombatAttributes* ClientAttributes = ClientPawn->GetAbilitySystemComponent()->GetSet<UMageCombatAttributes>();
			if (!StartedInput)
			{
				// Pairing the second mage resets both pools. Wait for that round on both peers.
				auto* W = ServerPawn->Weaving.Get();
				if (!W->Other() || !ClientPawn->Weaving->Rival || W->Phase != EWeavePhase::Neutral ||
					ClientPawn->Weaving->Phase != EWeavePhase::Neutral)
				{
					if (FPlatformTime::Seconds() < Deadline) { return false; }
					AddError(TEXT("Duel did not finish pairing and countdown on both peers."));
					return true;
				}
				// Hold the replication probe constant on this PIE pawn until the client observes it.
				Regen = W->Rules.Regen;
				RestRegen = W->Rules.RestRegen;
				W->Rules.Regen = W->Rules.RestRegen = 0.f;
				TestEqual(TEXT("Client starts with full health"), ClientAttributes->GetHealth(), ClientAttributes->GetMaxHealth());
				TestEqual(TEXT("Client starts with full mana"), ClientAttributes->GetMana(), ClientAttributes->GetMaxMana());
				UAbilitySystemComponent* ServerAbilitySystem = ServerPawn->GetAbilitySystemComponent();
				ServerAbilitySystem->SetNumericAttributeBase(UMageCombatAttributes::GetHealthAttribute(), TestHealth);
				ServerAbilitySystem->SetNumericAttributeBase(UMageCombatAttributes::GetManaAttribute(), TestMana);
				StartPosition = ClientPawn->GetActorLocation();
				StartYaw = Controller->GetControlRotation().Yaw;
				Input->StartContinuousInputInjectionForAction(MoveAction, FInputActionValue(FVector2D(0.0, 1.0)), {}, {});
				Input->StartContinuousInputInjectionForAction(LookAction, FInputActionValue(FVector2D(4.0, 0.0)), {}, {});
				StartedInput = true;
			}

			const bool Moved = FVector::DistSquared2D(StartPosition, ClientPawn->GetActorLocation()) > FMath::Square(25.0);
			const bool Looked = !FMath::IsNearlyEqual(StartYaw, Controller->GetControlRotation().Yaw);
			if (Looked)
			{
				Input->StopContinuousInputInjectionForAction(LookAction);
			}
			const bool Replicated = ClientAttributes->GetHealth() == TestHealth && ClientAttributes->GetMana() == TestMana;
			if (bSentImpact || (Moved && Looked && Replicated) || FPlatformTime::Seconds() >= Deadline)
			{
				Input->StopContinuousInputInjectionForAction(MoveAction);
				Input->StopContinuousInputInjectionForAction(LookAction);
				if (!bSentImpact)
				{
					TestTrue(TEXT("Enhanced Input moved the owning pawn"), Moved);
					TestTrue(TEXT("Enhanced Input rotated the owning camera"), Looked);
					TestEqual(TEXT("Replicated health"), ClientAttributes->GetHealth(), TestHealth);
					TestEqual(TEXT("Replicated mana"), ClientAttributes->GetMana(), TestMana);
					ServerPawn->Weaving->Rules.Regen = Regen;
					ServerPawn->Weaving->Rules.RestRegen = RestRegen;
					const UMageSpellVfx* Clash = LoadObject<UMageSpellVfx>(nullptr, TEXT("/Game/VFX/AnimeInk/Action/Interactions/ProjectileClash/DA_ProjectileClashVfx.DA_ProjectileClashVfx"));
					if (!TestNotNull(TEXT("Network clash cue"), Clash)) { return true; }
					ServerPawn->PlayVisualBurst(Clash->Impact, ServerPawn->GetActorLocation(), FVector::UpVector, 1.0f);
					bSentImpact = true;
					ImpactDeadline = FPlatformTime::Seconds() + 2.0;
					return false;
				}
				const UMageImpactCameraModifier* Modifier = Controller->PlayerCameraManager
					? Cast<UMageImpactCameraModifier>(Controller->PlayerCameraManager->FindCameraModifierByClass(UMageImpactCameraModifier::StaticClass())) : nullptr;
				SawImpact |= Modifier && Modifier->GetActiveProfile();
				const bool RegenObserved = RestRegen <= 0.f || (ClientAttributes->GetMana() > TestMana &&
					ClientAttributes->GetMana() <= ServerPawn->Weaving->Mana() + KINDA_SMALL_NUMBER);
				if ((SawImpact && RegenObserved) || FPlatformTime::Seconds() >= ImpactDeadline)
				{
					TestTrue(TEXT("Replicated clash reaches the owning client's camera presentation"), SawImpact);
					TestTrue(TEXT("Owning client receives resumed server mana regeneration"), RegenObserved);
					TestEqual(TEXT("Impact does not dilate the server world"), Server->GetWorldSettings()->GetEffectiveTimeDilation(), 1.0f);
					TestEqual(TEXT("Impact does not dilate the client world"), Client->GetWorldSettings()->GetEffectiveTimeDilation(), 1.0f);
					return true;
				}
			}
		}
		else if (FPlatformTime::Seconds() >= Deadline)
		{
			AddError(TEXT("The listen server and owning client did not initialize both players and their ability avatars."));
			return true;
		}
		return false;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

bool FMageImpactPresentationTest::RunTest(const FString& Parameters)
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

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([
		this, Deadline = FPlatformTime::Seconds() + 30.0, Started = 0.0, BaselineFOV = 0.0f,
		BaselineRotation = FRotator::ZeroRotator, bSawPoseHold = false, bSawParticleHold = false,
		bSawShake = false, bSawZoom = false, bSawFrame = false, bSawProfile = false, bSawSharpFrame = false]() mutable
	{
		if (FPlatformTime::Seconds() >= Deadline) { AddError(TEXT("Impact presentation timed out.")); return true; }
		UWorld* World = FindPIEWorld(NM_Standalone);
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		AMageCharacter* Pawn = Controller ? Controller->GetPawn<AMageCharacter>() : nullptr;
		if (!HasInitializedAvatar(Pawn) || !Controller->PlayerCameraManager) { return false; }
		const UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>();
		USkeletalMeshComponent* Mesh = Pawn->GetMesh();
		if (!Camera || !Mesh || !Mesh->GetSkeletalMeshAsset()) { return false; }
		const UMageSpellVfx* Clash = LoadObject<UMageSpellVfx>(nullptr, TEXT("/Game/VFX/AnimeInk/Action/Interactions/ProjectileClash/DA_ProjectileClashVfx.DA_ProjectileClashVfx"));
		const UMageImpactPresentationSubsystem* Impact = World->GetSubsystem<UMageImpactPresentationSubsystem>();
		const UMageImpactProfile* Profile = Clash && Impact && Impact->GetLibrary()
			? Impact->GetLibrary()->Find(Clash->Impact.System) : nullptr;
		if (!Profile) { AddError(TEXT("Projectile clash must have an editable impact profile.")); return true; }
		APlayerCameraManager* Manager = Controller->PlayerCameraManager;
		if (Started == 0.0)
		{
			BaselineFOV = Camera->FieldOfView;
			BaselineRotation = Controller->GetControlRotation();
			Started = World->GetTimeSeconds();
			MageVfx::SpawnBurst(*World, Clash->Impact, Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 220.0 + FVector(0, 0, 50), FRotator::ZeroRotator);
			return false;
		}
		const UMageImpactCameraModifier* Modifier = Cast<UMageImpactCameraModifier>(Manager->FindCameraModifierByClass(UMageImpactCameraModifier::StaticClass()));
		bSawProfile |= Modifier && Modifier->GetActiveProfile() == Profile;
		bSawPoseHold |= Mesh->bPauseAnims != 0;
		for (TObjectIterator<UNiagaraComponent> Effect; Effect; ++Effect)
		{
			if (Effect->GetWorld() == World && Effect->GetAsset() == Clash->Impact.System && Effect->IsPaused())
			{
				bSawParticleHold = true;
				break;
			}
		}
		bSawZoom |= Manager->GetFOVAngle() < BaselineFOV - 0.25f;
		bSawShake |= !Manager->GetCameraRotation().Equals(Camera->GetComponentRotation(), 0.05f);
		const TArray<FPostProcessSettings>* Blends = nullptr;
		const TArray<float>* Weights = nullptr;
		Manager->GetCachedPostProcessBlends(Blends, Weights);
		if (!bSawFrame && Blends)
		{
			for (const FPostProcessSettings& Blend : *Blends)
			{
				bSawSharpFrame |= Blend.bOverride_MotionBlurAmount && FMath::IsNearlyZero(Blend.MotionBlurAmount);
				for (const FWeightedBlendable& Element : Blend.WeightedBlendables.Array)
				{
					UMaterialInstanceDynamic* Frame = Cast<UMaterialInstanceDynamic>(Element.Object);
					if (Frame && Frame->K2_GetScalarParameterValue(TEXT("FrameStrength")) > 0.1f)
					{
						bSawFrame = true;
						if (FParse::Param(FCommandLine::Get(), TEXT("MageCombatImpactPreview")))
						{
							FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
								FPaths::ProjectSavedDir() / TEXT("CombatImpact_ProjectileClash.png")), false, false);
						}
					}
				}
			}
		}
		if (World->GetTimeSeconds() - Started < 0.95) { return false; }
		TestTrue(TEXT("An impact activates the matching profile"), bSawProfile);
		TestTrue(TEXT("Hit stop briefly holds the character animation"), bSawPoseHold);
		TestTrue(TEXT("Hit stop briefly holds the impact particles"), bSawParticleHold);
		TestTrue(TEXT("Camera shake changes the final rendered rotation"), bSawShake);
		TestTrue(TEXT("Camera zoom changes the final rendered FOV"), bSawZoom);
		TestTrue(TEXT("The impact frame reaches the camera post-process blend"), bSawFrame);
		TestTrue(TEXT("The impact camera suppresses motion blur for a sharp silhouette"), bSawSharpFrame);
		TestFalse(TEXT("Character pose resumes after hit stop"), Mesh->bPauseAnims != 0);
		TestTrue(TEXT("Camera FOV returns to its original value"), FMath::IsNearlyEqual(Manager->GetFOVAngle(), BaselineFOV, 0.1f));
		TestTrue(TEXT("Camera motion leaves control rotation intact"), Controller->GetControlRotation().Equals(BaselineRotation, 0.01f));
		TestEqual(TEXT("World time dilation remains normal"), World->GetWorldSettings()->GetEffectiveTimeDilation(), 1.0f);
		TestEqual(TEXT("Character time dilation remains normal"), Pawn->CustomTimeDilation, 1.0f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

bool FMageSandboxCombatTest::RunTest(const FString& Parameters)
{
	if (GEditor->PlayWorld) { AddError(TEXT("Stop PIE first.")); return false; }
	auto* Settings = DuplicateObject(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
	Settings->SetPlayNetMode(PIE_Standalone);
	Settings->SetPlayNumberOfClients(1);
	Settings->SetRunUnderOneProcess(true);
	FRequestPlaySessionParams Request;
	Request.EditorPlaySettings = Settings;
	Request.GlobalMapOverride = TEXT("/Game/Tests/L_MageSandbox");
	Request.bAllowOnlineSubsystem = false;
	GEditor->RequestPlaySession(Request);

	enum class EStep { Spawn, Draw, Confirm, Cast, Hit, Dodge, Recover, Reset, Redraw, Interrupt };
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Step = EStep::Spawn,
		Deadline = FPlatformTime::Seconds() + 30., Key = FKey(), Health = 0.f, Mana = 0.f]() mutable
	{
		using P = EWeavePhase;
		auto* World = FindPIEWorld(NM_Standalone);
		auto* PC = World ? World->GetFirstPlayerController() : nullptr;
		auto* Pawn = PC ? PC->GetPawn<AMageCharacter>() : nullptr;
		auto* W = Pawn ? Pawn->Weaving.Get() : nullptr;
		if (FPlatformTime::Seconds() >= Deadline)
		{
			AddError(FString::Printf(TEXT("Sandbox step %d timed out, phase %d"), int(Step), W ? int(W->Phase) : -1));
			return true;
		}
		if (!W || !HasInitializedAvatar(Pawn) || World->GetTimeSeconds() < 1.f) { return false; }
		auto Input = [PC](FKey K, EInputEvent Event)
		{
			PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), K, Event, FPlatformTime::Cycles64()));
		};
		if (Key.IsValid()) { Input(Key, IE_Released); Key = FKey(); }
		auto Press = [&](FKey K) { Key = K; Input(K, IE_Pressed); };
		if (Step == EStep::Spawn)
		{
			Press(W->Rules.PracticeBotKey);
			Step = EStep::Draw;
			return false;
		}
		auto* Enemy = W->Other();
		if (!Enemy || !Enemy->ASC()) { return false; }
		Enemy->Bot = false;
		const auto& Bolt = W->Def(ETechnique::ArcBolt);
		switch (Step)
		{
		case EStep::Draw:
			if (W->Phase != P::Neutral || Enemy->Phase != P::Neutral) { return false; }
			Health = Enemy->Health();
			Mana = W->Mana();
			TestTrue(TEXT("Practice lock"), W->Locked);
			W->BeginInk(W->Ink.Serial + 1);
			W->FinishInk(W->Ink.Serial, Inscription::Example(Bolt.Schools, 0, Bolt.Finish));
			Step = EStep::Confirm;
			break;
		case EStep::Confirm:
			if (!W->CanFire()) { return false; }
			TestTrue(TEXT("Arc Bolt ready"), W->Current == ETechnique::ArcBolt);
			TestEqual(TEXT("Free preparation"), W->Mana(), Mana);
			Press(W->Rules.ConfirmKey);
			Step = EStep::Cast;
			break;
		case EStep::Cast:
			if (W->Phase != P::Casting) { return false; }
			TestEqual(TEXT("No cost before release"), W->Mana(), Mana);
			Step = EStep::Hit;
			break;
		case EStep::Hit:
			if (Enemy->Health() >= Health || W->Phase != P::Neutral) { return false; }
			TestEqual(TEXT("One bolt hit"), Health - Enemy->Health(), Bolt.Damage);
			TestTrue(TEXT("Arc Bolt on cooldown"), W->Ends[int(Bolt.Id)] > W->Now());
			Press(W->Rules.DodgeKey);
			Step = EStep::Dodge;
			break;
		case EStep::Dodge:
			if (W->Phase != P::Dodging) { return false; }
			TestTrue(TEXT("Invulnerable during evade"), W->ASC()->HasMatchingGameplayTag(MageTags::DodgeInvulnerable));
			Step = EStep::Recover;
			break;
		case EStep::Recover:
			if (W->Phase != P::Neutral) { return false; }
			TestFalse(TEXT("Invulnerability expired"), W->ASC()->HasMatchingGameplayTag(MageTags::DodgeInvulnerable));
			TestTrue(TEXT("Dodge cooldown survives recovery"), W->DodgeEnd > W->Now());
			Press(W->Rules.ResetKey);
			Step = EStep::Reset;
			break;
		case EStep::Reset:
			if (W->Phase != P::Countdown) { return false; }
			TestEqual(TEXT("Rival health restored"), Enemy->Health(), Health);
			TestEqual(TEXT("Mana restored"), W->Mana(), Mana);
			TestTrue(TEXT("Cooldowns reset"), W->DodgeEnd == 0 && W->Ends[int(Bolt.Id)] == 0);
			Step = EStep::Redraw;
			break;
		case EStep::Redraw:
			if (W->Phase != P::Neutral) { return false; }
			W->BeginInk(W->Ink.Serial + 1);
			W->FinishInk(W->Ink.Serial, Inscription::Example(Bolt.Schools, 0, Bolt.Finish));
			Step = EStep::Interrupt;
			break;
		case EStep::Interrupt:
			if (!W->CanFire()) { return false; }
			W->Command(EWeaveCommand::Confirm);
			TestTrue(TEXT("Second cast started"), W->Phase == P::Casting);
			W->ASC()->SetNumericAttributeBase(UMageCombatAttributes::GetHealthAttribute(), W->Health() - 1.f);
			TestTrue(TEXT("Damage interrupts startup"), W->Phase == P::Stagger);
			TestEqual(TEXT("Interrupted cast is free"), W->Mana(), Mana);
			TestEqual(TEXT("No cooldown on interruption"), W->Ends[int(Bolt.Id)], 0.f);
			return true;
		default: break;
		}
		return false;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

bool FMageMannyAnimationTest::RunTest(const FString& Parameters)
{
	const FString SandboxPath = TEXT("/Game/Tests/L_MageSandbox");
	if (GEditor->PlayWorld || !FPackageName::DoesPackageExist(SandboxPath))
	{
		AddError(TEXT("The saved sandbox and an idle editor are required."));
		return false;
	}
	ULevelEditorPlaySettings* Settings = DuplicateObject(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
	Settings->SetPlayNetMode(PIE_Standalone);
	Settings->SetRunUnderOneProcess(true);
	Settings->SetPlayNumberOfClients(1);
	FRequestPlaySessionParams Request;
	Request.EditorPlaySettings = Settings;
	Request.GlobalMapOverride = SandboxPath;
	Request.bAllowOnlineSubsystem = false;
	GEditor->RequestPlaySession(Request);

	enum class EPhase : uint8 { Warmup, MeasureFeet, MeasureArc, MeasureSeed, MeasureDodge };
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([
		this, Deadline = FPlatformTime::Seconds() + 12.0, WarmupTime = 0.0, TestTime = 0.0,
		Baseline = FVector2D::ZeroVector, Phase = EPhase::Warmup]() mutable
	{
		const double Now = FPlatformTime::Seconds();
		UWorld* World = FindPIEWorld(NM_Standalone);
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		AMageMannyCharacter* Pawn = Controller ? Controller->GetPawn<AMageMannyCharacter>() : nullptr;
		if (Now >= Deadline)
		{
			AddError(FString::Printf(TEXT("Manny did not initialize a grounded animation pose. Possessed pawn: %s. Phase: %d."),
				*GetNameSafe(Controller ? Controller->GetPawn() : nullptr), static_cast<int32>(Phase)));
			return true;
		}
		if (!Pawn || !Pawn->GetCharacterMovement()->IsMovingOnGround())
		{
			return false;
		}
		USkeletalMeshComponent* Mesh = Pawn->GetMesh();
		if (WarmupTime == 0.0)
		{
			if (!TestTrue(TEXT("Sandbox possesses the placed Manny actor"), Pawn->IsNetStartupActor())
				|| !TestEqual(TEXT("Player uses Manny"), GetNameSafe(Mesh->GetSkeletalMeshAsset()), FString(TEXT("SKM_Manny_Simple")))
				|| !TestEqual(TEXT("Manny uses the casting locomotion graph"), GetNameSafe(Mesh->GetAnimClass()), FString(TEXT("ABP_MageManny_C"))))
			{
				return true;
			}
			Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			TestEqual(TEXT("Manny has the ivory cel material"), GetNameSafe(Mesh->GetMaterial(0)), FString(TEXT("MI_Manny_CelIvory")));
			TestEqual(TEXT("Manny has the cobalt cel material"), GetNameSafe(Mesh->GetMaterial(1)), FString(TEXT("MI_Manny_CelCobalt")));
			TestEqual(TEXT("Manny has the selectable ink outline"), GetNameSafe(Mesh->GetOverlayMaterial()), FString(TEXT("MI_Outline_Character")));
			const UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>();
			if (TestNotNull(TEXT("Character has a presentation camera"), Camera))
			{
				const TArray<FWeightedBlendable>& Effects = Camera->PostProcessSettings.WeightedBlendables.Array;
				TestFalse(TEXT("No continuous stylization post-process is active"), Effects.ContainsByPredicate([](const FWeightedBlendable& Effect)
				{
					return Effect.Weight > 0.0f && (GetNameSafe(Effect.Object) == TEXT("MI_MangaInk") || GetNameSafe(Effect.Object) == TEXT("MI_WatercolorWash"));
				}));
			}
			WarmupTime = Now + 0.35;
			return false;
		}
		if (Now < WarmupTime)
		{
			return false;
		}
		if (World->GetTimeSeconds() < TestTime)
		{
			return false;
		}
		const FVector Forward = Pawn->GetActorForwardVector();
		const FVector Aim = (Forward + FVector(0.0, 0.0, 0.30)).GetSafeNormal();
		if (Phase == EPhase::Warmup)
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("MageAnimePreview")))
			{
				FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("AnimeInkPreview.png")), false, false);
			}
			const FVector LeftFoot = Mesh->GetSocketLocation(TEXT("foot_l"));
			const FVector RightFoot = Mesh->GetSocketLocation(TEXT("foot_r"));
			Baseline = FVector2D(LeftFoot.Z, RightFoot.Z);
			FActorSpawnParameters Spawn;
			Spawn.ObjectFlags |= RF_Transient;
			AActor* TraceSurface = World->SpawnActor<AActor>(Spawn);
			UBoxComponent* Probe = NewObject<UBoxComponent>(TraceSurface);
			TraceSurface->SetRootComponent(Probe);
			Probe->InitBoxExtent(FVector(13.0, 13.0, 8.0));
			Probe->SetCollisionObjectType(ECC_WorldStatic);
			Probe->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Probe->SetCollisionResponseToAllChannels(ECR_Block);
			Probe->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			Probe->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			Probe->SetWorldLocation(FVector(LeftFoot.X, LeftFoot.Y, LeftFoot.Z + 4.0));
			Probe->RegisterComponent();
			Phase = EPhase::MeasureFeet;
			TestTime = World->GetTimeSeconds() + 0.45;
			return false;
		}
		if (Phase == EPhase::MeasureFeet)
		{
			const double LeftLift = Mesh->GetSocketLocation(TEXT("foot_l")).Z - Baseline.X;
			const double RightLift = Mesh->GetSocketLocation(TEXT("foot_r")).Z - Baseline.Y;
			TestTrue(FString::Printf(TEXT("Foot IK lifts the left foot (left %.1f cm, right %.1f cm)"), LeftLift, RightLift),
				LeftLift > 5.0 && LeftLift - RightLift > 4.0);
			Pawn->PlaySpellPresentation(MageTags::ArcBolt, Aim);
			Phase = EPhase::MeasureArc;
			TestTime = World->GetTimeSeconds() + 0.095;
			return false;
		}
		const FVector RightPalmPosition = Mesh->GetSocketLocation(TEXT("hand_r"));
		const FVector LeftPalmPosition = Mesh->GetSocketLocation(TEXT("hand_l"));
		const FVector RightShoulder = Mesh->GetSocketLocation(TEXT("upperarm_r"));
		const FVector LeftShoulder = Mesh->GetSocketLocation(TEXT("upperarm_l"));
		if (Phase == EPhase::MeasureArc)
		{
			const double RightReach = FVector::DotProduct(RightPalmPosition - RightShoulder, Aim);
			TestTrue(FString::Printf(TEXT("Arc Bolt extends the right hand along aim (%.1f cm)"), RightReach), RightReach > 48.0);
			Pawn->PlaySpellPresentation(MageTags::SingularitySeed, Aim);
			Phase = EPhase::MeasureSeed;
			TestTime = World->GetTimeSeconds() + 0.14;
			return false;
		}
		if (Phase == EPhase::MeasureSeed)
		{
			const double Separation = FVector::Distance(RightPalmPosition, LeftPalmPosition);
			TestTrue(FString::Printf(TEXT("Singularity Seed brings both hands forward around the aim (%.1f cm apart)"), Separation),
				Separation < 34.0 && FVector::DotProduct(RightPalmPosition - RightShoulder, Aim) > 22.0
				&& FVector::DotProduct(LeftPalmPosition - LeftShoulder, Aim) > 22.0);
			Pawn->PlayDodgePresentation();
			Phase = EPhase::MeasureDodge;
			TestTime = World->GetTimeSeconds() + 0.08;
			return false;
		}
		TestTrue(TEXT("Dodge plays the dash montage"), Mesh->GetAnimInstance()->Montage_IsPlaying(nullptr));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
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

	bool HasActiveVfx(const UWorld& World, const UNiagaraSystem* System)
	{
		if (!System)
		{
			return false;
		}
		for (TObjectIterator<UNiagaraComponent> Effect; Effect; ++Effect)
		{
			if (Effect->GetWorld() == &World && Effect->GetAsset() == System && Effect->IsActive())
			{
				return true;
			}
		}
		return false;
	}

	bool HasHandLaunch(const UWorld& World, const UNiagaraSystem* System)
	{
		for (TActorIterator<AMageSpellProjectile> Projectile(&World); Projectile; ++Projectile)
		{
			const UNiagaraComponent* Effect = Projectile->FindComponentByClass<UNiagaraComponent>();
			if (Effect && Effect->IsActive() && Effect->GetAsset() == System && !Effect->GetRelativeLocation().IsNearlyZero())
			{
				return true;
			}
		}
		return false;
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
		this, Deadline = FPlatformTime::Seconds() + 45.0, StartedInput = false,
		StartPosition = FVector::ZeroVector, StartYaw = 0.0, bSentImpact = false, ImpactDeadline = 0.0]() mutable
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
			if ((Moved && Looked && Replicated) || FPlatformTime::Seconds() >= Deadline)
			{
				Input->StopContinuousInputInjectionForAction(MoveAction);
				Input->StopContinuousInputInjectionForAction(LookAction);
				if (!bSentImpact)
				{
					TestTrue(TEXT("Enhanced Input moved the owning pawn"), Moved);
					TestTrue(TEXT("Enhanced Input rotated the owning camera"), Looked);
					TestTrue(TEXT("Authoritative health and mana reached the owning client"), Replicated);
					const UMageSpellVfx* Clash = LoadObject<UMageSpellVfx>(nullptr, TEXT("/Game/VFX/AnimeInk/Action/Interactions/ProjectileClash/DA_ProjectileClashVfx.DA_ProjectileClashVfx"));
					if (!TestNotNull(TEXT("Network clash cue"), Clash)) { return true; }
					ServerPawn->PlayVisualBurst(Clash->Impact, ServerPawn->GetActorLocation(), FVector::UpVector, 1.0f);
					bSentImpact = true;
					ImpactDeadline = FPlatformTime::Seconds() + 2.0;
					return false;
				}
				const UMageImpactCameraModifier* Modifier = Controller->PlayerCameraManager
					? Cast<UMageImpactCameraModifier>(Controller->PlayerCameraManager->FindCameraModifierByClass(UMageImpactCameraModifier::StaticClass())) : nullptr;
				if ((Modifier && Modifier->GetActiveProfile()) || FPlatformTime::Seconds() >= ImpactDeadline)
				{
					TestTrue(TEXT("Replicated clash reaches the owning client's camera presentation"), Modifier && Modifier->GetActiveProfile());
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
	const FString SandboxPath = TEXT("/Game/Tests/L_MageSandbox");
	if (GEditor->PlayWorld || !FPackageName::DoesPackageExist(SandboxPath))
	{
		AddError(TEXT("Open the project with the sandbox asset installed and stop any active PIE session."));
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

	enum class EStep : uint8 { AimBolt, CastBolt, BoltHit, CastSeed, SeedField, CastCollapse, Collapse, Dodge, Switched, Reset };
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([
		this, Step = EStep::AimBolt, Deadline = FPlatformTime::Seconds() + 30.0, Field = TWeakObjectPtr<AMageGravityField>(),
		bArcReleased = false, bSeedReleased = false, bCollapseBurst = false, DodgeStart = FVector::ZeroVector, bDodgeObserved = false]() mutable
	{
		UWorld* World = FindPIEWorld(NM_Standalone);
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		AMageCharacter* Pawn = Controller ? Controller->GetPawn<AMageCharacter>() : nullptr;
		UEnhancedInputLocalPlayerSubsystem* Input = Controller
			? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer()) : nullptr;
		if (FPlatformTime::Seconds() >= Deadline)
		{
			AddError(FString::Printf(TEXT("Sandbox combat timed out at step %d."), static_cast<int32>(Step)));
			return true;
		}
		const AMageSandboxGameMode* Mode = World ? World->GetAuthGameMode<AMageSandboxGameMode>() : nullptr;
		if (!HasInitializedAvatar(Pawn) || !Input || !Mode)
		{
			return false;
		}
		TActorIterator<AMagePracticeTarget> Target(World);
		if (!Target)
		{
			return false;
		}
		const UInputMappingContext* Mapping = FindObjectFast<UInputMappingContext>(Pawn, TEXT("MoveLookMapping"));
		if (!Mapping || !Input->HasMappingContext(Mapping))
		{
			return false;
		}
		const UMageSpellData* Arc = Mode->GetPrimarySpell();
		const UMageSpellData* Seed = Mode->GetSecondarySpell(MageTags::Gravity);
		const UMageSpellVfx* ArcLook = Arc ? MageVfx::Resolve(*Pawn, *Arc) : nullptr;
		const UMageSpellVfx* SeedLook = Seed ? MageVfx::Resolve(*Pawn, *Seed) : nullptr;
		if (!ArcLook || !SeedLook)
		{
			AddError(TEXT("Both sandbox spells must reference their editable VFX look assets."));
			return true;
		}
		const UMageSpellVfx& ArcVfx = *ArcLook;
		const UMageSpellVfx& SeedVfx = *SeedLook;
		const auto Press = [this, Pawn, Input](FName Name)
		{
			if (const UInputAction* Action = FindObjectFast<UInputAction>(Pawn, Name))
			{
				Input->InjectInputForAction(Action, FInputActionValue(true), {}, {});
			}
			else
			{
				AddError(FString::Printf(TEXT("Missing sandbox input action %s."), *Name.ToString()));
			}
		};
		const auto AimAt = [Controller, Pawn](const FVector& Location)
		{
			Controller->SetControlRotation((Location - Pawn->GetPawnViewLocation()).Rotation());
		};
		UAbilitySystemComponent* AbilitySystem = Pawn->GetAbilitySystemComponent();
		const UAbilitySystemComponent* TargetSystem = Target->GetAbilitySystemComponent();
		const auto Mana = [AbilitySystem]() { return AbilitySystem->GetNumericAttribute(UMageCombatAttributes::GetManaAttribute()); };
		const auto TargetHealth = [TargetSystem]() { return TargetSystem->GetNumericAttribute(UMageCombatAttributes::GetHealthAttribute()); };
		switch (Step)
		{
		case EStep::AimBolt:
			AimAt(Target->GetActorLocation());
			Step = EStep::CastBolt;
			break;
		case EStep::CastBolt:
			Press(TEXT("CastPrimaryAction"));
			Step = EStep::BoltHit;
			break;
		case EStep::BoltHit:
			bArcReleased |= HasHandLaunch(*World, ArcVfx.Flight.System) && HasActiveVfx(*World, ArcVfx.Cast.System);
			if (TargetHealth() < 100.0f)
			{
				TestTrue(TEXT("Arc Bolt flashes and launches its Niagara trail at the casting hand"), bArcReleased);
				TestTrue(TEXT("Arc Bolt creates impact Niagara when it reaches the target"), HasActiveVfx(*World, ArcVfx.Impact.System));
				TestEqual(TEXT("Arc Bolt charges mana"), Mana(), 88.0f);
				TestEqual(TEXT("Arc Bolt damages the practice target"), TargetHealth(), 78.0f);
				AimAt(FVector(Target->GetActorLocation().X, Target->GetActorLocation().Y - 130.0, 8.0));
				Step = EStep::CastSeed;
			}
			break;
		case EStep::CastSeed:
			if (!AbilitySystem->HasMatchingGameplayTag(MageTags::Casting))
			{
				Press(TEXT("CastSecondaryAction"));
				Step = EStep::SeedField;
			}
			break;
		case EStep::SeedField:
			bSeedReleased |= HasHandLaunch(*World, SeedVfx.Flight.System) && HasActiveVfx(*World, SeedVfx.Cast.System);
			for (TActorIterator<AMageGravityField> Found(World); Found; ++Found)
			{
				TestTrue(TEXT("Singularity Seed flashes and launches its Niagara lens between the hands"), bSeedReleased);
				TestTrue(TEXT("The seed field starts its Niagara layer"), HasActiveVfx(*World, SeedVfx.Field.System));
				TestEqual(TEXT("Singularity Seed charges mana"), Mana(), 66.0f);
				const USphereComponent* Volume = Found->FindComponentByClass<USphereComponent>();
				TestNotNull(TEXT("Gravity field has an interaction volume"), Volume);
				if (Volume)
				{
					TestEqual(TEXT("Gravity arena profile scales the field"), Volume->GetUnscaledSphereRadius(), 468.75f);
				}
				Field = *Found;
				AimAt(Found->GetActorLocation() + FVector(0.0, 0.0, 70.0));
				Step = EStep::CastCollapse;
				break;
			}
			break;
		case EStep::CastCollapse:
			if (!AbilitySystem->HasMatchingGameplayTag(MageTags::Casting) && !AbilitySystem->HasMatchingGameplayTag(MageTags::ArcBoltCooldown))
			{
				Press(TEXT("CastPrimaryAction"));
				Step = EStep::Collapse;
			}
			break;
		case EStep::Collapse:
			if (!bCollapseBurst && HasActiveVfx(*World, SeedVfx.Collapse.System))
			{
				bCollapseBurst = true;
				if (FParse::Param(FCommandLine::Get(), TEXT("MageMangaActionPreview")))
				{
					FTimerHandle PreviewTimer;
					World->GetTimerManager().SetTimer(PreviewTimer, FTimerDelegate::CreateLambda([]
					{
						FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
							FPaths::ProjectSavedDir() / TEXT("MangaAction_ElectromagneticCollapse.png")), false, false);
					}), 0.17f, false);
				}
			}
			if (TargetHealth() == 50.0f && !AbilitySystem->HasMatchingGameplayTag(MageTags::Casting))
			{
				TestTrue(TEXT("Electromagnetic Collapse starts its dedicated Niagara burst"), bCollapseBurst);
				TestEqual(TEXT("Collapse uses one Arc Bolt cast"), Mana(), 54.0f);
				DodgeStart = Pawn->GetActorLocation();
				Press(TEXT("DodgeAction"));
				Step = EStep::Dodge;
			}
			break;
		case EStep::Dodge:
			if (AbilitySystem->HasMatchingGameplayTag(MageTags::DodgeRecovery) && !bDodgeObserved)
			{
				bDodgeObserved = true;
				TestTrue(TEXT("Dodge starts without launching Manny into falling"), Pawn->GetCharacterMovement()->IsMovingOnGround());
			}
			if (AbilitySystem->HasMatchingGameplayTag(MageTags::DodgeCooldown) && !AbilitySystem->HasMatchingGameplayTag(MageTags::DodgeRecovery))
			{
				TestTrue(TEXT("Grounded dodge travels across the arena"), FVector::Dist2D(DodgeStart, Pawn->GetActorLocation()) > 75.0);
				TestTrue(TEXT("Dodge stays grounded"), Pawn->GetCharacterMovement()->IsMovingOnGround());
				Press(TEXT("SwitchSecondaryAction"));
				Step = EStep::Switched;
			}
			break;
		case EStep::Switched:
			if (Pawn->GetPlayerState<AMagePlayerState>()->GetSecondaryDiscipline() == MageTags::Prism
				&& AbilitySystem->HasMatchingGameplayTag(MageTags::SwitchCooldown))
			{
				Press(TEXT("ResetPracticeAction"));
				Step = EStep::Reset;
			}
			break;
		case EStep::Reset:
			return TargetHealth() == 100.0f && Mana() == 100.0f && !Field.IsValid()
				&& Pawn->GetPlayerState<AMagePlayerState>()->GetSecondaryDiscipline() == MageTags::Gravity;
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

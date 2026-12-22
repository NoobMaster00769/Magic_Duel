#include "MageCharacter.h"
#include "ArcaneWeaving.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/RootMotionSource.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MagePlayerState.h"
#include "MageAnimationData.h"
#include "MageSandbox.h"
#include "MageSpellData.h"
#include "MageSpellVfx.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

AMageCharacter::AMageCharacter()
{
	Weaving=CreateDefaultSubobject<UArcaneWeaving>(TEXT("ArcaneWeaving"));
 bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	GetCharacterMovement()->MaxWalkSpeed = 480.0f;
	GetCharacterMovement()->MaxAcceleration = 1750.0f;
	GetCharacterMovement()->BrakingDecelerationWalking = 1800.0f;
	GetCharacterMovement()->GroundFriction = 6.5f;
	GetCharacterMovement()->BrakingFrictionFactor = 1.0f;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);


	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 380.0f;
	// Keep the opponent and the hand-to-target line clear of Manny during lock-on.
	CameraBoom->SocketOffset = FVector(0.0, 98.0, 23.0);
	CameraBoom->TargetOffset = FVector(0.0f, 0.0f, 65.0f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 20.0f;
	CameraBoom->CameraLagMaxDistance = 24.0f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> MangaImpact(
		TEXT("/Game/VFX/AnimeInk/Action/PostProcess/MI_MangaActionFrame.MI_MangaActionFrame"));
	ImpactFrameMaterial = MangaImpact.Get();

	PlaceholderMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderMesh"));
	PlaceholderMesh->SetupAttachment(RootComponent);
	PlaceholderMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderMesh->SetRelativeScale3D(FVector(0.55f, 0.55f, 1.45f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (PlaceholderAsset.Succeeded())
	{
		PlaceholderMesh->SetStaticMesh(PlaceholderAsset.Object);
	}
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> TargetMaterial(
		TEXT("/Game/Art/AnimeInk/Environment/MI_Arena_IndigoStone.MI_Arena_IndigoStone"));
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> TargetOutline(
		TEXT("/Game/Art/AnimeInk/Outlines/MI_Outline_Interactable.MI_Outline_Interactable"));
	if (TargetMaterial.Get()) { PlaceholderMesh->SetMaterial(0, TargetMaterial.Get()); }
	if (TargetOutline.Get()) { PlaceholderMesh->SetOverlayMaterial(TargetOutline.Get()); }

	MoveAction = CreateDefaultSubobject<UInputAction>(TEXT("MoveAction"));
	MoveAction->ValueType = EInputActionValueType::Axis2D;
	MouseLookAction = CreateDefaultSubobject<UInputAction>(TEXT("MouseLookAction"));
	MouseLookAction->ValueType = EInputActionValueType::Axis2D;
	StickLookAction = CreateDefaultSubobject<UInputAction>(TEXT("StickLookAction"));
	StickLookAction->ValueType = EInputActionValueType::Axis2D;
	MoveLookMapping = CreateDefaultSubobject<UInputMappingContext>(TEXT("MoveLookMapping"));

	ToYAxis = CreateDefaultSubobject<UInputModifierSwizzleAxis>(TEXT("ToYAxis"));
	ToYAxis->Order = EInputAxisSwizzle::YXZ;
	NegateAxis = CreateDefaultSubobject<UInputModifierNegate>(TEXT("NegateAxis"));
	InvertMouseY = CreateDefaultSubobject<UInputModifierNegate>(TEXT("InvertMouseY"));
	InvertMouseY->bX = false;
	InvertMouseY->bZ = false;
	StickDeadZone = CreateDefaultSubobject<UInputModifierDeadZone>(TEXT("StickDeadZone"));
	ForwardKey = EKeys::W;
	BackwardKey = EKeys::S;
	LeftKey = EKeys::A;
	RightKey = EKeys::D;
	GamepadMoveKey = EKeys::Gamepad_Left2D;
	MouseLookKey = EKeys::Mouse2D;
	GamepadLookKey = EKeys::Gamepad_Right2D;
	ConfigureMovementMappings();

	CastPrimaryAction = CreateDefaultSubobject<UInputAction>(TEXT("CastPrimaryAction"));
	CastSecondaryAction = CreateDefaultSubobject<UInputAction>(TEXT("CastSecondaryAction"));
	SwitchSecondaryAction = CreateDefaultSubobject<UInputAction>(TEXT("SwitchSecondaryAction"));
	DodgeAction = CreateDefaultSubobject<UInputAction>(TEXT("DodgeAction"));
	ResetPracticeAction = CreateDefaultSubobject<UInputAction>(TEXT("ResetPracticeAction"));
	KeyboardCombatKeys.Primary = EKeys::LeftMouseButton;
	KeyboardCombatKeys.Secondary = EKeys::RightMouseButton;
	KeyboardCombatKeys.Attune = EKeys::Q;
	KeyboardCombatKeys.Dodge = EKeys::SpaceBar;
	KeyboardCombatKeys.Reset = EKeys::R;
	KeyboardCombatKeys.Slots = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four};
	GamepadCombatKeys.Primary = EKeys::Gamepad_RightTrigger;
	GamepadCombatKeys.Secondary = EKeys::Gamepad_LeftTrigger;
	GamepadCombatKeys.Attune = EKeys::Gamepad_RightShoulder;
	GamepadCombatKeys.Dodge = EKeys::Gamepad_FaceButton_Bottom;
	GamepadCombatKeys.Reset = EKeys::Gamepad_Special_Left;
	GamepadCombatKeys.Slots = {EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left};
	MoveLookMapping->MapKey(CastPrimaryAction, KeyboardCombatKeys.Primary);
	MoveLookMapping->MapKey(CastPrimaryAction, GamepadCombatKeys.Primary);
	MoveLookMapping->MapKey(CastSecondaryAction, KeyboardCombatKeys.Secondary);
	MoveLookMapping->MapKey(CastSecondaryAction, GamepadCombatKeys.Secondary);
	MoveLookMapping->MapKey(SwitchSecondaryAction, KeyboardCombatKeys.Attune);
	MoveLookMapping->MapKey(SwitchSecondaryAction, GamepadCombatKeys.Attune);
	MoveLookMapping->MapKey(DodgeAction, KeyboardCombatKeys.Dodge);
	MoveLookMapping->MapKey(DodgeAction, GamepadCombatKeys.Dodge);
	MoveLookMapping->MapKey(ResetPracticeAction, KeyboardCombatKeys.Reset);
	MoveLookMapping->MapKey(ResetPracticeAction, GamepadCombatKeys.Reset);
	PracticeDisciplineKeys = {EKeys::Z, EKeys::X, EKeys::C, EKeys::V};
	const FName SlotNames[] = {TEXT("SpellSlot1"), TEXT("SpellSlot2"), TEXT("SpellSlot3"), TEXT("SpellSlot4")};
	const FName PrimaryNames[] = {TEXT("PracticePrimary1"), TEXT("PracticePrimary2"), TEXT("PracticePrimary3"), TEXT("PracticePrimary4")};
	for (int32 Index = 0; Index < 4; ++Index)
	{
		UInputAction* Slot = CreateDefaultSubobject<UInputAction>(SlotNames[Index]);
		UInputAction* Primary = CreateDefaultSubobject<UInputAction>(PrimaryNames[Index]);
		SlotActions.Add(Slot);
		PrimaryActions.Add(Primary);
		MoveLookMapping->MapKey(Slot, KeyboardCombatKeys.Slots[Index]);
		MoveLookMapping->MapKey(Slot, GamepadCombatKeys.Slots[Index]);
		MoveLookMapping->MapKey(Primary, PracticeDisciplineKeys[Index]);
	}
}

void AMageCharacter::ConfigureMovementMappings()
{
	MoveLookMapping->UnmapAllKeysFromAction(MoveAction);
	MoveLookMapping->UnmapAllKeysFromAction(MouseLookAction);
	MoveLookMapping->UnmapAllKeysFromAction(StickLookAction);
	if (ForwardKey.IsValid()) { MoveLookMapping->MapKey(MoveAction, ForwardKey).Modifiers.Add(ToYAxis); }
	if (BackwardKey.IsValid()) { MoveLookMapping->MapKey(MoveAction, BackwardKey).Modifiers.Append({NegateAxis.Get(), ToYAxis.Get()}); }
	if (LeftKey.IsValid()) { MoveLookMapping->MapKey(MoveAction, LeftKey).Modifiers.Add(NegateAxis); }
	if (RightKey.IsValid()) { MoveLookMapping->MapKey(MoveAction, RightKey); }
	if (GamepadMoveKey.IsValid()) { MoveLookMapping->MapKey(MoveAction, GamepadMoveKey).Modifiers.Add(StickDeadZone); }
	if (MouseLookKey.IsValid()) { MoveLookMapping->MapKey(MouseLookAction, MouseLookKey).Modifiers.Add(InvertMouseY); }
	if (GamepadLookKey.IsValid()) { MoveLookMapping->MapKey(StickLookAction, GamepadLookKey).Modifiers.Add(StickDeadZone); }
}

UAbilitySystemComponent* AMageCharacter::GetAbilitySystemComponent() const
{
	const AMagePlayerState* MagePlayerState = GetPlayerState<AMagePlayerState>();
	return MagePlayerState ? MagePlayerState->GetAbilitySystemComponent() : nullptr;
}

void AMageCharacter::OnPlayerStateChanged(APlayerState* NewPlayerState, APlayerState* OldPlayerState)
{
	Super::OnPlayerStateChanged(NewPlayerState, OldPlayerState);
	UpdateAbilityAvatar();
}

void AMageCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	if (!IsLocallyControlled())
	{
		RemoveInputMapping();
	}
	if (AvatarAbilitySystem.IsValid() && AvatarAbilitySystem->GetAvatarActor() == this)
	{
		AvatarAbilitySystem->RefreshAbilityActorInfo();
	}
}

void AMageCharacter::UpdateAbilityAvatar()
{
	UAbilitySystemComponent* NewAbilitySystem = GetAbilitySystemComponent();
	if (AvatarAbilitySystem.Get() != NewAbilitySystem)
	{
		ClearAbilityAvatar();
		AvatarAbilitySystem = NewAbilitySystem;
	}
	if (NewAbilitySystem && NewAbilitySystem->GetAvatarActor() != this)
	{
		NewAbilitySystem->InitAbilityActorInfo(GetPlayerState(), this);
	}
}

void AMageCharacter::ClearAbilityAvatar()
{
	if (AvatarAbilitySystem.IsValid() && AvatarAbilitySystem->GetAvatarActor() == this)
	{
		AvatarAbilitySystem->SetAvatarActor(nullptr);
	}
	AvatarAbilitySystem.Reset();
}

void AMageCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	UEnhancedInputLocalPlayerSubsystem* LocalSubsystem = PlayerController
		? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer())
		: nullptr;
	if (InputSubsystem.Get() != LocalSubsystem)
	{
		RemoveInputMapping();
		InputSubsystem = LocalSubsystem;
	}
	if (LocalSubsystem && !LocalSubsystem->HasMappingContext(MoveLookMapping))
	{
		const AMageSandboxGameMode* SandboxMode = GetWorld()->GetAuthGameMode<AMageSandboxGameMode>();
		if (!SandboxMode)
		{
			if (const AGameStateBase* State = GetWorld()->GetGameState())
			{
				SandboxMode = State->GetDefaultGameMode<AMageSandboxGameMode>();
			}
		}
		if (SandboxMode) { SandboxMode->ApplyEnvironmentPreview(*GetWorld()); }
		ConfigureMovementMappings();
		const auto Remap = [this](UInputAction* Action, const FKey& Keyboard, const FKey& Gamepad)
		{
			MoveLookMapping->UnmapAllKeysFromAction(Action);
			if (Keyboard.IsValid()) { MoveLookMapping->MapKey(Action, Keyboard); }
			if (Gamepad.IsValid()) { MoveLookMapping->MapKey(Action, Gamepad); }
		};
		Remap(CastPrimaryAction, KeyboardCombatKeys.Primary, GamepadCombatKeys.Primary);
		Remap(CastSecondaryAction, KeyboardCombatKeys.Secondary, GamepadCombatKeys.Secondary);
		Remap(SwitchSecondaryAction, KeyboardCombatKeys.Attune, GamepadCombatKeys.Attune);
		Remap(DodgeAction, KeyboardCombatKeys.Dodge, GamepadCombatKeys.Dodge);
		Remap(ResetPracticeAction, KeyboardCombatKeys.Reset, GamepadCombatKeys.Reset);
		for (int32 Index = 0; Index < SlotActions.Num(); ++Index)
		{
			const FKey Keyboard = KeyboardCombatKeys.Slots.IsValidIndex(Index) ? KeyboardCombatKeys.Slots[Index] : FKey();
			const FKey Gamepad = GamepadCombatKeys.Slots.IsValidIndex(Index) ? GamepadCombatKeys.Slots[Index] : FKey();
			Remap(SlotActions[Index], Keyboard, Gamepad);
		}
		for (int32 Index = 0; Index < PrimaryActions.Num(); ++Index)
		{
			MoveLookMapping->UnmapAllKeysFromAction(PrimaryActions[Index]);
			if (PracticeDisciplineKeys.IsValidIndex(Index) && PracticeDisciplineKeys[Index].IsValid()) { MoveLookMapping->MapKey(PrimaryActions[Index], PracticeDisciplineKeys[Index]); }
		}
		LocalSubsystem->AddMappingContext(MoveLookMapping, 0);
	}
}

void AMageCharacter::RemoveInputMapping()
{
	if (InputSubsystem.IsValid())
	{
		InputSubsystem->RemoveMappingContext(MoveLookMapping);
		InputSubsystem.Reset();
	}
}

FString AMageCharacter::GetKeyboardControlsLabel() const
{
	TArray<FString> Slots;
	TArray<FString> Disciplines;
	for (const FKey& Key : KeyboardCombatKeys.Slots) { Slots.Add(Key.GetDisplayName(false).ToString()); }
	for (const FKey& Key : PracticeDisciplineKeys) { Disciplines.Add(Key.GetDisplayName(false).ToString()); }
	return FString::Printf(TEXT("%s Primary  %s Secondary  %s Slots  %s Attune  %s Practice primary  %s Dodge  %s Reset"),
		*KeyboardCombatKeys.Primary.GetDisplayName(false).ToString(), *KeyboardCombatKeys.Secondary.GetDisplayName(false).ToString(),
		*FString::Join(Slots, TEXT("/")), *KeyboardCombatKeys.Attune.GetDisplayName(false).ToString(),
		*FString::Join(Disciplines, TEXT("/")), *KeyboardCombatKeys.Dodge.GetDisplayName(false).ToString(),
		*KeyboardCombatKeys.Reset.GetDisplayName(false).ToString());
}

void AMageCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ImpactFrameTimer);
	ClearMangaImpact();
	RemoveInputMapping();
	ClearAbilityAvatar();
	Super::EndPlay(EndPlayReason);
}

void AMageCharacter::PlayMangaImpact(float Strength, float Seconds)
{
	if (!IsLocallyControlled() || !ImpactFrameMaterial || ImpactFrameScale <= 0.0f
		|| GetWorld()->GetTimeSeconds() - LastImpactFrame < ImpactFrameCooldown) { return; }
	LastImpactFrame = GetWorld()->GetTimeSeconds();
	if (!ImpactFrameInstance)
	{
		ImpactFrameInstance = UMaterialInstanceDynamic::Create(ImpactFrameMaterial, this);
	}
	if (!ImpactFrameInstance) { return; }
	ClearMangaImpact();
	ImpactFrameInstance->SetScalarParameterValue(TEXT("FrameStrength"), FMath::Clamp(Strength * ImpactFrameScale, 0.0f, 1.0f));
	Camera->PostProcessSettings.WeightedBlendables.Array.Emplace(1.0f, ImpactFrameInstance);
	GetWorldTimerManager().SetTimer(ImpactFrameTimer, this, &AMageCharacter::ClearMangaImpact, FMath::Clamp(Seconds, 0.03f, 0.2f), false);
}

void AMageCharacter::ClearMangaImpact()
{
	if (Camera && ImpactFrameInstance)
	{
		Camera->PostProcessSettings.WeightedBlendables.Array.RemoveAll([this](const FWeightedBlendable& Element)
		{
			return Element.Object == ImpactFrameInstance;
		});
	}
}

void AMageCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AMageCharacter::Move);
		EnhancedInput->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AMageCharacter::Look);
		EnhancedInput->BindAction(StickLookAction, ETriggerEvent::Triggered, this, &AMageCharacter::LookWithStick);
	}
}

void AMageCharacter::SelectSpellSlot(int32 Slot) { ServerSelectSpellSlot(Slot); }
void AMageCharacter::SelectPracticePrimary(int32 DisciplineIndex) { ServerSelectPracticePrimary(DisciplineIndex); }

void AMageCharacter::ServerSelectSpellSlot_Implementation(int32 Slot)
{
	if (AMagePlayerState* State = GetPlayerState<AMagePlayerState>())
	{
		State->SelectSlot(Slot);
	}
}

void AMageCharacter::ServerSelectPracticePrimary_Implementation(int32 DisciplineIndex)
{
	const FGameplayTag Order[] = {MageTags::Storm, MageTags::Gravity, MageTags::Prism, MageTags::Echo};
	AMageSandboxGameMode* Mode = GetWorld()->GetAuthGameMode<AMageSandboxGameMode>();
	AMagePlayerState* State = GetPlayerState<AMagePlayerState>();
	UAbilitySystemComponent* System = GetAbilitySystemComponent();
	if (Mode && State && System && DisciplineIndex >= 0 && DisciplineIndex < 4
		&& !System->HasMatchingGameplayTag(MageTags::Casting) && !System->HasMatchingGameplayTag(MageTags::Channeling)
		&& Mode->GetSpell(Order[DisciplineIndex], 0))
	{
		State->InitializeSecondaryDiscipline(Order[DisciplineIndex]);
	}
}

void AMageCharacter::Move(const FInputActionValue& Value)
{
	if(Weaving->Phase==EWeavePhase::Countdown || Weaving->Phase==EWeavePhase::Finished)return;
 float Scale = 1.0f;
	if (const UAbilitySystemComponent* System = GetAbilitySystemComponent())
	{
		if (System->HasMatchingGameplayTag(MageTags::HitStun) || System->HasMatchingGameplayTag(MageTags::DodgeRecovery)) { return; }
		if (System->HasMatchingGameplayTag(MageTags::Channeling)) { Scale = ChannelMoveScale; }
		else if (System->HasMatchingGameplayTag(MageTags::Casting)) { Scale = RecoveryMoveScale; }
	}
	const FVector2D Direction = Value.Get<FVector2D>().GetClampedToMaxSize(1.0f) * Scale;
	const FRotator CameraYaw(0.0f, GetControlRotation().Yaw, 0.0f);
	AddMovementInput(CameraYaw.RotateVector(FVector::ForwardVector), Direction.Y);
	AddMovementInput(CameraYaw.RotateVector(FVector::RightVector), Direction.X);
}

void AMageCharacter::Look(const FInputActionValue& Value)
{
	if(Weaving->IsDrawing())return;
	const FVector2D Delta = Value.Get<FVector2D>() * MouseLookSensitivity;
	AddControllerYawInput(Delta.X);
	AddControllerPitchInput(Delta.Y);
}

void AMageCharacter::LookWithStick(const FInputActionValue& Value)
{
	if(Weaving->IsDrawing())return;
	const FVector2D Delta = Value.Get<FVector2D>() * StickLookDegreesPerSecond * GetWorld()->GetDeltaSeconds();
	AddControllerYawInput(Delta.X);
	AddControllerPitchInput(Delta.Y);
}

void AMageCharacter::CastPrimary()
{
	SendCastInput(EMageDuelInput::Primary);
}

void AMageCharacter::CastSecondary()
{
	SendCastInput(EMageDuelInput::Secondary);
}

void AMageCharacter::SwitchSecondary()
{
	ServerDuelInput(EMageDuelInput::Switch, FVector::ZeroVector);
}

void AMageCharacter::Dodge()
{
	ServerDuelInput(EMageDuelInput::Dodge, FVector::ZeroVector);
}

void AMageCharacter::ResetPractice()
{
	ServerDuelInput(EMageDuelInput::ResetPractice, FVector::ZeroVector);
}

void AMageCharacter::SendCastInput(EMageDuelInput Input)
{
	const FVector CameraStart = Camera->GetComponentLocation();
	const FVector CameraEnd = CameraStart + Camera->GetForwardVector() * 10000.0;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(MageAim), false, this);
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, CameraStart, CameraEnd, ECC_Visibility, Query);
	const FVector Aim = (bHit ? Hit.ImpactPoint : CameraEnd) - GetPawnViewLocation();
	ServerDuelInput(Input, Aim.GetSafeNormal());
}

void AMageCharacter::PlaySpellPreparation(FGameplayTag SpellId, const FVector& AimDirection, float Duration)
{
	ShowSpellPreparation(SpellId, AimDirection, Duration);
}

void AMageCharacter::ShowSpellPreparation_Implementation(FGameplayTag SpellId, FVector_NetQuantizeNormal Direction, float Duration)
{
	BeginCastFacing(Duration + 0.10f);
	ApplyCastPreparation(SpellId, Direction, Duration);
}

void AMageCharacter::PlaySpellPresentation(FGameplayTag SpellId, const FVector& AimDirection, const UMageSpellVfx* Style, UAnimSequenceBase* Animation, float Recovery)
{
	ShowSpellCast(SpellId, AimDirection, Style, Animation, Recovery);
}

void AMageCharacter::CancelSpellPresentation(FGameplayTag SpellId)
{
	ShowSpellCancellation(SpellId);
}

void AMageCharacter::ShowSpellCancellation_Implementation(FGameplayTag SpellId)
{
	GetWorldTimerManager().ClearTimer(CastFacingTimer);
	FinishCastFacing();
	ApplyCastCancellation(SpellId);
}

void AMageCharacter::BeginCastFacing(float Seconds)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!bCastFacingLocked)
	{
		bBeforeCastOrient = Move->bOrientRotationToMovement;
		bBeforeCastDesiredRotation = Move->bUseControllerDesiredRotation;
		BeforeCastRotationRate = Move->RotationRate;
		bCastFacingLocked = true;
	}
	Move->bOrientRotationToMovement = false;
	Move->bUseControllerDesiredRotation = true;
	Move->RotationRate.Yaw = CastTurnRate;
	GetWorldTimerManager().SetTimer(CastFacingTimer, this, &AMageCharacter::FinishCastFacing, FMath::Max(0.05f, Seconds), false);
}

void AMageCharacter::FinishCastFacing()
{
	if (!bCastFacingLocked) { return; }
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = bBeforeCastOrient;
	Move->bUseControllerDesiredRotation = bBeforeCastDesiredRotation;
	Move->RotationRate = BeforeCastRotationRate;
	bCastFacingLocked = false;
}

void AMageCharacter::StartDodgeMotion(const FVector& Direction, const UMageAnimationLibrary& Library)
{
	if (!HasAuthority()) { return; }
	UCharacterMovementComponent* Move = GetCharacterMovement();
	TSharedPtr<FRootMotionSource_ConstantForce> Source = MakeShared<FRootMotionSource_ConstantForce>();
	Source->InstanceName = TEXT("MageGroundedDodge");
	Source->Priority = 100;
	Source->AccumulateMode = ERootMotionAccumulateMode::Override;
	Source->Force = Direction.GetSafeNormal2D() * FMath::Clamp(Library.DodgeSpeed, 100.0f, 2000.0f);
	Source->Duration = FMath::Clamp(Library.DodgeTravelTime, 0.1f, FMath::Max(0.1f, Library.DodgeRecovery));
	Source->StrengthOverTime = Library.DodgeSpeedCurve;
	Source->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
	Source->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Source->FinishVelocityParams.ClampVelocity = 140.0f;
	Move->RemoveRootMotionSource(TEXT("MageGroundedDodge"));
	Move->ApplyRootMotionSource(Source);
	ShowDodgeMotion(Direction, Library.DodgeRecovery);
}

void AMageCharacter::ShowDodgeMotion_Implementation(FVector_NetQuantizeNormal Direction, float Duration)
{
	GetWorldTimerManager().ClearTimer(CastFacingTimer);
	FinishCastFacing();
	if (!bDodgeFacingLocked)
	{
		bPreviousOrientToMovement = GetCharacterMovement()->bOrientRotationToMovement;
		bDodgeFacingLocked = true;
	}
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetWorldTimerManager().SetTimer(DodgeFacingTimer, this, &AMageCharacter::FinishDodgeFacing, FMath::Max(0.1f, Duration), false);
	PlayDodgePresentation(Direction, Duration);
}

void AMageCharacter::FinishDodgeFacing()
{
	if (bDodgeFacingLocked)
	{
		GetCharacterMovement()->bOrientRotationToMovement = bPreviousOrientToMovement;
		bDodgeFacingLocked = false;
	}
}

void AMageCharacter::PlaySpellImpact(const UMageSpellVfx& Style, const FVector& Point, const FVector& Normal)
{
	ShowSpellImpact(&Style, Point, Normal);
}

bool AMageCharacter::GetCastingHandOrigin(const UMageSpellVfx& Style, const FVector& AimDirection, FVector& OutPosition) const
{
	const USkeletalMeshComponent* Body = GetMesh();
	if (!Body->GetSkeletalMeshAsset() || !Body->DoesSocketExist(Style.CastingHand))
	{
		return false;
	}
	OutPosition = Body->GetSocketLocation(Style.CastingHand);
	if (!Style.SupportingHand.IsNone() && Body->DoesSocketExist(Style.SupportingHand))
	{
		OutPosition = (OutPosition + Body->GetSocketLocation(Style.SupportingHand)) * 0.5;
	}
	OutPosition += AimDirection * Style.PalmForwardOffset;
	return true;
}

void AMageCharacter::ShowSpellCast_Implementation(FGameplayTag SpellId, FVector_NetQuantizeNormal Direction, const UMageSpellVfx* Style, UAnimSequenceBase* Animation, float Recovery)
{
	if (Recovery > 0.0f) { BeginCastFacing(Recovery); }
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (Animation && AnimInstance)
	{
		ApplyCastCancellation(SpellId);
		if (UAnimMontage* Montage = Cast<UAnimMontage>(Animation))
		{
			AnimInstance->Montage_Play(Montage);
		}
		else
		{
			AnimInstance->PlaySlotAnimationAsDynamicMontage(Animation, TEXT("DefaultSlot"), 0.06f, 0.10f);
		}
	}
	else if (Recovery <= 0.0f || !ApplyCastRelease(SpellId, Direction, Recovery))
	{
		ApplyCastPose(SpellId, Direction);
	}
	if (Style && Style->Cast.System)
	{
		// Wide gestures need a flash at each palm. Projectile aim and world cues stay unchanged.
		if (SplitCastDistance > 0 && !Style->SupportingHand.IsNone() &&
			GetMesh()->DoesSocketExist(Style->CastingHand) && GetMesh()->DoesSocketExist(Style->SupportingHand))
		{
			const FVector First = GetMesh()->GetSocketLocation(Style->CastingHand);
			const FVector Second = GetMesh()->GetSocketLocation(Style->SupportingHand);
			if (FVector::DistSquared(First, Second) > FMath::Square(SplitCastDistance))
			{
				const FVector Offset = Direction * Style->PalmForwardOffset;
				MageVfx::SpawnBurst(*GetWorld(), Style->Cast, First + Offset, Direction.Rotation(), SplitCastScale);
				MageVfx::SpawnBurst(*GetWorld(), Style->Cast, Second + Offset, Direction.Rotation(), SplitCastScale);
				return;
			}
		}
		FVector Origin = GetPawnViewLocation();
		GetCastingHandOrigin(*Style, Direction, Origin);
		MageVfx::SpawnBurst(*GetWorld(), Style->Cast, Origin, Direction.Rotation());
	}
}

void AMageCharacter::ShowSpellImpact_Implementation(const UMageSpellVfx* Style, FVector_NetQuantize Point, FVector_NetQuantizeNormal Normal)
{
	if (Style)
	{
		MageVfx::SpawnBurst(*GetWorld(), Style->Impact, Point, Normal.Rotation());
	}
}

void AMageCharacter::PlayVisualBurst(const FMageNiagaraLook& Look, const FVector& Origin, const FVector& Direction, float Scale)
{
	if (HasAuthority() && Look.System) { ShowVisualBurst(Look, Origin, Direction.GetSafeNormal(), Scale); }
}

void AMageCharacter::ShowVisualBurst_Implementation(FMageNiagaraLook Look, FVector_NetQuantize Origin, FVector_NetQuantizeNormal Direction, float Scale)
{
	MageVfx::SpawnBurst(*GetWorld(), Look, Origin, Direction.Rotation(), Scale);
}

void AMageCharacter::PlayVisualLine(const UMageSpellVfx& Style, const FVector& Start, const FVector& End)
{
	if (HasAuthority() && Style.Release.System) { ShowVisualLine(&Style, Start, End); }
}

void AMageCharacter::ShowVisualLine_Implementation(const UMageSpellVfx* Style, FVector_NetQuantize Start, FVector_NetQuantize End)
{
	if (!Style) { return; }
	const FVector Direction = (End - Start).GetSafeNormal();
	FVector Palm = Start;
	GetCastingHandOrigin(*Style, Direction, Palm);
	const int32 Count = FMath::Clamp(FMath::CeilToInt(FVector::Distance(Palm, End) / FMath::Max(60.0f, Style->LineSpacing)), 1, 12);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Point = FMath::Lerp(Palm, FVector(End), (Index + 0.5f) / Count);
		MageVfx::SpawnBurst(*GetWorld(), Style->Release, Point, Direction.Rotation());
	}
}

void AMageCharacter::ServerDuelInput_Implementation(EMageDuelInput Input, FVector_NetQuantizeNormal AimDirection)
{
 if(Weaving) return;
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	if (!Controller || !AbilitySystem || AbilitySystem->GetAvatarActor() != this)
	{
		return;
	}
	if (Input == EMageDuelInput::ResetPractice)
	{
		if (AMageSandboxGameMode* Sandbox = GetWorld()->GetAuthGameMode<AMageSandboxGameMode>(); Sandbox && IsLocallyControlled())
		{
			Sandbox->ResetPractice();
		}
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastServerDuelInput < 0.035)
	{
		return;
	}
	LastServerDuelInput = Now;

	FGameplayEventData Event;
	switch (Input)
	{
	case EMageDuelInput::Primary: Event.EventTag = MageTags::CastPrimary; break;
	case EMageDuelInput::Secondary: Event.EventTag = MageTags::CastSecondary; break;
	case EMageDuelInput::Switch: Event.EventTag = MageTags::SwitchSecondary; break;
	case EMageDuelInput::Dodge: Event.EventTag = MageTags::Dodge; break;
	default: return;
	}
	if (Input == EMageDuelInput::Primary || Input == EMageDuelInput::Secondary)
	{
		const FVector Direction = AimDirection.GetSafeNormal();
		if (Direction.ContainsNaN() || FVector::DotProduct(Direction, GetControlRotation().Vector()) < 0.5)
		{
			return;
		}
		FHitResult Aim;
		Aim.TraceStart = GetPawnViewLocation();
		Aim.TraceEnd = Aim.TraceStart + Direction * 10000.0;
		Event.ContextHandle = AbilitySystem->MakeEffectContext();
		Event.ContextHandle.AddHitResult(Aim);
	}
	AbilitySystem->HandleGameplayEvent(Event.EventTag, &Event);
}

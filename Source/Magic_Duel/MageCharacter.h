#pragma once

#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"
#include "InputCoreTypes.h"
#include "MageSpellVfx.h"
#include "MageCharacter.generated.h"

class UCameraComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;
class UInputMappingContext;
class UInputModifierSwizzleAxis;
class UInputModifierNegate;
class UInputModifierDeadZone;
class USpringArmComponent;
class UStaticMeshComponent;
class UMageSpellVfx;
class UAnimSequenceBase;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UMageAnimationLibrary;
struct FInputActionValue;

USTRUCT(BlueprintType)
struct FMageCombatKeys
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Combat") FKey Primary;
	UPROPERTY(EditAnywhere, Category="Combat") FKey Secondary;
	UPROPERTY(EditAnywhere, Category="Combat") FKey Attune;
	UPROPERTY(EditAnywhere, Category="Combat") FKey Dodge;
	UPROPERTY(EditAnywhere, Category="Combat") FKey Reset;
	UPROPERTY(EditAnywhere, Category="Combat") TArray<FKey> Slots;
};

UENUM()
enum class EMageDuelInput : uint8
{
	Primary,
	Secondary,
	Switch,
	Dodge,
	ResetPractice
};

UCLASS()
class MAGIC_DUEL_API AMageCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AMageCharacter();
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Combat") TObjectPtr<class UArcaneWeaving> Weaving;
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void PawnClientRestart() override;
	void PlaySpellPreparation(FGameplayTag SpellId, const FVector& AimDirection, float Duration);
	void PlaySpellPresentation(FGameplayTag SpellId, const FVector& AimDirection, const UMageSpellVfx* Style = nullptr, UAnimSequenceBase* Animation = nullptr, float Recovery = 0.0f);
	void CancelSpellPresentation(FGameplayTag SpellId);
	void StartDodgeMotion(const FVector& Direction, const UMageAnimationLibrary& Library);
	void PlaySpellImpact(const UMageSpellVfx& Style, const FVector& Point, const FVector& Normal);
	void PlayVisualBurst(const FMageNiagaraLook& Look, const FVector& Origin, const FVector& Direction, float Scale);
	void PlayVisualLine(const UMageSpellVfx& Style, const FVector& Start, const FVector& End);
	void PlayMangaImpact(float Strength, float Seconds);
	FString GetKeyboardControlsLabel() const;
	bool GetCastingHandOrigin(const UMageSpellVfx& Style, const FVector& AimDirection, FVector& OutPosition) const;
	virtual void PlayDodgePresentation(FVector Direction = FVector::ForwardVector, float Duration = 0.38f) {}

protected:
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void OnPlayerStateChanged(APlayerState* NewPlayerState, APlayerState* OldPlayerState) override;
	virtual void NotifyControllerChanged() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void ApplyCastPose(FGameplayTag SpellId, const FVector& AimDirection) {}
	virtual void ApplyCastPreparation(FGameplayTag SpellId, const FVector& AimDirection, float Duration) {}
	virtual bool ApplyCastRelease(FGameplayTag SpellId, const FVector& AimDirection, float Recovery) { return false; }
	virtual void ApplyCastCancellation(FGameplayTag SpellId) {}

	UPROPERTY(VisibleAnywhere, Category = "Presentation")
	TObjectPtr<UStaticMeshComponent> PlaceholderMesh;

private:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void LookWithStick(const FInputActionValue& Value);
	void UpdateAbilityAvatar();
	void ClearAbilityAvatar();
	void RemoveInputMapping();
	void ConfigureMovementMappings();
	void CastPrimary();
	void CastSecondary();
	void SwitchSecondary();
	void Dodge();
	void ResetPractice();
	void SendCastInput(EMageDuelInput Input);
	void SelectSpellSlot(int32 Slot);
	void SelectPracticePrimary(int32 DisciplineIndex);
	UFUNCTION(Server, Reliable) void ServerSelectSpellSlot(int32 Slot);
	UFUNCTION(Server, Reliable) void ServerSelectPracticePrimary(int32 DisciplineIndex);
	UFUNCTION(Server, Reliable) void ServerDuelInput(EMageDuelInput Input, FVector_NetQuantizeNormal AimDirection);
	UFUNCTION(NetMulticast, Reliable) void ShowSpellPreparation(FGameplayTag SpellId, FVector_NetQuantizeNormal Direction, float Duration);
	UFUNCTION(NetMulticast, Reliable) void ShowSpellCast(FGameplayTag SpellId, FVector_NetQuantizeNormal Direction, const UMageSpellVfx* Style, UAnimSequenceBase* Animation, float Recovery);
	UFUNCTION(NetMulticast, Reliable) void ShowSpellCancellation(FGameplayTag SpellId);
	UFUNCTION(NetMulticast, Reliable) void ShowDodgeMotion(FVector_NetQuantizeNormal Direction, float Duration);
	void FinishDodgeFacing();
	void BeginCastFacing(float Seconds);
	void FinishCastFacing();
	void ClearMangaImpact();
	UFUNCTION(NetMulticast, Unreliable) void ShowSpellImpact(const UMageSpellVfx* Style, FVector_NetQuantize Point, FVector_NetQuantizeNormal Normal);
	UFUNCTION(NetMulticast, Unreliable) void ShowVisualBurst(FMageNiagaraLook Look, FVector_NetQuantize Origin, FVector_NetQuantizeNormal Direction, float Scale);
	UFUNCTION(NetMulticast, Unreliable) void ShowVisualLine(const UMageSpellVfx* Style, FVector_NetQuantize Start, FVector_NetQuantize End);

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;
	// Set to zero to always emit one combined flash between the hands.
	UPROPERTY(EditAnywhere, Category="Animation|Casting", meta=(ClampMin="0", ClampMax="180", Units="cm"))
	float SplitCastDistance = 55.0f;
	UPROPERTY(EditAnywhere, Category="Animation|Casting", meta=(ClampMin="0.1", ClampMax="1"))
	float SplitCastScale = 0.72f;
	UPROPERTY(EditAnywhere, Category="Presentation|Manga Impact") TObjectPtr<UMaterialInterface> ImpactFrameMaterial;
	UPROPERTY(EditAnywhere, Category="Presentation|Manga Impact", meta=(ClampMin="0.0", ClampMax="1.0")) float ImpactFrameScale = 1.0f;
	UPROPERTY(EditAnywhere, Category="Presentation|Manga Impact", meta=(ClampMin="0.1", ClampMax="1.0")) float ImpactFrameCooldown = 0.24f;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ImpactFrameInstance;
	FTimerHandle ImpactFrameTimer;
	double LastImpactFrame = -10.0;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (ClampMin = "0.0"))
	float MouseLookSensitivity = 1.0f;
	UPROPERTY(EditAnywhere, Category = "Input", meta = (ClampMin = "0.0"))
	float StickLookDegreesPerSecond = 120.0f;

	UPROPERTY(EditAnywhere, Category="Movement|Combat", meta=(ClampMin="0.0", ClampMax="1.0")) float ChannelMoveScale = 0.65f;
	UPROPERTY(EditAnywhere, Category="Movement|Combat", meta=(ClampMin="0.0", ClampMax="1.0")) float RecoveryMoveScale = 0.85f;
	UPROPERTY(EditAnywhere, Category="Movement|Combat", meta=(ClampMin="90", ClampMax="1440")) float CastTurnRate = 820.0f;

	UPROPERTY(EditAnywhere, Category="Input|Movement") FKey ForwardKey;
	UPROPERTY(EditAnywhere, Category="Input|Movement") FKey BackwardKey;
	UPROPERTY(EditAnywhere, Category="Input|Movement") FKey LeftKey;
	UPROPERTY(EditAnywhere, Category="Input|Movement") FKey RightKey;
	UPROPERTY(EditAnywhere, Category="Input|Movement") FKey GamepadMoveKey;
	UPROPERTY(EditAnywhere, Category="Input|Movement") FKey MouseLookKey;
	UPROPERTY(EditAnywhere, Category="Input|Movement") FKey GamepadLookKey;
	UPROPERTY() TObjectPtr<UInputModifierSwizzleAxis> ToYAxis;
	UPROPERTY() TObjectPtr<UInputModifierNegate> NegateAxis;
	UPROPERTY() TObjectPtr<UInputModifierNegate> InvertMouseY;
	UPROPERTY() TObjectPtr<UInputModifierDeadZone> StickDeadZone;

	UPROPERTY(VisibleDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> MoveLookMapping;
	UPROPERTY(VisibleDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(VisibleDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MouseLookAction;
	UPROPERTY(VisibleDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> StickLookAction;
	UPROPERTY() TObjectPtr<UInputAction> CastPrimaryAction;
	UPROPERTY() TObjectPtr<UInputAction> CastSecondaryAction;
	UPROPERTY() TObjectPtr<UInputAction> SwitchSecondaryAction;
	UPROPERTY() TObjectPtr<UInputAction> DodgeAction;
	UPROPERTY() TObjectPtr<UInputAction> ResetPracticeAction;
	UPROPERTY() TArray<TObjectPtr<UInputAction>> SlotActions;
	UPROPERTY() TArray<TObjectPtr<UInputAction>> PrimaryActions;
	UPROPERTY(EditAnywhere, Category="Input|Combat") FMageCombatKeys KeyboardCombatKeys;
	UPROPERTY(EditAnywhere, Category="Input|Combat") FMageCombatKeys GamepadCombatKeys;
	UPROPERTY(EditAnywhere, Category="Input|Practice")
	TArray<FKey> PracticeDisciplineKeys;

	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> InputSubsystem;
	TWeakObjectPtr<UAbilitySystemComponent> AvatarAbilitySystem;
	double LastServerDuelInput = -1.0;
	FTimerHandle DodgeFacingTimer;
	bool bDodgeFacingLocked = false;
	bool bPreviousOrientToMovement = true;
	FTimerHandle CastFacingTimer;
	bool bCastFacingLocked = false;
	bool bBeforeCastOrient = true;
	bool bBeforeCastDesiredRotation = false;
	FRotator BeforeCastRotationRate = FRotator::ZeroRotator;
};

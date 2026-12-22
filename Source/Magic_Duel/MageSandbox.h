#pragma once

#include "AbilitySystemInterface.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "MageGameMode.h"
#include "MageSandbox.generated.h"

class UMageCombatAttributes;
class UMaterialInterface;

UCLASS()
class AMagePracticeTarget : public APawn, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AMagePracticeTarget();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UAbilitySystemComponent> AbilitySystem;
	UPROPERTY() TObjectPtr<UMageCombatAttributes> Attributes;
};

UCLASS()
class AMageSandboxHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	TWeakObjectPtr<AMagePracticeTarget> PracticeTarget;
};

UCLASS(Blueprintable)
class AMageSandboxGameMode : public AMageGameMode
{
	GENERATED_BODY()

public:
	AMageSandboxGameMode();
	virtual void RestartPlayer(AController* NewPlayer) override;
	void ResetPractice();
	void ApplyEnvironmentPreview(UWorld& World) const;

private:
	UPROPERTY(EditDefaultsOnly, Category="Presentation|Anime Ink")
	bool bPaintPlaceholderSurfaces = true;

	UPROPERTY(EditDefaultsOnly, Category="Presentation|Anime Ink")
	TObjectPtr<UMaterialInterface> PreviewEnvironmentMaterial;
};

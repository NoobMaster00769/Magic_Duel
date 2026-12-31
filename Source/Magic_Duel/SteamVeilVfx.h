#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SteamVeilVfx.generated.h"

UCLASS(BlueprintType)
class USteamVeilVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Ice")
    TObjectPtr<class UNiagaraSystem> Ice;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0"))
    int32 Clusters = 6;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0"))
    float Spread = .56f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0"))
    float IceScale = .185f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0"))
    float Stagger = .046f;
    UPROPERTY(EditAnywhere, Category="Ignition")
    TObjectPtr<class UNiagaraSystem> Flare;
    UPROPERTY(EditAnywhere, Category="Ignition", meta=(ClampMin="0"))
    float HeatDelay = .41f;
    UPROPERTY(EditAnywhere, Category="Ignition", meta=(ClampMin="0"))
    float FireScale = 1.17f;
    UPROPERTY(EditAnywhere, Category="Ignition", meta=(ClampMin="0"))
    float MeltTime = .34f;
    UPROPERTY(EditAnywhere, Category="Steam")
    TObjectPtr<class UNiagaraSystem> Flash;
    UPROPERTY(EditAnywhere, Category="Steam", meta=(ClampMin="0"))
    float BoilDelay = .164f;
    UPROPERTY(EditAnywhere, Category="Steam", meta=(ClampMin="0"))
    float FlashScale = 1.27f;
    UPROPERTY(EditAnywhere, Category="Steam", meta=(ClampMin="0"))
    float CloudHeight = 81.f;
    UPROPERTY(EditAnywhere, Category="Steam", meta=(ClampMin="0"))
    float CloudScale = 1.09f;
    UPROPERTY(EditAnywhere, Category="Steam", meta=(ClampMin="0"))
    float FadeLead = .52f;
};

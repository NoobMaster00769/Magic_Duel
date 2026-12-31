#pragma once

#include "Engine/DataAsset.h"
#include "PlasmaLanceVfx.generated.h"

class UNiagaraSystem;

UCLASS(BlueprintType)
class UPlasmaLanceVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Charge") TObjectPtr<UNiagaraSystem> Fire;
    UPROPERTY(EditAnywhere, Category="Charge") TObjectPtr<UNiagaraSystem> Electricity;
    UPROPERTY(EditAnywhere, Category="Lance") TObjectPtr<UNiagaraSystem> Channel;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="1"))
    float FireLead = 0.49f;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="1"))
    float LightningLead = 0.26f;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="12"))
    int32 WarmupFrames = 6;
    UPROPERTY(EditAnywhere, Category="Lance", meta=(ClampMin="70", ClampMax="800"))
    float Length = 415.0f;
    UPROPERTY(EditAnywhere, Category="Lance", meta=(ClampMin="0", ClampMax="85"))
    float Spread = 32.0f;
    UPROPERTY(EditAnywhere, Category="Lance", meta=(ClampMin="0.05", ClampMax="0.75"))
    float ArcWidth = 0.22f;
    UPROPERTY(EditAnywhere, Category="Lance", meta=(ClampMin="0", ClampMax="16"))
    float PulseRate = 6.0f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="8"))
    int32 Forks = 5;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="40", ClampMax="320"))
    float Reach = 180.0f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0.05", ClampMax="0.9"))
    float ForkWidth = 0.27f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0.05", ClampMax="0.32"))
    float FlashSeconds = 0.13f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="0.6"))
    float EmberScale = 0.23f;
};

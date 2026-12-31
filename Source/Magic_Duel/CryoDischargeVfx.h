#pragma once

#include "Engine/DataAsset.h"
#include "CryoDischargeVfx.generated.h"

class UNiagaraSystem;

UCLASS(BlueprintType)
class UCryoDischargeVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Ice;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Electricity;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Channel;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="1"))
    float LightningLead = 0.32f;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="12"))
    int32 WarmupFrames = 6;
    UPROPERTY(EditAnywhere, Category="Shot", meta=(ClampMin="0", ClampMax="550"))
    float WakeLength = 196.0f;
    UPROPERTY(EditAnywhere, Category="Shot", meta=(ClampMin="0", ClampMax="1"))
    float WakeWidth = 0.17f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="1", ClampMax="7"))
    int32 Clusters = 5;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0.2", ClampMax="1.25"))
    float Spread = 0.78f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0.01", ClampMax="1"))
    float IceScale = 0.24f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0.04", ClampMax="0.42"))
    float GrowthSeconds = 0.144f;
    UPROPERTY(EditAnywhere, Category="Discharge", meta=(ClampMin="20", ClampMax="320"))
    float TipHeight = 136.0f;
    UPROPERTY(EditAnywhere, Category="Discharge", meta=(ClampMin="0", ClampMax="1"))
    float ArcWidth = 0.25f;
    UPROPERTY(EditAnywhere, Category="Discharge", meta=(ClampMin="0.05", ClampMax="0.4"))
    float PulseDelay = 0.14f;
    UPROPERTY(EditAnywhere, Category="Discharge", meta=(ClampMin="1", ClampMax="4"))
    int32 PulseCount = 3;
    UPROPERTY(EditAnywhere, Category="Discharge", meta=(ClampMin="0.03", ClampMax="0.24"))
    float FlashSeconds = 0.118f;
};

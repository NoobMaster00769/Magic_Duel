#pragma once

#include "Engine/DataAsset.h"
#include "FrozenCircuitVfx.generated.h"

class UNiagaraSystem;

UCLASS(BlueprintType)
class UFrozenCircuitVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Ice;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Channel;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Electricity;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="1"))
    float LightningLead = .55f;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="12"))
    int32 WarmupFrames = 6;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin=".04", ClampMax=".3"))
    float IceScale = .164f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin=".15", ClampMax=".8"))
    float InnerScale = .44f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="5", ClampMax="14"))
    int32 Clusters = 9;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0", ClampMax=".4"))
    float Scatter = .25f;
    UPROPERTY(EditAnywhere, Category="Current", meta=(ClampMin="0", ClampMax="1"))
    float RimWidth = .34f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin=".6", ClampMax="1"))
    float Reach = .88f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="20", ClampMax="240"))
    float TipHeight = 128.f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin=".2", ClampMax="1.5"))
    float HoldAt = .66f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0", ClampMax=".7"))
    float GrowthDelay = .13f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin=".04", ClampMax=".5"))
    float RetreatTime = .2f;
    UPROPERTY(EditAnywhere, Category="Current", meta=(ClampMin="0", ClampMax="1"))
    float PulseWidth = .44f;
    UPROPERTY(EditAnywhere, Category="Current", meta=(ClampMin="0", ClampMax=".5"))
    float IdleWidth = .112f;
    UPROPERTY(EditAnywhere, Category="Current", meta=(ClampMin=".12", ClampMax=".8"))
    float IdlePeriod = .25f;
    UPROPERTY(EditAnywhere, Category="Current", meta=(ClampMin=".04", ClampMax=".24"))
    float FlashSeconds = .152f;
};

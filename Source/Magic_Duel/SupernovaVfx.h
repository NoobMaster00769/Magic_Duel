#pragma once

#include "Engine/DataAsset.h"
#include "SupernovaVfx.generated.h"

class UNiagaraSystem;

UCLASS(BlueprintType)
class USupernovaVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Fire;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Electricity;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Channel;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Sky;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> FireBurst;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="1.5"))
    float FireLead = 0.75f;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="1.5"))
    float LightningLead = 0.47f;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="12"))
    int32 WarmupFrames = 6;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="1"))
    float PullWidth = 0.2f;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0.04", ClampMax="0.3"))
    float PullInterval = 0.082f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0", ClampMax="2"))
    float StrikeWidth = 1.06f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0", ClampMax="300"))
    float Lift = 108.0f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0", ClampMax="10"))
    int32 Branches = 7;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0.1", ClampMax="1.25"))
    float Spread = 0.93f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0", ClampMax="1.5"))
    float ArcWidth = 0.5f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0", ClampMax="550"))
    float Rise = 305.0f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0.05", ClampMax="0.4"))
    float ExpansionTime = 0.16f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0", ClampMax="3"))
    float FireScale = 1.25f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0", ClampMax="4"))
    float ColumnScale = 1.85f;
};

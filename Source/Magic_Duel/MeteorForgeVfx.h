#pragma once

#include "Engine/DataAsset.h"
#include "MeteorForgeVfx.generated.h"

class UNiagaraSystem;

UCLASS(BlueprintType)
class UMeteorForgeVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Fire;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Air;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Burst;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Column;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="1"))
    float FireLead = 0.75f;
    UPROPERTY(EditAnywhere, Category="Charge", meta=(ClampMin="0", ClampMax="1"))
    float AirLead = 0.84f;
    UPROPERTY(EditAnywhere, Category="Rain", meta=(ClampMin="0", ClampMax="7"))
    int32 Fragments = 5;
    UPROPERTY(EditAnywhere, Category="Rain", meta=(ClampMin="1", ClampMax="10"))
    float HeightMultiplier = 3.6f;
    UPROPERTY(EditAnywhere, Category="Rain", meta=(ClampMin="0",ClampMax=".4"))
    float EntrySlope = .105f;
    UPROPERTY(EditAnywhere, Category="Rain", meta=(ClampMin="0.2", ClampMax="0.94"))
    float Spread = 0.79f;
    UPROPERTY(EditAnywhere, Category="Rain", meta=(ClampMin="0.5", ClampMax="2"))
    float MainScale = 1.46f;
    UPROPERTY(EditAnywhere, Category="Rain", meta=(ClampMin="0.2", ClampMax="1"))
    float FragmentScale = 0.66f;
    UPROPERTY(EditAnywhere, Category="Rain", meta=(ClampMin="0", ClampMax="0.35"))
    float Stagger = 0.21f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0", ClampMax="8"))
    int32 Plumes = 6;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0.1", ClampMax="1"))
    float RadiusFraction = 0.72f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="50", ClampMax="600"))
    float ColumnHeight = 392.0f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0.2", ClampMax="4"))
    float ColumnSize = 2.55f;
    UPROPERTY(EditAnywhere, Category="Blast", meta=(ClampMin="0.04", ClampMax="0.5"))
    float Expansion = 0.21f;
};

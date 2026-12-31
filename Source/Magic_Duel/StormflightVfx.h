#pragma once

#include "Engine/DataAsset.h"
#include "StormflightVfx.generated.h"

UCLASS(BlueprintType)
class UStormflightVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Ignition", meta=(ClampMin="0", ClampMax="12"))
    int32 WarmupFrames = 8;
    UPROPERTY(EditAnywhere, Category="Ignition", meta=(ClampMin="0", ClampMax="3"))
    float ColumnWidth = 1.5f;
    UPROPERTY(EditAnywhere, Category="Ignition", meta=(ClampMin="0", ClampMax="2"))
    float LiftArcWidth = 0.47f;
    UPROPERTY(EditAnywhere, Category="Ignition", meta=(ClampMin="0", ClampMax="1"))
    float LiftArcSeconds = 0.43f;
    UPROPERTY(EditAnywhere, Category="Sky", meta=(ClampMin="0", ClampMax="3"))
    float StrikeWidth = 0.85f;
    UPROPERTY(EditAnywhere, Category="Sky", meta=(ClampMin="300", ClampMax="3000"))
    float SkyHeight = 1350.0f;
    UPROPERTY(EditAnywhere, Category="Sky", meta=(ClampMin="90", ClampMax="900"))
    float StrikeDistance = 310.0f;
    UPROPERTY(EditAnywhere, Category="Sky", meta=(ClampMin="0.08", ClampMax="0.5"))
    float DoubleStrikeDelay = 0.15f;
    UPROPERTY(EditAnywhere, Category="Sky", meta=(ClampMin="0.26", ClampMax="3"))
    float StrikeInterval = 0.68f;
    UPROPERTY(EditAnywhere, Category="Sky", meta=(ClampMin="0.07", ClampMax="0.8"))
    float StrikeLife = 0.33f;
    UPROPERTY(EditAnywhere, Category="Wake", meta=(ClampMin="0.055", ClampMax="0.5"))
    float WakeInterval = 0.09f;
    UPROPERTY(EditAnywhere, Category="Wake", meta=(ClampMin="0", ClampMax="1"))
    float WakeWidth = 0.255f;
    UPROPERTY(EditAnywhere, Category="Wake", meta=(ClampMin="0.035", ClampMax="0.2"))
    float WakeLife = 0.106f;
    UPROPERTY(EditAnywhere, Category="Wake", meta=(ClampMin="0.03", ClampMax="0.45"))
    float TrailSeconds = 0.215f;
    UPROPERTY(EditAnywhere, Category="Wake", meta=(ClampMin="0", ClampMax="180"))
    float IdleReach = 70.0f;
};

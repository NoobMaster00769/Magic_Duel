#pragma once

#include "Engine/DataAsset.h"
#include "ThunderDiveVfx.generated.h"

UCLASS(BlueprintType)
class UThunderDiveVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Descent", meta=(ClampMin="0", ClampMax="12"))
    int32 WarmupFrames = 7;
    UPROPERTY(EditAnywhere, Category="Descent", meta=(ClampMin="0", ClampMax="1"))
    float WakeWidth = 0.26f;
    UPROPERTY(EditAnywhere, Category="Descent", meta=(ClampMin="0.05", ClampMax="0.3"))
    float SparkInterval = 0.083f;
    UPROPERTY(EditAnywhere, Category="Descent", meta=(ClampMin="0", ClampMax="420"))
    float WakeLength = 235.0f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="3"))
    float ColumnWidth = 1.66f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="500", ClampMax="3000"))
    float Height = 1410.0f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="14"))
    int32 AdvanceFrames = 7;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0.04", ClampMax="0.7"))
    float ColumnLife = 0.255f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0.06", ClampMax="0.4"))
    float ReturnDelay = 0.142f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="1.5"))
    float ReturnWidth = 0.62f;
    UPROPERTY(EditAnywhere, Category="Ground", meta=(ClampMin="0", ClampMax="10"))
    int32 Branches = 7;
    UPROPERTY(EditAnywhere, Category="Ground", meta=(ClampMin="0.1", ClampMax="1.5"))
    float Reach = 1.0f;
    UPROPERTY(EditAnywhere, Category="Ground", meta=(ClampMin="0.05", ClampMax="1"))
    float ArcWidth = 0.43f;
    UPROPERTY(EditAnywhere, Category="Ground", meta=(ClampMin="0", ClampMax="1"))
    float ForkWidth = 0.53f;
    UPROPERTY(EditAnywhere, Category="Ground", meta=(ClampMin="0.05", ClampMax="0.4"))
    float ArcLife = 0.175f;
    UPROPERTY(EditAnywhere, Category="Ground", meta=(ClampMin="0", ClampMax="280"))
    float KickHeight = 128.0f;
};

#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GlacialPrisonVfx.generated.h"

UCLASS(BlueprintType)
class UGlacialPrisonVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Wall")
    TObjectPtr<class UNiagaraSystem> Ice;
    UPROPERTY(EditAnywhere, Category="Wall", meta=(ClampMin="0"))
    int32 Clusters = 14;
    UPROPERTY(EditAnywhere, Category="Wall", meta=(ClampMin="0"))
    float IceScale = .31f;
    UPROPERTY(EditAnywhere, Category="Wall", meta=(ClampMin="0"))
    float HeightVariance = .33f;
    UPROPERTY(EditAnywhere, Category="Wall", meta=(ClampMin="0"))
    float SpreadTime = .18f;
    UPROPERTY(EditAnywhere, Category="Wall", meta=(ClampMin="0"))
    float HoldAt = .66f;
    UPROPERTY(EditAnywhere, Category="Squall")
    TObjectPtr<class UNiagaraSystem> Snow;
    UPROPERTY(EditAnywhere, Category="Squall")
    TObjectPtr<class UMaterialInterface> Gust;
    UPROPERTY(EditAnywhere, Category="Squall", meta=(ClampMin="0"))
    float WindSpan = 1.54f;
    UPROPERTY(EditAnywhere, Category="Squall", meta=(ClampMin="0"))
    float WindHeight = 422.f;
    UPROPERTY(EditAnywhere, Category="Squall", meta=(ClampMin="0"))
    float FlakeScale = 2.1f;
    UPROPERTY(EditAnywhere, Category="Release")
    TObjectPtr<class UNiagaraSystem> Shatter;
    UPROPERTY(EditAnywhere, Category="Release", meta=(ClampMin="0"))
    int32 Bursts = 6;
    UPROPERTY(EditAnywhere, Category="Release", meta=(ClampMin="0"))
    float BurstScale = 1.36f;
};

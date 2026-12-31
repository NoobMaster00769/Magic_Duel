#pragma once

#include "Engine/DataAsset.h"
#include "OrbitArsenalVfx.generated.h"

class UNiagaraSystem;

UCLASS(BlueprintType)
class UOrbitArsenalVfx : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Wind;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<class UMaterialInterface> Gust;
    UPROPERTY(EditAnywhere, Category="Wind", meta=(ClampMin=".5",ClampMax="2"))
    float GustSpread = 1.27f;
    UPROPERTY(EditAnywhere, Category="Wind", meta=(ClampMin="60",ClampMax="320"))
    float GustHeight = 194;
    UPROPERTY(EditAnywhere, Category="Wind", meta=(ClampMin="-90",ClampMax="120"))
    float GustLift = 32;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Flight;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Fracture;
    UPROPERTY(EditAnywhere, Category="Systems") TObjectPtr<UNiagaraSystem> Pressure;
    UPROPERTY(EditAnywhere, Category="Wind", meta=(ClampMin="0",ClampMax="12"))
    int32 WarmupFrames = 8;
    UPROPERTY(EditAnywhere, Category="Wind", meta=(ClampMin="0.1",ClampMax="3"))
    float WindScale = 1.24f;
    UPROPERTY(EditAnywhere, Category="Orbit", meta=(ClampMin="0",ClampMax="50"))
    float Lift = 24;
    UPROPERTY(EditAnywhere, Category="Orbit", meta=(ClampMin="-60",ClampMax="60"))
    float BankDegrees = 18;
    UPROPERTY(EditAnywhere, Category="Orbit", meta=(ClampMin="0",ClampMax=".3"))
    float EmergeDelay = .064f;
    UPROPERTY(EditAnywhere, Category="Release", meta=(ClampMin="0",ClampMax="3"))
    float FlightScale = 1.17f;
    UPROPERTY(EditAnywhere, Category="Release", meta=(ClampMin="0",ClampMax="2"))
    float LaunchScale = .38f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0",ClampMax="2"))
    float ImpactScale = .79f;
    UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0",ClampMax=".28"))
    float IceScale = .122f;
};

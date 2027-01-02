#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PyreStyles.generated.h"

USTRUCT(BlueprintType)
struct FPyreStyle
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category="Flame")
    TObjectPtr<class UNiagaraSystem> Flame;
    UPROPERTY(EditAnywhere, Category="Flame", meta=(ClampMin="0"))
    float TravelSize = 1;
    UPROPERTY(EditAnywhere, Category="Flame", meta=(ClampMin="0"))
    float ImpactSize = 1;
    UPROPERTY(EditAnywhere, Category="Flame", meta=(ClampMin="0",ClampMax="2"))
    float BurnSeconds = .22f;
    UPROPERTY(EditAnywhere, Category="Flame", meta=(ClampMin="0",ClampMax="12"))
    int32 WarmFrames = 4;
};

UCLASS(BlueprintType)
class UPyreStyles : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Thermal Shock")
    TObjectPtr<class UNiagaraSystem> ShockIce;
    UPROPERTY(EditAnywhere, Category="Thermal Shock")
    TObjectPtr<class UNiagaraSystem> Fracture;
    UPROPERTY(EditAnywhere, Category="Thermal Shock", meta=(ClampMin="0"))
    float CrystalScale = .194f;
    UPROPERTY(EditAnywhere, Category="Thermal Shock", meta=(ClampMin="0",ClampMax="8"))
    int32 Faults = 5;
    UPROPERTY(EditAnywhere, Category="Pyre")
    FPyreStyle Fireball;
    UPROPERTY(EditAnywhere, Category="Pyre")
    FPyreStyle Eruption;
    UPROPERTY(EditAnywhere, Category="Pyre")
    FPyreStyle FlameSurge;
    UPROPERTY(EditAnywhere, Category="Pyre")
    FPyreStyle InfernoField;
    UPROPERTY(EditAnywhere, Category="Pyre")
    FPyreStyle PlasmaLance;
    UPROPERTY(EditAnywhere, Category="Pyre")
    FPyreStyle Supernova;
    UPROPERTY(EditAnywhere, Category="Pyre")
    FPyreStyle MeteorForge;
    UPROPERTY(EditAnywhere, Category="Pyre")
    FPyreStyle CometRush;
    UPROPERTY(EditAnywhere, Category="Pyre")
    FPyreStyle ThermalShock;
    UPROPERTY(EditAnywhere, Category="Pyre")
    FPyreStyle SteamVeil;
};

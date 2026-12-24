#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "MageNiagaraAuthoring.generated.h"

class UNiagaraSystem;
class UMaterialInterface;

// Editor asset authoring utility. The resulting Niagara stacks are ordinary assets.
UCLASS()
class UMageNiagaraAuthoring : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Mage|Editor")
	static UNiagaraSystem* MakeSystem(const FString& PackagePath, const TArray<FString>& Templates,
		const TArray<FString>& Names, const TArray<UMaterialInterface*>& Materials);
	UFUNCTION(BlueprintCallable, Category="Mage|Editor")
	static FString TuneLayer(UNiagaraSystem* System, int32 Index, const TMap<FString, FString>& Values,
		bool bLocalSpace, bool bVelocityAligned);
	UFUNCTION(BlueprintCallable, Category="Mage|Editor")
	static bool CompileSystem(UNiagaraSystem* System);
#if WITH_EDITOR
	UFUNCTION(BlueprintCallable, Category="Mage|Editor")
	static FString PolishTempest(UNiagaraSystem* System, float BodyDensity, float BodyWidth, float Brightness, float BeamWidth);
#endif
};

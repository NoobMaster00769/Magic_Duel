#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "InkRendererTools.generated.h"

class UMaterialInterface;
UCLASS()
class UInkRendererTools : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
  public:
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category="Mage|Editor")
    static bool BindCastingMesh(UNiagaraSystem* System, UMaterialInterface* Face, UMaterialInterface* Halo, FLinearColor Tint);

    UFUNCTION(BlueprintCallable, Category = "Mage|Editor")
    static bool BorrowEmitter(UNiagaraSystem *Target, UNiagaraSystem *Source, FName Layer, FName Alias);

    UFUNCTION(BlueprintCallable, Category = "Mage|Editor")
    static bool BakeInk(class UNiagaraSystem *System);

    // Zero density inventories the existing emitter stack without changes.
    UFUNCTION(BlueprintCallable, Category = "Mage|Editor")
    static TArray<FString> RetuneInk(class UNiagaraSystem *System, float Density, float Lifetime,
                                     const TArray<FString> &Mute, const TArray<FString> &Follow);

    // Empty replacements perform an inventory without changing the asset.
    UFUNCTION(BlueprintCallable, Category = "Mage|Editor")
    static TArray<UMaterialInterface *> InkSlots(class UNiagaraSystem *System,
                                                 const TMap<FString, UMaterialInterface *> &Replacements);
#endif
};

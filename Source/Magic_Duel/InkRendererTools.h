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
    // Empty replacements perform an inventory without changing the asset.
    UFUNCTION(BlueprintCallable, Category = "Mage|Editor")
    static TArray<UMaterialInterface *> InkSlots(class UNiagaraSystem *System,
                                                 const TMap<FString, UMaterialInterface *> &Replacements);
#endif
};

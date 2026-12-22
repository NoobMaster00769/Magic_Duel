#include "InkRendererTools.h"
#if WITH_EDITOR
#include "Materials/MaterialInterface.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraMeshRendererProperties.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraRibbonRendererProperties.h"
#include "NiagaraDecalRendererProperties.h"
#include "Engine/StaticMesh.h"

TArray<UMaterialInterface *> UInkRendererTools::InkSlots(UNiagaraSystem *System,
                                                         const TMap<FString, UMaterialInterface *> &Replacements)
{
    TArray<UMaterialInterface *> Found;
    if (!System)
        return Found;
    const bool Apply = !Replacements.IsEmpty() && System->GetPathName().StartsWith(TEXT("/Game/VFX/Chosen/"));
    auto Visit = [&](UMaterialInterface *M) -> UMaterialInterface * {
        if (!M)
            return nullptr;
        Found.AddUnique(M);
        return Apply ? Replacements.FindRef(M->GetPathName(), M) : M;
    };
    if (Apply)
        System->Modify();
    auto &Params = System->GetExposedParameters();
    for (int Index = 0; Index < Params.GetUObjects().Num(); ++Index)
    {
        if (auto *M = Cast<UMaterialInterface>(Params.GetUObject(Index).Get()))
        {
            auto *New = Visit(M);
            if (Apply)
                Params.SetUObject(New, Index);
        }
    }
    for (const auto &H : System->GetEmitterHandles())
    {
        auto *Data = H.GetEmitterData();
        if (!Data)
            continue;
        for (auto *R : Data->GetRenderers())
        {
            if (!R)
                continue;
            if (Apply)
                R->Modify();
            if (auto *Mesh = Cast<UNiagaraMeshRendererProperties>(R))
            {
                int Count = Mesh->bOverrideMaterials ? Mesh->OverrideMaterials.Num() : 0;
                for (const auto &Entry : Mesh->Meshes)
                    if (Entry.Mesh)
                        Count = FMath::Max(Count, Entry.Mesh->GetStaticMaterials().Num());
                for (int I = 0; I < Count; I++)
                {
                    UMaterialInterface *M = Mesh->bOverrideMaterials && Mesh->OverrideMaterials.IsValidIndex(I)
                                                ? Mesh->OverrideMaterials[I].ExplicitMat.Get()
                                                : nullptr;
                    if (!M)
                        for (const auto &Entry : Mesh->Meshes)
                            if (Entry.Mesh && Entry.Mesh->GetMaterial(I))
                            {
                                M = Entry.Mesh->GetMaterial(I);
                                break;
                            }
                    auto *New = Visit(M);
                    if (Apply && New && New != M)
                    {
                        Mesh->bOverrideMaterials = true;
                        if (Mesh->OverrideMaterials.Num() <= I)
                            Mesh->OverrideMaterials.SetNum(I + 1);
                        Mesh->OverrideMaterials[I].ExplicitMat = New;
                    }
                }
            }
            else if (auto *Prop = FindFProperty<FObjectProperty>(R->GetClass(), TEXT("Material")))
            {
                auto *New = Visit(Cast<UMaterialInterface>(Prop->GetObjectPropertyValue_InContainer(R)));
                if (Apply && New)
                    Prop->SetObjectPropertyValue_InContainer(R, New);
            }
            else
                UE_LOG(LogTemp, Display, TEXT("Ink nonmaterial renderer %s"), *R->GetClass()->GetName());
            if (Apply)
                R->PostEditChange();
        }
    }
    if (Apply)
    {
        System->PostEditChange();
        System->MarkPackageDirty();
    }
    return Found;
}
#endif

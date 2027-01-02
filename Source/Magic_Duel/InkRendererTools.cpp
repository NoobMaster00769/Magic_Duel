#include "InkRendererTools.h"
#if WITH_EDITOR
#include "Materials/MaterialInterface.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraScript.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraMeshRendererProperties.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraRibbonRendererProperties.h"
#include "NiagaraDecalRendererProperties.h"
#include "Engine/StaticMesh.h"

bool UInkRendererTools::BindCastingMesh(UNiagaraSystem* System, UMaterialInterface* Face, UMaterialInterface* Halo, FLinearColor Tint)
{
    if (!System || !Face || !Halo || !System->GetPathName().StartsWith(TEXT("/Game/MyVFX/Magic_Circles/Systems/NS_")))
        return false;
    System->Modify();
    FNiagaraVariable Binding(FNiagaraTypeDefinition::GetUMaterialDef(), TEXT("User.SealFace"));
    auto& Store = System->GetExposedParameters();
    Store.AddParameter(Binding);
    Store.SetUObject(Face, Binding);
    int32 Adapted = 0;
    for (auto& Handle : System->GetEmitterHandles())
    {
        auto* E = Handle.GetEmitterData();
        if (!E)
            continue;
        E->bLocalSpace = true;
        const bool Main = Handle.GetName() == TEXT("Circle");
        for (auto* R : E->GetRenderers())
            if (auto* Mesh = Cast<UNiagaraMeshRendererProperties>(R))
            {
                Mesh->Modify();
                Mesh->bOverrideMaterials = true;
                Mesh->OverrideMaterials.SetNum(1);
                auto& Slot = Mesh->OverrideMaterials[0];
                Slot.ExplicitMat = Main ? Face : Halo;
                if (Main)
                    Slot.UserParamBinding.Parameter = Binding;
                ++Adapted;
            }
        TArray<UNiagaraScript*> Scripts;
        E->GetScripts(Scripts, false, false);
        for (auto* Script : Scripts)
        {
            if (!Script)
                continue;
            auto& Params = Script->RapidIterationParameters;
            TArray<FNiagaraVariable> Vars;
            Params.GetParameters(Vars);
            for (auto& V : Vars)
                if (V.GetType() == FNiagaraTypeDefinition::GetColorDef() &&
                    V.GetName().ToString().EndsWith(TEXT(".MakeVectorFromLinearColorRGB.Color")))
                    Params.SetParameterValue(Tint, V);
        }
    }
    System->PostEditChange();
    return Adapted == 2;
}

TArray<UMaterialInterface *> UInkRendererTools::InkSlots(UNiagaraSystem *System,
                                                         const TMap<FString, UMaterialInterface *> &Replacements)
{
    TArray<UMaterialInterface *> Found;
    if (!System)
        return Found;
    const bool Apply = !Replacements.IsEmpty() &&
        (System->GetPathName().StartsWith(TEXT("/Game/VFX/Chosen/")) ||
         System->GetPathName().StartsWith(TEXT("/Game/MyVFX/Spells/Elemental/")) ||
         System->GetPathName().StartsWith(TEXT("/Game/MyVFX/Flame/Spells/NS_Pyre_")) ||
         System->GetPathName() == TEXT("/Game/MyVFX/Air/NS_AirCharge.NS_AirCharge") ||
         System->GetPathName() == TEXT("/Game/MyVFX/Frost/NS_FrostBody.NS_FrostBody"));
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

bool UInkRendererTools::BorrowEmitter(UNiagaraSystem *Target, UNiagaraSystem *Source, FName Layer, FName Alias)
{
    if (!Source || !Target || Target == Source ||
        (!Target->GetPathName().StartsWith(TEXT("/Game/VFX/Chosen/")) &&
         !Target->GetPathName().StartsWith(TEXT("/Game/MyVFX/Spells/Elemental/"))))
        return false;
    for (const auto &H : Target->GetEmitterHandles())
        if (H.GetName() == Alias)
            return true;
    for (const auto &H : Source->GetEmitterHandles())
    {
        if (H.GetName() != Layer || !H.GetEmitterData())
            continue;
        Target->Modify();
        auto Copy = Target->DuplicateEmitterHandle(H, Alias);
        for (auto &Part : Target->GetEmitterHandles())
            if (Part.GetId() == Copy.GetId())
                Part.SetIsEnabled(true, *Target, false);
        Target->PostEditChange();
        Target->MarkPackageDirty();
        return Copy.GetEmitterData() != nullptr;
    }
    return false;
}

bool UInkRendererTools::BakeInk(UNiagaraSystem *System)
{
    if (!System || !System->GetPathName().StartsWith(TEXT("/Game/VFX/Chosen/")))
        return false;
    System->WaitForCompilationComplete(false, false);
    System->Modify();
    for (auto &H : System->GetEmitterHandles())
    {
        if (!H.GetIsEnabled() && H.GetEmitterData())
        {
            TArray<UNiagaraScript *> Scripts;
            H.GetEmitterData()->GetScripts(Scripts, false, false);
            for (auto *Script : Scripts)
                if (Script)
                    Script->InvalidateCompileResults(TEXT("Discard muted emitter bindings"));
        }
    }
    System->RequestCompile(true);
    System->WaitForCompilationComplete(true, false);
    System->MarkPackageDirty();
    return System->IsValid() && System->IsReadyToRun();
}

TArray<FString> UInkRendererTools::RetuneInk(UNiagaraSystem *System, float Density, float Lifetime,
                                             const TArray<FString> &Mute, const TArray<FString> &Follow)
{
    TArray<FString> Report;
    if (!System || !System->GetPathName().StartsWith(TEXT("/Game/VFX/Chosen/")))
        return Report;
    const bool Apply = Density > 0;
    if (Apply)
        System->Modify();
    for (auto &Handle : System->GetEmitterHandles())
    {
        auto *D = Handle.GetEmitterData();
        if (!D)
            continue;
        const FString Label = Handle.GetName().ToString();
        if (Apply && Mute.Contains(Label))
            Handle.SetIsEnabled(false, *System, false);
        if (Apply && Follow.Contains(Label))
            D->bLocalSpace = true;
        FString Line = Label + (D->bLocalSpace ? TEXT("@") : TEXT(""));
        if (!Handle.GetIsEnabled())
            Line += TEXT("(off)");
        TArray<UNiagaraScript *> Scripts;
        D->GetScripts(Scripts, false, false);
        TSet<UNiagaraScript *> Seen;
        for (auto *Script : Scripts)
        {
            if (!Script || Seen.Contains(Script))
                continue;
            Seen.Add(Script);
            auto &Store = Script->RapidIterationParameters;
            TArray<FNiagaraVariable> Vars;
            Store.GetParameters(Vars);
            for (auto &V : Vars)
            {
                const FString Name = V.GetName().ToString();
                const bool Life = Name.EndsWith(TEXT(".Lifetime"));
                const bool Count = Name.EndsWith(TEXT(".Spawn Count")) || Name.EndsWith(TEXT(".SpawnCount"));
                const bool Rate = Name.EndsWith(TEXT(".Spawn Rate")) || Name.EndsWith(TEXT(".SpawnRate"));
                if (!Life && !Count && !Rate)
                    continue;
                if (V.GetType() == FNiagaraTypeDefinition::GetFloatDef())
                {
                    float Val = Store.GetParameterValue<float>(V);
                    if (Apply && Val > 0 && (Life || Val > 2))
                    {
                        Val *= Life ? Lifetime : Density;
                        Store.SetParameterValue(Val, V);
                    }
                    Line += FString::Printf(TEXT(" %s%.2f"), Life ? TEXT("L") : TEXT("R"), Val);
                }
                else if (Count && V.GetType() == FNiagaraTypeDefinition::GetIntDef())
                {
                    int32 N = Store.GetParameterValue<int32>(V);
                    if (Apply && N > 2)
                    {
                        N = FMath::Max(1, FMath::RoundToInt(N * Density));
                        Store.SetParameterValue(N, V);
                    }
                    Line += FString::Printf(TEXT(" N%d"), N);
                }
            }
        }
        Report.Add(Line);
    }
    if (Apply)
    {
        System->PostEditChange();
        System->MarkPackageDirty();
    }
    return Report;
}
#endif

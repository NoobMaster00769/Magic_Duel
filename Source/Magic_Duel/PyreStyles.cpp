#include "PyreStyles.h"
#include "SteamVeilVfx.h"
#include "ArcaneWeaving.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

void UArcaneWeaving::PyreLayer(ETechnique Spell, FVector Site, USceneComponent* Follow, float Size, float Window)
{
    if (!PyreStyles || GetNetMode()==NM_DedicatedServer)
        return;
    const auto* Entry = Art(Spell);
    if (!Entry || !(Follow ? Entry->ShowTravel : Entry->ShowBurst))
        return;
    const FPyreStyle* Style = nullptr;
    switch (Spell)
    {
    case ETechnique::Fireball: Style = &PyreStyles->Fireball; break;
    case ETechnique::Eruption: Style = &PyreStyles->Eruption; break;
    case ETechnique::FlameSurge: Style = &PyreStyles->FlameSurge; break;
    case ETechnique::InfernoField: Style = &PyreStyles->InfernoField; break;
    case ETechnique::PlasmaLance: Style = &PyreStyles->PlasmaLance; break;
    case ETechnique::Supernova: Style = &PyreStyles->Supernova; break;
    case ETechnique::MeteorForge: Style = &PyreStyles->MeteorForge; break;
    case ETechnique::CometRush: Style = &PyreStyles->CometRush; break;
    case ETechnique::ThermalShock: Style = &PyreStyles->ThermalShock; break;
    case ETechnique::SteamVeil: Style = &PyreStyles->SteamVeil; break;
    default: return;
    }
    // Grow the ice on the field, then vent at those same sites on the replicated hit cue.
    if (Spell == ETechnique::ThermalShock)
    {
        const int32 Count = FMath::Clamp(PyreStyles->Faults,0,8);
        for (int32 i=0; i<Count; ++i)
        {
            const FRotator Facing(0,i*137.51,0);
            const FVector Rift = Facing.Vector()*Def(Spell).Radius*(.18f+.56f*i/Count);
            if (Follow && PyreStyles->ShockIce)
            {
                auto* Ice = NewObject<UNiagaraComponent>(Follow->GetOwner());
                Ice->SetAutoActivate(false);
                Ice->SetupAttachment(Follow);
                Ice->SetAsset(PyreStyles->ShockIce);
                Ice->SetRelativeTransform(FTransform(Facing,Rift,FVector(PyreStyles->CrystalScale*(1.f-.085f*i))));
                Ice->RegisterComponent();
                Ice->Activate();
                Ice->AdvanceSimulation(17,1.f/60.f);
                // Flash heat travels out from the fault center just before the ice fractures.
                if (Style->Flame && Style->TravelSize > 0)
                {
                    auto* Jet = NewObject<UNiagaraComponent>(Follow->GetOwner());
                    Jet->SetAutoActivate(false);
                    Jet->SetupAttachment(Follow);
                    Jet->SetAsset(Style->Flame);
                    Jet->SetRelativeTransform(FTransform(Facing,Rift + Facing.Vector()*29. + FVector(0,0,26),FVector(Style->TravelSize)));
                    Jet->RegisterComponent();
                    FTimerHandle Delay;
                    GetWorld()->GetTimerManager().SetTimer(Delay,FTimerDelegate::CreateWeakLambda(Jet,[Jet] {
                        Jet->Activate();
                        Jet->AdvanceSimulation(4,1.f/60.f);
                    }),Def(Spell).Duration*(.22f+.42f*i/Count),false);
                }
            }
            else if (!Follow)
            {
                if (PyreStyles->Fracture)
                    UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,PyreStyles->Fracture,
                        Site+Rift+FVector(0,0,66),Facing,FVector(1.2f));
                // The same gaps vent after the heat flash. Avoid covering the fracture with fog.
                if (VeilStyle && VeilStyle->Flash && (i%2)==0)
                {
                    FTimerHandle Steam;
                    GetWorld()->GetTimerManager().SetTimer(Steam,FTimerDelegate::CreateWeakLambda(this,[this,Site,Rift,Facing] {
                        if (VeilStyle && VeilStyle->Flash)
                            UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,VeilStyle->Flash,
                                Site+Rift+FVector(0,0,31),Facing,FVector(.45f*VeilStyle->FlashScale));
                    }),.62f*VeilStyle->BoilDelay+.012f*i+.001f,false);
                }
            }
        }
    }
    const float Magnitude = Size*(Follow ? Style->TravelSize : Style->ImpactSize);
    if (!Style->Flame || Magnitude<=0)
        return;

    // Keep looping systems on their owning field, stone or projectile. One-shots
    // stop emitting on a timer and let their remaining SubUV frames play out.
    UNiagaraComponent* FX = nullptr;
    if (Follow)
    {
        FX = NewObject<UNiagaraComponent>(Follow->GetOwner());
        FX->SetAutoActivate(false);
        FX->SetupAttachment(Follow);
        FX->SetRelativeLocation(Site);
        FX->SetAsset(Style->Flame);
        FX->RegisterComponent();
        FX->SetWorldScale3D(FVector(Magnitude));
    }
    else
    {
        FX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,Style->Flame,Site,
            FRotator::ZeroRotator,FVector(Magnitude),true,false,ENCPoolMethod::None,false);
        Window = Style->BurnSeconds;
    }
    if (!FX)
        return;
    UE_LOG(LogTemp,Verbose,TEXT("Pyre layer %s %s"),*Style->Flame->GetName(),Follow ? TEXT("travel") : TEXT("impact"));
    FX->ComponentTags.Add(TEXT("PyreFlame"));
    FX->Activate();
    if (Style->WarmFrames > 0)
        FX->AdvanceSimulation(FMath::Min(12,Style->WarmFrames),1.f/60.f);
    if (!Follow || Window>0)
    {
        FTimerHandle Stop;
        FX->SetAutoDestroy(true);
        GetWorld()->GetTimerManager().SetTimer(Stop,FTimerDelegate::CreateWeakLambda(FX,[FX] {
            FX->Deactivate();
        }),FMath::Clamp(Window,.01f,Spell==ETechnique::InfernoField ? 30.f : 2.f),false);
    }
}

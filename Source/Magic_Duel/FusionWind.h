#pragma once

#include "MageSpellVfx.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

// These six spell looks use Field for the local air current. No gameplay actor or collision.
namespace FusionWind
{
inline void StopAfter(UNiagaraComponent* Flow, float Seconds)
{
    if (!Flow || Seconds <= 0)
        return;
    FTimerHandle Handle;
    Flow->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Flow, [Flow] {
        Flow->Deactivate();
    }), Seconds, false);
}

// Timed deactivation also bounds emission if an attachment is detached early.
inline void Carry(const UMageSpellVfx* Look, USceneComponent* Parent, FVector Offset, FVector Axis,
                  float Seconds, float Scale = 1.f)
{
    if (!Look || !Look->Field.System || !Parent || Parent->GetWorld()->GetNetMode() == NM_DedicatedServer)
        return;
    const FVector Local = Parent->GetComponentTransform().InverseTransformVectorNoScale(Axis.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector));
    if (auto* Flow = UNiagaraFunctionLibrary::SpawnSystemAttached(Look->Field.System, Parent, NAME_None,
        Offset, FRotationMatrix::MakeFromZ(Local).Rotator(), EAttachLocation::KeepRelativeOffset, true, true,
        ENCPoolMethod::None, false))
    {
        Flow->SetWorldScale3D(FVector(Scale * Look->Field.Scale));
        Flow->AdvanceSimulation(3, 1.f / 60.f);
        StopAfter(Flow, Seconds);
    }
}

inline void Gust(const UMageSpellVfx* Look, UObject* Context, FVector At, FVector Axis, float Seconds, float Scale = 1.f)
{
    if (!Look || !Look->Field.System || Context->GetWorld()->GetNetMode() == NM_DedicatedServer)
        return;
    auto* Flow = UNiagaraFunctionLibrary::SpawnSystemAtLocation(Context, Look->Field.System, At,
        FRotationMatrix::MakeFromZ(Axis).Rotator(), FVector(Look->Field.Scale * Scale));
    StopAfter(Flow, Seconds);
}
}

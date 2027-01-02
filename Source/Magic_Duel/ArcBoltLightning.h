#pragma once

#include "MageSpellVfx.h"
#include "NiagaraComponent.h"
#include "TimerManager.h"

namespace ArcBoltLightning
{
    // The original lightning spans 1000 cm along local -Z. Stretch only that axis,
    // so varying the distance to the target never changes the width of the bolt.
    inline void Fit(UNiagaraComponent& Part, const FVector& A, const FVector& B, float Width)
    {
        const FVector Axis = A - B;
        Part.SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Axis).ToQuat(), A,
                                          FVector(Width, Width, FMath::Max(.001, Axis.Size() / 1000.))));
    }

    inline UNiagaraComponent* Strike(AActor& Owner, UNiagaraSystem* System, const FVector& A, const FVector& B,
                                     float Width)
    {
        auto* Part = NewObject<UNiagaraComponent>(&Owner);
        Part->SetAutoActivate(false);
        Part->SetAsset(System);
        // These emitters belong to the ground strike. Arc Bolt has its own contact system.
        for (const FName Name : {FName(TEXT("ImpactFlareDark")), FName(TEXT("ImpactFlareBright")), FName(TEXT("StretchParticles"))})
            Part->SetEmitterEnable(Name, false);
        Fit(*Part, A, B, Width);
        Part->RegisterComponent();
        Part->Activate();
        return Part;
    }

    inline void Pulse(AActor& Owner, const FMageNiagaraLook& Channel, FVector A, FVector B, float Weight, float Seconds)
    {
        if (!Channel.System || Channel.Scale <= 0 || FVector::DistSquared(A, B) < 25.)
            return;
        auto* Part = Strike(Owner, Channel.System, A, B, Channel.Scale * Weight);
        Part->AdvanceSimulation(2, 1.f / 60.f);
        FTimerHandle End;
        Owner.GetWorldTimerManager().SetTimer(End, FTimerDelegate::CreateWeakLambda(Part, [Part] {
            Part->DestroyComponent();
        }), FMath::Clamp(Seconds, .04f, .28f), false);
    }

    inline void Contact(AActor& Owner, const UMageSpellVfx& Look, const FVector& Site, float Window)
    {
        const FVector Forward = (Site - Owner.GetActorLocation()).GetSafeNormal2D();
        const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
        const float Reach = FMath::Clamp(Look.LineSpacing, 60.f, 600.f);
        // Unequal lengths and lifetimes keep the contact from reading as a radial star.
        const FVector Ends[] = {Right * .81 + FVector::UpVector * .51 - Forward * .16,
                                Right * -.59 + FVector::UpVector * .19 + Forward * .12,
                                Right * -.21 - FVector::UpVector * .48 - Forward * .31};
        for (int32 i = 0; i < UE_ARRAY_COUNT(Ends); ++i)
        {
            auto* Part = Strike(Owner, Look.Flight.System, Site, Site + Ends[i] * Reach, Look.Flight.Scale * (.38f - .07f*i));
            FTimerHandle Timer;
            Owner.GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(Part, [Part] {
                Part->DestroyComponent();
            }), FMath::Clamp(Window * (.49f - .10f*i), .045f, .32f), false);
        }
    }
}

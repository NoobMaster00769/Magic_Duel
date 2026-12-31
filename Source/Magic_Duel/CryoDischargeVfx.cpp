#include "CryoDischargeVfx.h"
#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "NiagaraSystem.h"
#include "ArcBoltLightning.h"

namespace
{
void CryoArc(AActor& Owner, const UCryoDischargeVfx& Style, FVector A, FVector B, float Scale)
{
    if (!Style.Channel || Style.ArcWidth <= 0 || FVector::DistSquared(A,B) < 4.)
        return;
    auto* FX = ArcBoltLightning::Strike(Owner, Style.Channel, A, B, Style.ArcWidth * Scale);
    FX->ComponentTags.Add(TEXT("CryoCurrent"));
    FTimerHandle Timer;
    Owner.GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(FX, [FX] {
        FX->DestroyComponent();
    }), FMath::Clamp(Style.FlashSeconds,.03f,.24f), false);
}
}

void AWeaveForm::UpdateCryoWake(const FVector& Previous)
{
    auto* V = Source->CryoStyle.Get();
    const auto* Entry = Source->Art(Id);
    if (!V || !V->Channel || !Entry || !Entry->ShowTravel || V->WakeLength <= 0 || V->WakeWidth <= 0)
        return;
    const FVector Head = GetActorLocation();
    if (!IsValid(ArcWake))
    {
        ArcOrigin = Previous;
        if (!HasAuthority() && Entry->Look)
            if (auto* M = Cast<AMageCharacter>(GetOwner()))
                M->GetCastingHandOrigin(*Entry->Look, GetActorForwardVector(), ArcOrigin);
    }
    else if (FVector::DotProduct(Head - Previous, ArcDirection) < -1.)
        ArcOrigin = Previous;
    const FVector Run = (Head - ArcOrigin).GetClampedToMaxSize(V->WakeLength);
    if (Run.SizeSquared() < 1.)
        return;
    ArcDirection = Run.GetSafeNormal();
    if (!IsValid(ArcWake))
        ArcWake = ArcBoltLightning::Strike(*this, V->Channel, Head - Run, Head, V->WakeWidth);
    else
    {
        ArcBoltLightning::Fit(*ArcWake, Head - Run, Head, V->WakeWidth);
        if (ArcWake->IsComplete())
            ArcWake->Activate(true);
    }
}

void UArcaneWeaving::CryoImpact(FVector Site)
{
    const auto* Entry = Art(ETechnique::CryoDischarge);
    if (!CryoStyle || !Entry || !Entry->ShowBurst || !Mage() || GetNetMode() == NM_DedicatedServer)
        return;
    const auto& V = *CryoStyle;
    const FVector Z = FVector::UpVector;
    const FVector Forward = (Site - Mage()->GetActorLocation()).GetSafeNormal2D();
    const FVector Side = FVector::CrossProduct(Z,Forward);
    const float Reach = Def(ETechnique::CryoDischarge).Radius * V.Spread;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(CryoIce), false, Mage());
    Q.AddIgnoredActor(Rival.Get());
    auto After = [this](float Seconds, auto Action) {
        if (Seconds <= 0)
            return Action();
        FTimerHandle Timer;
        GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, Action), Seconds, false);
    };
    // A bolt can hit an airborne rival. Never float ground ice at the hit point.
    for (int32 i = 0; i < 3; ++i)
        CryoArc(*Mage(), V, Site, Site + (Side*(i-1.) + Z*(i==1 ? .88 : -.46) - Forward*.34) * 104., .72f);
    const int32 Count = FMath::Clamp(V.Clusters,1,7);
    FVector Last = Site;
    for (int32 i = 0; i < Count && V.Ice; ++i)
    {
        const float T = float((i+1)/2) / FMath::Max(1,Count/2);
        const FVector Probe = Site + Side * ((i%2 ? -1. : 1.) * T * Reach) +
            Forward * Reach * (i ? FMath::FRandRange(.04f,.46f) : -.08f);
        FHitResult Floor;
        if (!GetWorld()->LineTraceSingleByObjectType(Floor, Probe+Z*42., Probe-Z*220.,
                FCollisionObjectQueryParams(ECC_WorldStatic), Q) || Floor.ImpactNormal.Z < .55)
            continue;
        const FVector Base = Floor.ImpactPoint + Z*2.;
        const float Size = i ? FMath::FRandRange(.61f,.94f) : 1.13f;
        const FVector Tip = Base + Z*V.TipHeight*Size + Side*FMath::FRandRange(-12.f,12.f);
        const float Delay = T*V.GrowthSeconds;
        const auto Facing = FRotationMatrix::MakeFromZX(Floor.ImpactNormal,Forward).Rotator();
        After(Delay, [this, Base, Facing, Size] {
            if (!Mage() || !CryoStyle || !CryoStyle->Ice || Phase == EWeavePhase::Countdown || Phase == EWeavePhase::Finished)
                return;
            auto* Part = NewObject<UNiagaraComponent>(Mage());
            Part->SetAutoActivate(false);
            Part->SetAsset(CryoStyle->Ice);
            Part->SetAutoDestroy(true);
            Part->SetWorldTransform(FTransform(Facing, Base, FVector(CryoStyle->IceScale * Size)));
            Part->ComponentTags.Add(TEXT("CryoIce"));
            Part->RegisterComponent();
            Part->Activate();
        });
        for (int32 Pulse = 0; Pulse < FMath::Clamp(V.PulseCount,1,4); ++Pulse)
        {
            const float At = Delay + (Pulse+1)*V.PulseDelay;
            After(At, [this, Base, Tip, Last, Pulse] {
                if (!Mage() || !CryoStyle || Phase == EWeavePhase::Countdown || Phase == EWeavePhase::Finished)
                    return;
                const FVector Peak = FMath::Lerp(Base, Tip, Pulse ? 1. : .68);
                CryoArc(*Mage(), *CryoStyle, Base, Peak, 1.f/(1.f+Pulse*.22f));
                if (Pulse == 1 || (Pulse == 0 && CryoStyle->PulseCount == 1))
                    CryoArc(*Mage(), *CryoStyle, Last, Peak, .7f);
            });
        }
        Last = Tip;
    }
}

#include "CometRushVfx.h"
#include "FusionWind.h"
#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

void UArcaneWeaving::UpdateCometWake()
{
    if (GetNetMode() == NM_DedicatedServer || !Mage())
        return;
    const auto* Entry = Art(ETechnique::CometRush);
    // Recovery includes the dash until the ordinary recovery window begins.
    if (Current != ETechnique::CometRush || !RushStyle || Phase != EWeavePhase::Recovery ||
        Until - Now() <= Active().Recovery || !Entry || !Entry->ShowTravel || !Entry->Travel)
    {
        if (auto* Old = CometWake.Get())
        {
            Old->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
            Old->Deactivate();
            FTimerHandle Timer;
            GetWorld()->GetTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(Old,[Old] {
                Old->DestroyComponent();
            }), RushStyle ? RushStyle->FadeSeconds : .72f,false);
            CometWake.Reset();
        }
        return;
    }
    if (!CometWake.IsValid())
    {
        auto* Root = Mage()->GetRootComponent();
        CometWake = UNiagaraFunctionLibrary::SpawnSystemAttached(Entry->Travel,Root,NAME_None,
            Root->GetComponentTransform().InverseTransformVectorNoScale(-Aim().GetSafeNormal2D()*RushStyle->TailOffset),
            FRotator::ZeroRotator,EAttachLocation::KeepRelativeOffset,false,true,ENCPoolMethod::None,false);
        if (CometWake.IsValid())
        {
            CometWake->SetWorldRotation(Aim().GetSafeNormal2D().Rotation());
            CometWake->SetRelativeScale3D(FVector(Entry->TravelScale));
            FusionWind::Carry(Entry->Look, CometWake.Get(), FVector::ZeroVector,
                              -CometWake->GetForwardVector(), Active().Duration);
            // Split the burning wake around the wind channel, then reunite at impact.
            for (const float Side : {-1.f,1.f})
                PyreLayer(ETechnique::CometRush,FVector(0,Side*RushStyle->TailOffset*.58f,-18),
                          CometWake.Get(),.72f,Active().Duration);
        }
    }
}

void UArcaneWeaving::CometImpact(FVector Site)
{
    const auto* Entry = Art(ETechnique::CometRush);
    if (!RushStyle || !Mage() || GetNetMode()==NM_DedicatedServer || !Entry || !Entry->ShowBurst)
        return;
    const auto& V = *RushStyle;
    const FVector Forward = (Mage()->HasAuthority() ? Direction : Aim()).GetSafeNormal2D();
    const FVector Side = FVector::CrossProduct(FVector::UpVector,Forward);
    if (V.Airburst && V.WindScale > 0)
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,V.Airburst,Site,Forward.Rotation(),FVector(V.WindScale));
    for (int i=-1; i<=1; ++i)
    {
        const FVector BurstSite = Site + (Forward*(i ? .52 : 1.) + Side*i*.7)*V.Reach;
        FTimerHandle Timer;
        GetWorld()->GetTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(this,[this,BurstSite,i,Site] {
            if (!RushStyle || !RushStyle->Fireburst || RushStyle->FireScale <= 0 ||
                Phase==EWeavePhase::Countdown || Phase==EWeavePhase::Finished)
                return;
            FusionWind::Gust(Def(ETechnique::CometRush).Look, this, BurstSite,
                             BurstSite - Site + FVector(0,0,53), .125f, .76f);
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,RushStyle->Fireburst,BurstSite,FRotator::ZeroRotator,
                FVector(RushStyle->FireScale*(i ? .74f : 1.f)));
        }), i ? V.FollowThrough : .012f,false);
    }
}

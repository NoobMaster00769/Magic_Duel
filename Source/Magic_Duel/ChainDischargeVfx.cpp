#include "ChainDischargeVfx.h"
#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "NiagaraSystem.h"
#include "ArcBoltLightning.h"

namespace
{
void ChannelPart(AActor& Owner, UNiagaraSystem* FX, FVector A, FVector B, float Width, float Seconds, bool Jump = false)
{
    if (Width <= 0 || FVector::DistSquared(A, B) < 1.)
        return;
    auto* Part = ArcBoltLightning::Strike(Owner, FX, A, B, Width);
    Part->ComponentTags.Add(TEXT("ChainRibbon"));
    if (Jump)
        Part->ComponentTags.Add(TEXT("ChainJump"));
    FTimerHandle Timer;
    Owner.GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(Part, [Part] {
        Part->DestroyComponent();
    }), FMath::Clamp(Seconds, .02f, .4f), false);
}
}

void UArcaneWeaving::ChainStrike_Implementation(FVector_NetQuantize Palm, FVector_NetQuantize Contact,
                                                bool HasRelay, FVector_NetQuantize Relay)
{
    if (GetNetMode() == NM_DedicatedServer || !Mage())
        return;
    const int32 Seed = FMath::Rand();
    auto Link = [this, Seed](FVector A, FVector B, bool Jump, bool Return) {
        auto* Caster = Mage();
        auto* ArtEntry = Art(ETechnique::ChainDischarge);
        if (!IsValid(Caster) || !ArtEntry || !ArtEntry->Look || !ArtEntry->Look->Release.System ||
            Phase == EWeavePhase::Countdown || Phase == EWeavePhase::Finished)
            return;
        auto& Style = *ArtEntry->Look;
        const auto& V = ChainPresentation ? *ChainPresentation.Get() : *GetDefault<UChainDischargeVfx>();
        auto* FX = Style.Release.System.Get();
        const FVector D = B - A;
        const float Span = D.Size();
        if (Span < 1.f)
            return;
        const float Width = Style.Release.Scale * (Jump ? V.JumpWidth : 1.f);
        if (Return)
        {
            ChannelPart(*Caster, FX, B, A, Width * V.ReturnWidth, V.ReturnSeconds);
            return;
        }

        // Joining the segments at real branch roots keeps the forks connected even on short hops.
        const FVector Axis = D / Span;
        FVector Side, Up;
        Axis.FindBestAxisVectors(Side, Up);
        const int32 Count = FMath::Clamp(V.Branches, 0, 4);
        const float Reach = FMath::Min(Style.LineSpacing, Span * .44f);
        FRandomStream Rng(Seed ^ (Jump ? 173 : 0));
        FVector Prev = A;
        const double PhaseAngle = Rng.FRandRange(0.f, 2.f * PI);
        for (int32 i = 0; i <= Count; ++i)
        {
            const double Theta = PhaseAngle + i * 2.4;
            const FVector Out = Side * FMath::Cos(Theta) + Up * FMath::Sin(Theta);
            const FVector Node = i == Count ? B :
                A + D * ((i + Rng.FRandRange(.76f, 1.1f)) / (Count + 1)) +
                Out * FMath::Min(V.Bend, Span * .06f);
            ChannelPart(*Caster, FX, Prev, Node, Width, V.ChannelSeconds, Jump);
            if (i < Count)
            {
                const FVector Tip = Node + (Out + Axis * Rng.FRandRange(.12f, .77f)) * Reach * Rng.FRandRange(.65f, 1.f);
                ChannelPart(*Caster, FX, Node, Tip, Width * V.BranchWidth, V.BranchSeconds);
            }
            Prev = Node;
        }
        for (int32 i = 0; i < FMath::Clamp(V.ContactForks, 0, 3); ++i)
        {
            const double Theta = PhaseAngle + 1.4 + i * 2.55;
            const FVector Kick = Side * FMath::Cos(Theta) + Up * FMath::Sin(Theta) - Axis * .26;
            ChannelPart(*Caster, FX, B, B + Kick * Reach * Rng.FRandRange(.38f, .8f),
                        Width * V.BranchWidth, V.BranchSeconds);
        }
        if (Jump && V.JumpFlashScale > 0 && ArtEntry->ShowBurst && ArtEntry->Burst)
            MageVfx::SpawnBurst(*GetWorld(), Style.Impact, B + ArtEntry->BurstOffset * V.JumpFlashScale,
                                FRotator::ZeroRotator, ArtEntry->BurstScale * V.JumpFlashScale);
    };
    auto Schedule = [this, Link](FVector A, FVector B, bool Jump, bool Return, float Delay) {
        if (Delay <= 0)
            return Link(A, B, Jump, Return);
        FTimerHandle Timer;
        GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [=] {
            Link(A, B, Jump, Return);
        }), Delay, false);
    };
    const auto* V = ChainPresentation ? ChainPresentation.Get() : GetDefault<UChainDischargeVfx>();
    Schedule(Palm, Contact, false, false, 0);
    if (V->ReturnWidth > 0)
        Schedule(Palm, Contact, false, true, V->ReturnDelay);
    if (HasRelay)
    {
        Schedule(Contact, Relay, true, false, V->JumpDelay);
        if (V->ReturnWidth > 0)
            Schedule(Contact, Relay, true, true, V->JumpDelay + V->ReturnDelay);
    }
}

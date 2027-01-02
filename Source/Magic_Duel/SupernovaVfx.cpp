#include "SupernovaVfx.h"
#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "ArcBoltLightning.h"

namespace
{
void EndNova(UNiagaraComponent* Part, float Seconds)
{
    FTimerHandle Timer;
    Part->GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(Part, [Part] {
        Part->DestroyComponent();
    }), Seconds, false);
}

void NovaArc(AActor& Owner, UNiagaraSystem* System, FVector A, FVector B, float Width, float Seconds)
{
    if (!System || Width <= 0 || FVector::DistSquared(A, B) < 4.)
        return;
    auto* Part = ArcBoltLightning::Strike(Owner, System, A, B, Width);
    Part->ComponentTags.Add(TEXT("NovaBranch"));
    EndNova(Part, Seconds);
}
}

void AWeaveForm::UpdateNovaCore()
{
    const auto* V = Source->NovaStyle.Get();
    const float Time = Source->Now();
    if (!V || !V->Channel || Time < NextNovaArc || Time >= Expires)
        return;
    NextNovaArc = Time + FMath::Max(.04f, V->PullInterval);
    const float Fraction = FMath::Clamp((Expires-Time)/FMath::Max(.01f, Expires-Birth), 0.f, 1.f);
    const FVector Core = GetActorLocation() + FVector::UpVector * V->Lift;
    const float Bias = FMath::FRandRange(0.f, 360.f);
    for (int32 i = 0; i < 3; ++i)
    {
        const FVector Out = FRotator(0, Bias + i*120.f + FMath::FRandRange(-25.f,25.f), 0).Vector();
        const FVector Edge = GetActorLocation() + Out * Radius * (.16 + .62*Fraction) +
                             FVector::UpVector * FMath::FRandRange(24.f,145.f);
        NovaArc(*this, V->Channel, Edge, Core, V->PullWidth * (1.35f - Fraction*.7f), V->PullInterval*1.15f);
    }
}

void UArcaneWeaving::NovaImpact(FVector Site)
{
    if (!NovaStyle || !Mage() || GetNetMode() == NM_DedicatedServer)
        return;
    const auto* Entry = Art(ETechnique::Supernova);
    if (!Entry || !Entry->ShowBurst)
        return;
    const auto& V = *NovaStyle;
    const FVector Z = FVector::UpVector;
    const FVector Core = Site + Z * V.Lift;
    if (V.Sky && V.StrikeWidth > 0)
    {
        auto* Bolt = NewObject<UNiagaraComponent>(Mage());
        Bolt->SetAutoActivate(false);
        Bolt->SetAsset(V.Sky);
        Bolt->SetEmitterEnable(TEXT("ImpactFlareDark"), false);
        Bolt->SetEmitterEnable(TEXT("ImpactFlareBright"), false);
        Bolt->SetWorldTransform(FTransform(FQuat::Identity, Site + Z*1000., FVector(V.StrikeWidth, V.StrikeWidth, 1.)));
        Bolt->ComponentTags.Add(TEXT("NovaStrike"));
        Bolt->RegisterComponent();
        Bolt->Activate();
        Bolt->AdvanceSimulation(6, 1.f/60.f);
        EndNova(Bolt, .26f);
        NovaArc(*Mage(), V.Channel, Site + Z*1100., Core, V.StrikeWidth*.84f, .155f);
    }

    auto Ignite = [this](FVector Position, float Size) {
        if (!NovaStyle || !NovaStyle->FireBurst || Size <= 0 || Phase == EWeavePhase::Countdown ||
            Phase == EWeavePhase::Finished)
            return;
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, NovaStyle->FireBurst, Position,
            FRotator::ZeroRotator, FVector(Size), true, true, ENCPoolMethod::None, false);
    };
    auto After = [this](float Seconds, auto Action) {
        FTimerHandle Timer;
        GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, Action), Seconds, false);
    };
    const float Duration = FMath::Max(.05f, V.ExpansionTime);
    const int32 Count = FMath::Clamp(V.Branches, 0, 10);
    const float Reach = Def(ETechnique::Supernova).Radius * V.Spread;
    const float Bias = FMath::FRandRange(0.f, 360.f);
    for (int32 i = 0; i < Count; ++i)
    {
        const float Angle = Bias + 360.f * (i + FMath::FRandRange(-.24f,.24f)) / Count;
        const FVector Out = FRotator(0, Angle, 0).Vector();
        const FVector Bend = Core + Out*Reach*.41 + Z*FMath::FRandRange(-38.f,86.f);
        const FVector Edge = Site + Out*Reach*FMath::FRandRange(.72f,1.f) + Z*FMath::FRandRange(20.f,105.f);
        const float Width = V.ArcWidth * FMath::FRandRange(.72f,1.f);
        const float Size = V.FireScale * FMath::FRandRange(.63f,1.f);
        NovaArc(*Mage(), V.Channel, Core, Bend, Width, .18f);
        After(Duration * FMath::FRandRange(.27f,.58f), [this, Ignite, Bend, Edge, Width, Size] {
            if (!Mage() || !NovaStyle || Phase == EWeavePhase::Countdown || Phase == EWeavePhase::Finished)
                return;
            Ignite(Bend, Size);
            NovaArc(*Mage(), NovaStyle->Channel, Bend, Edge, Width*.73f, .145f);
        });
        After(Duration * FMath::FRandRange(.76f,1.2f), [this, Ignite, Edge, Size, Bend, Width] {
            Ignite(Edge, Size*.64f);
            if (Mage() && NovaStyle && Phase!=EWeavePhase::Countdown && Phase!=EWeavePhase::Finished)
                NovaArc(*Mage(), NovaStyle->Channel, Edge, Bend + FVector::UpVector*95., Width*.61f,.105f);
        });
    }
    // Offset the rising bursts in space and time so the upper flame rolls out of the initial flash.
    const FVector Crosswind = Mage()->GetActorRightVector() * 65.;
    for (int32 i = 0; i < 3; ++i)
    {
        const FVector Crown = Core + Z*V.Rise*(i+1)/3. + Crosswind*FMath::FRandRange(-1.f,1.f);
        const float Size = V.ColumnScale * (1.f - i*.15f);
        After(Duration*(.33f+i*.61f), [Ignite, Crown, Size] { Ignite(Crown, Size); });
        if (i > 0 && Count > 0 && Size > 0)
        {
            After(Duration*(1.15f+i*.55f), [this, Crown, Core, Reach, Bias, Count] {
                if (!Mage() || !NovaStyle || Phase == EWeavePhase::Countdown || Phase == EWeavePhase::Finished)
                    return;
                for (int32 j = 0; j < FMath::Min(Count, 4); ++j)
                {
                    const FVector Ray = FRotator(0, Bias+j*90.f+FMath::FRandRange(-36.f,36.f), 0).Vector();
                    const FVector Elbow = Crown + Ray*Reach*.48 + FVector::UpVector*FMath::FRandRange(-80.f, 65.f);
                    const float Width = NovaStyle->ArcWidth * FMath::FRandRange(.52f, .89f);
                    NovaArc(*Mage(), NovaStyle->Channel, Crown, Elbow, Width, .135f);
                    NovaArc(*Mage(), NovaStyle->Channel, Elbow, Core+Ray*Reach*.83, Width*.73f, .108f);
                }
            });
        }
    }
}

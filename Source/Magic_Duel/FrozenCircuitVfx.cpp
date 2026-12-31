#include "FrozenCircuitVfx.h"
#include "ArcaneWeaving.h"
#include "ArcBoltLightning.h"
#include "MageCharacter.h"
#include "Components/BoxComponent.h"
#include "NiagaraSystem.h"

namespace
{
template<class F>
void CircuitDelay(AActor& Field, float Seconds, F Action)
{
    FTimerHandle Timer;
    Field.GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(&Field, Action),
                                           FMath::Max(.001f, Seconds), false);
}
}

// Collision exists on the server and predicting clients, independently of Niagara.
void AWeaveForm::BuildCircuitWall()
{
    const float Height = Source->Rules.CircuitWallHeight;
    if (Height <= 0)
        return;
    constexpr int Segments = 20;
    const float Reach = Radius * Source->Rules.CircuitWallReach;
    for (int i=0; i<Segments; ++i)
    {
        const FRotator Facing(0,360.f*i/Segments,0);
        auto* Wall = NewObject<UBoxComponent>(this);
        Wall->SetupAttachment(RootComponent);
        Wall->SetBoxExtent(FVector(14., Reach*FMath::Tan(PI/Segments)+4., Height*.5+18.));
        Wall->SetRelativeLocationAndRotation(Facing.Vector()*Reach + FVector::UpVector*(Height*.5-18.), Facing);
        Wall->SetCanEverAffectNavigation(false);
        Wall->CanCharacterStepUpOn = ECB_No;
        Wall->SetGenerateOverlapEvents(false);
        Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Wall->SetCollisionObjectType(ECC_WorldDynamic);
        Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
        Wall->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        Wall->ComponentTags.Add(TEXT("CircuitWall"));
        Wall->RegisterComponent();
    }
}

void AWeaveForm::StartCircuit()
{
    const auto* Art = Source->Art(Id);
    if (!Source->CircuitStyle || !Art || !Art->ShowTravel)
        return;
    const auto& V = *Source->CircuitStyle;
    const FVector Z = FVector::UpVector;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(CircuitFloor), false, GetOwner());
    Q.AddIgnoredActor(Source->Rival.Get());
    // Stable per cast, also for clients that receive the field late.
    FRandomStream Rng(FMath::RoundToInt(Birth * 100.f));
    const int32 Count = FMath::Clamp(V.Clusters,5,14);
    const float StartAngle = Rng.FRandRange(0.f,360.f);
    for (int i = 0; i < Count; ++i)
    {
        const FVector Axis = FRotator(0,StartAngle + (i+Rng.FRandRange(-V.Scatter,V.Scatter))*360.f/Count,0).Vector();
        const float Strength = Rng.FRandRange(V.InnerScale,.98f);
        const float Distance = Radius * Source->Rules.CircuitWallReach * V.Reach * (1.f-Rng.FRandRange(-.35f,.35f)*V.Scatter);
        const float Lag = V.GrowthDelay * Rng.FRandRange(.15f,1.7f);
        FVector Point = GetActorLocation() + Axis * Distance;
        FHitResult Floor;
        if (!GetWorld()->LineTraceSingleByObjectType(Floor, Point+Z*80., Point-Z*225.,
            FCollisionObjectQueryParams(ECC_WorldStatic), Q) || Floor.ImpactNormal.Z < .55)
            continue;
        Point = Floor.ImpactPoint + Z*2.;
        CircuitFeet.Add(Point);
        CircuitTips.Add(Point + Z*V.TipHeight*Strength);
        if (!V.Ice)
            continue;
        {
            const float Delay = Lag;
            const FVector Base = Point;
            const float Size = V.IceScale * Strength;
            const auto Rotation = FRotationMatrix::MakeFromZX(Floor.ImpactNormal, Axis).ToQuat();
            CircuitDelay(*this, Delay, [this, Base, Size, Rotation] {
                if (!IsValid(Source) || !Source->CircuitStyle || !Source->CircuitStyle->Ice)
                    return;
                const auto& Style = *Source->CircuitStyle;
                auto* Ice = NewObject<UNiagaraComponent>(this);
                Ice->SetAutoActivate(false);
                Ice->SetAsset(Style.Ice);
                Ice->SetWorldTransform(FTransform(Rotation, Base, FVector(Size)));
                Ice->ComponentTags.Add(TEXT("CircuitIce"));
                Ice->RegisterComponent();
                Ice->Activate();
                // Hold the artist's one-shot at full growth for the lifetime of this field.
                TWeakObjectPtr<UNiagaraComponent> Weak = Ice;
                CircuitDelay(*this, Style.HoldAt, [Weak] { if (Weak.IsValid()) Weak->SetPaused(true); });
                for (int i = 1; i <= 8; ++i)
                {
                    const float T = i/9.f;
                    const float Time = Expires - Source->Now() - Style.RetreatTime*(1-T);
                    if (Time > 0)
                        CircuitDelay(*this, Time, [Weak, Size, T] {
                            if (Weak.IsValid())
                                Weak->SetWorldScale3D(FVector(Size, Size, Size*(1-T*T)));
                        });
                }
            });
        }
    }
    CircuitDelay(*this, V.GrowthDelay + .28f, [this] { FlashCircuit(true); });
    FTimerHandle Sustain;
    GetWorldTimerManager().SetTimer(Sustain, FTimerDelegate::CreateWeakLambda(this, [this] {
        FlashCircuit(false);
    }), FMath::Max(.12f, V.IdlePeriod), true);
}

void AWeaveForm::FlashCircuit(bool Pulse)
{
    if (!IsValid(Source) || !Source->CircuitStyle || CircuitFeet.IsEmpty())
        return;
    const auto& V = *Source->CircuitStyle;
    const float Now = Source->Now();
    if (!V.Channel || Now >= Expires || Now-CircuitFlashTime < (Pulse ? .085f : .29f))
        return;
    if (Pulse)
        CircuitFlashTime = Now;
    const float Width = Pulse ? V.PulseWidth : V.IdleWidth;
    if (Width <= 0)
        return;
    const FVector Z = FVector::UpVector;
    const FVector Core = GetActorLocation() + Z*14.;
    auto Arc = [this, Width, Pulse](FVector A, FVector B, float Weight) {
        if (!IsValid(Source) || !Source->CircuitStyle || !Source->CircuitStyle->Channel)
            return;
        const auto& Style = *Source->CircuitStyle;
        auto* Bolt = ArcBoltLightning::Strike(*this, Style.Channel, A, B, Width*Weight);
        Bolt->ComponentTags.Add(Pulse ? TEXT("CircuitPulse") : TEXT("CircuitIdle"));
        TWeakObjectPtr<UNiagaraComponent> Weak = Bolt;
        CircuitDelay(*this, Style.FlashSeconds, [Weak] { if (Weak.IsValid()) Weak->DestroyComponent(); });
    };
    const int N = CircuitFeet.Num();
    if (!Pulse)
    {
        // Low currents mark the original damage lanes independently of the ice.
        const FVector Axis = (CircuitStep % 2 ? FVector::ForwardVector : FVector::RightVector);
        Arc(Core + Axis*Radius*.96, Core, .85f);
        Arc(Core - Axis*Radius*.96, Core, .85f);
        for (int i = 0; i < N; ++i)
            if (V.RimWidth > 0 && (i + CircuitStep) % 3 == 0)
                Arc(CircuitTips[i], CircuitTips[(i+1)%N], V.RimWidth/Width);
        ++CircuitStep;
        return;
    }
    for (int i = 0; i < N; ++i)
    {
        const FVector Tip = CircuitTips[i];
        const FVector Other = CircuitTips[(i+1)%N];
        const float Lag = .023f*FMath::Min(i,N-i);
        CircuitDelay(*this, Lag, [Arc, Base = CircuitFeet[i], Tip] { Arc(Base, Tip, .74f); });
        if (V.RimWidth > 0)
            CircuitDelay(*this, Lag+.044f, [Arc, Tip, Other, Scale = V.RimWidth/Width] { Arc(Tip, Other, Scale); });
        if (i % 3 == 0)
            CircuitDelay(*this, .155f, [Arc, Tip, Core] { Arc(Tip, Core, .89f); });
    }
    if (Source->Rival && FVector::Dist2D(Source->Rival->GetActorLocation(), Core) <= Radius && Pulse)
    {
        const FVector End = Source->Rival->GetActorLocation();
        const FVector Delta = End - Core;
        if (FMath::Min(FMath::Abs(Delta.X), FMath::Abs(Delta.Y)) <= Source->Rules.CircuitWidth)
            CircuitDelay(*this, .149f, [Arc, Core, End] { Arc(Core, End, 1.22f); });
    }
}

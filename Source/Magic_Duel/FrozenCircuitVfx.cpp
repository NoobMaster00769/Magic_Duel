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

void AWeaveForm::StartCircuit()
{
    const auto* Art = Source->Art(Id);
    if (!Source->CircuitStyle || !Art)
        return;
    const auto& V = *Source->CircuitStyle;
    const FVector Z = FVector::UpVector;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(CircuitFloor), false, GetOwner());
    Q.AddIgnoredActor(Source->Rival.Get());
    // Stable per cast, also for clients that receive the field late.
    FRandomStream Rng(FMath::RoundToInt(Birth * 100.f));
    const int32 Count = IceHP.Num();
    Q.AddIgnoredActor(this);
    for (int i = 0; i < Count; ++i)
    {
        const FVector Axis = FRotator(0,(i+Rng.FRandRange(-V.Scatter,V.Scatter)*.58f)*360.f/Count,0).Vector();
        const float Strength = Rng.FRandRange(V.InnerScale,.98f);
        const float Distance = Radius * Source->Rules.CircuitWallReach * V.Reach * (1.f-Rng.FRandRange(-.35f,.35f)*V.Scatter);
        const float Lag = V.GrowthDelay * Rng.FRandRange(.15f,1.7f);
        FVector Point = GetActorLocation() + Axis * Distance;
        FHitResult Floor;
        if (GetWorld()->LineTraceSingleByObjectType(Floor, Point+Z*80., Point-Z*225.,
            FCollisionObjectQueryParams(ECC_WorldStatic), Q) && Floor.ImpactNormal.Z >= .55)
            Point = Floor.ImpactPoint + Z*2.;
        else
            Floor.ImpactNormal = Z;
        CircuitFeet.Add(Point);
        CircuitTips.Add(Point + Z*V.TipHeight*Strength);
        if (!Standing(i)) continue;
        // Derive the physical crystal from the same seeded point as its art, including on servers.
        auto* Core = NewObject<UBoxComponent>(this);
        IceCores[i] = Core;
        Core->SetupAttachment(RootComponent);
        const float HalfHeight = FMath::Max(20.f,V.TipHeight*Strength*.5f);
        const float HalfWidth = FMath::Clamp(Radius*.115f*Strength,20.f,64.f);
        Core->SetBoxExtent(FVector(HalfWidth,HalfWidth,HalfHeight));
        Core->SetRelativeLocation(Point-GetActorLocation()+Z*HalfHeight);
        Core->SetCanEverAffectNavigation(false);
        Core->SetGenerateOverlapEvents(false);
        Core->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Core->SetCollisionObjectType(ECC_WorldDynamic);
        Core->SetCollisionResponseToAllChannels(ECR_Ignore);
        Core->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Core->ComponentTags.Add(TEXT("CircuitCore"));
        Core->RegisterComponent();
        if (!Art->ShowTravel || !V.Ice || GetNetMode()==NM_DedicatedServer)
            continue;
        {
            const float Delay = Lag;
            const FVector Base = Point;
            const float Size = V.IceScale * Strength;
            const auto Rotation = FRotationMatrix::MakeFromZX(Floor.ImpactNormal, Axis).ToQuat();
            CircuitDelay(*this, Delay, [this, Base, Size, Rotation, NodeIndex=i] {
                if (!Standing(NodeIndex) || !IsValid(Source) || !Source->CircuitStyle || !Source->CircuitStyle->Ice)
                    return;
                const auto& Style = *Source->CircuitStyle;
                auto* Ice = NewObject<UNiagaraComponent>(this);
                IceCrowns[NodeIndex] = Ice;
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
    if (GetNetMode()==NM_DedicatedServer) return;
    CircuitDelay(*this, V.GrowthDelay + .28f, [this] { FlashCircuit(true); });
    FTimerHandle Sustain;
    GetWorldTimerManager().SetTimer(Sustain, FTimerDelegate::CreateWeakLambda(this, [this] {
        FlashCircuit(false);
    }), FMath::Max(.12f, V.IdlePeriod), true);
}

void AWeaveForm::FlashCircuit(bool Pulse)
{
    if (GetNetMode()==NM_DedicatedServer || !IsValid(Source) || !Source->CircuitStyle || CircuitFeet.IsEmpty())
        return;
    const auto& V = *Source->CircuitStyle;
    const float Now = Source->Now();
    if (!V.Channel || Now < SuppressedUntil || Now >= Expires || Now-CircuitFlashTime < (Pulse ? .085f : .29f))
        return;
    if (Pulse)
        CircuitFlashTime = Now;
    const float Width = Pulse ? V.PulseWidth : V.IdleWidth;
    if (Width <= 0)
        return;
    const FVector Z = FVector::UpVector;
    const FVector Core = GetActorLocation() + Z*14.;
    auto Arc = [this, Width, Pulse](FVector A, FVector B, float Weight) {
        if (!IsValid(Source) || Source->Now()<SuppressedUntil || !Source->CircuitStyle || !Source->CircuitStyle->Channel)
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
        if (Powered(Core+Axis*Radius)) Arc(Core + Axis*Radius*.96, Core, .85f);
        if (Powered(Core-Axis*Radius)) Arc(Core - Axis*Radius*.96, Core, .85f);
        for (int i = 0; i < N; ++i)
            if (Standing(i) && Standing((i+1)%N) && V.RimWidth > 0 && (i + CircuitStep) % 3 == 0)
                Arc(CircuitTips[i], CircuitTips[(i+1)%N], V.RimWidth/Width);
        ++CircuitStep;
        return;
    }
    for (int i = 0; i < N; ++i)
    {
        if (!Standing(i)) continue;
        const FVector Tip = CircuitTips[i];
        const FVector Other = CircuitTips[(i+1)%N];
        const float Lag = .023f*FMath::Min(i,N-i);
        CircuitDelay(*this, Lag, [this, i, Arc, Base = CircuitFeet[i], Tip] { if (Standing(i)) Arc(Base, Tip, .74f); });
        if (V.RimWidth > 0)
            CircuitDelay(*this, Lag+.044f, [this, i, N, Arc, Tip, Other, Scale = V.RimWidth/Width] { if (Standing(i) && Standing((i+1)%N)) Arc(Tip, Other, Scale); });
        if (i % 3 == 0)
            CircuitDelay(*this, .155f, [this, i, Arc, Tip, Core] { if (Standing(i)) Arc(Tip, Core, .89f); });
    }
    if (Source->Rival && FVector::Dist2D(Source->Rival->GetActorLocation(), Core) <= Radius && Pulse)
    {
        const FVector End = Source->Rival->GetActorLocation();
        const FVector Delta = End - Core;
        if (FMath::Min(FMath::Abs(Delta.X), FMath::Abs(Delta.Y)) <= Source->Rules.CircuitWidth)
            CircuitDelay(*this, .149f, [this, Arc, Core, End] { if (Powered(End)) Arc(Core, End, 1.22f); });
    }
}

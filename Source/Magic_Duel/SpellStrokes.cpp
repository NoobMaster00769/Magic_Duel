#include "ArcaneWeaving.h"
#include "OrbitArsenalVfx.h"
#include "ArcBoltLightning.h"
#include "MageCharacter.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "MageSpellVfx.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
const FName WindLife(TEXT("WindLife"));
const FName FreezeFront(TEXT("FreezeFront"));
const FName BurnCoverage(TEXT("BurnCoverage"));
}

void UArcaneWeaving::MotionInk_Implementation(ETechnique Spell)
{
    if (Spell == ETechnique::FlashPropulsion && Mage() && GetNetMode() != NM_DedicatedServer)
    {
        // Use actual displacement so an interrupted dash never leaves a bolt through a wall.
        const FVector Start = Mage()->GetActorLocation();
        for (int32 Step = 1; Step <= 3; ++Step)
        {
            FTimerHandle Sample;
            GetWorld()->GetTimerManager().SetTimer(Sample, FTimerDelegate::CreateWeakLambda(this, [this, Start, Step, Spell] {
                const auto* Style = Art(Spell);
                if (!Mage() || !Style || !Style->Look || !Style->ShowTravel ||
                    Phase == EWeavePhase::Countdown || Phase == EWeavePhase::Finished)
                    return;
                const FVector Head = Mage()->GetActorLocation();
                const FVector Delta = Head - Start;
                if (Delta.SizeSquared() < 225. || Delta.Size() > Def(Spell).SpeedOrRange * Def(Spell).Duration + 100.)
                    return;
                const FVector Kick = Mage()->GetActorRightVector() * (Step == 2 ? 23. : -19.);
                const FVector Tail = Head - Delta.GetClampedToMaxSize(Style->Look->LineSpacing);
                ArcBoltLightning::Pulse(*Mage(), Style->Look->Field, Tail + Kick - FVector(0,0,43),
                                        Head - Kick, Step == 2 ? 1.f : .68f, Style->BurstWindow * .31f);
            }), Def(Spell).Duration * Step * .30f, false);
        }
    }
    if ((Spell == ETechnique::ImpactDrive || Spell == ETechnique::Ascension) && WarmWind &&
        GetNetMode() != NM_DedicatedServer)
    {
        if (const auto* Style = Art(Spell); Style && Style->ShowTravel)
            if (auto* Wake = UNiagaraFunctionLibrary::SpawnSystemAttached(WarmWind, Mage()->GetMesh(), NAME_None,
                FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true, true,
                ENCPoolMethod::None, false))
            {
                Wake->SetRelativeScale3D(FVector(Style->TravelScale));
                Wake->AdvanceSimulation(4, 1.f / 60.f);
                FTimerHandle End;
                GetWorld()->GetTimerManager().SetTimer(End,
                    FTimerDelegate::CreateWeakLambda(Wake, [Wake]() { Wake->Deactivate(); }), Style->BurstWindow, false);
            }
    }
    DrawStrokes(Spell, EInkMoment::Motion, Mage()->GetActorLocation());
}

void UArcaneWeaving::DrawStrokes(ETechnique Spell, EInkMoment Moment, FVector Site, AWeaveForm *Form)
{
    const auto *CueArt = Art(Spell);
    if (!CueArt || !CueArt->UseStrokes || GetNetMode() == NM_DedicatedServer)
        return;
    const auto &T = Def(Spell);
    FVector Anchor = Site;
    FQuat Frame = FQuat::Identity;
    double BeamLength = 0;
    if (Moment == EInkMoment::Beam)
    {
        FVector Hand = Mage()->GetActorLocation();
        if (T.Look)
            Mage()->GetCastingHandOrigin(*T.Look, (Site - Hand).GetSafeNormal(), Hand);
        Frame = (Site - Hand).Rotation().Quaternion();
        BeamLength = FVector::Distance(Site, Hand);
        Anchor = (Hand + Site) * .5;
    }
    if (Form)
        Anchor = FVector::ZeroVector;
    for (const auto &S : CueArt->Strokes)
    {
        if (S.Moment != Moment || !S.Mesh || !S.Surface || S.Seconds <= 0)
            continue;
        const FVector Extent = (S.Mesh->GetBounds().BoxExtent * 2).ComponentMax(FVector(.01));
        for (int32 i = 0; i < FMath::Clamp(S.Copies, 1, 16) && Playing.Num() < 128; ++i)
        {
            // Opt in per material. Keep heat attached while the form lives, then cool in place.
            float Coverage = 0;
            const bool Burn = S.Surface->GetScalarParameterValue(FHashedMaterialParameterInfo(BurnCoverage), Coverage);
            auto *C = NewObject<UStaticMeshComponent>(Form && !Burn ? static_cast<AActor *>(Form) : Mage());
            C->SetMobility(EComponentMobility::Movable);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);
            C->SetCanEverAffectNavigation(false);
            C->SetCastShadow(false);
            C->SetVisibleInRayTracing(false);
            C->SetStaticMesh(S.Mesh);
            for (int32 j = 0; j < C->GetNumMaterials(); ++j)
                C->SetMaterial(j, S.Surface);
            if ((Spell == ETechnique::Encroach || Spell == ETechnique::FrostNova) &&
                S.Surface->GetScalarParameterValue(FHashedMaterialParameterInfo(FreezeFront), Coverage))
            {
                C->CreateDynamicMaterialInstance(0, S.Surface);
                C->ComponentTags.Add(FreezeFront);
            }
            else if (S.Surface->GetScalarParameterValue(FHashedMaterialParameterInfo(WindLife), Coverage))
            {
                C->CreateDynamicMaterialInstance(0, S.Surface);
                C->ComponentTags.Add(WindLife);
                C->SetBoundsScale(2.5f);
            }
            else if (Burn)
            {
                C->CreateDynamicMaterialInstance(0, S.Surface);
                if (Form)
                    C->ComponentTags.Add(BurnCoverage);
            }
            C->SetVisibility(false);
            if (Form)
                C->SetupAttachment(Form->GetRootComponent());
            else if (Moment == EInkMoment::Motion)
                C->SetupAttachment(Mage()->GetRootComponent());
            C->RegisterComponent();
            auto &P = Playing.AddDefaulted_GetRef();
            P.Part = C;
            P.Style = S;
            P.Origin = Anchor;
            P.Frame = Frame;
            P.Spell = Spell;
            P.Style.Bearing += i * S.Sweep / FMath::Max(1, S.Copies);
            if (Moment == EInkMoment::Beam)
                P.Style.Size.X = BeamLength;
            if (S.MatchRadius)
            {
                P.Style.From *= T.Radius;
                P.Style.To *= T.Radius;
                P.Style.Size.X *= T.Radius;
                P.Style.Size.Y *= T.Radius;
            }
            if (Form && Moment == EInkMoment::Orbit)
            {
                if (ArsenalStyle && Spell == ETechnique::OrbitArsenal)
                    P.Style.Delay += Form->Index * ArsenalStyle->EmergeDelay;
                else
                    P.Style.Tilt.Pitch -= Form->Index * 9;
                P.Style.Size *= 1. - .065 * (Form->Index % 3);
            }
            if (S.Scatter > 0)
            {
                FRandomStream Seed(271 * int32(Spell) + 53 * i + int32(S.Bearing));
                const float Spread = FMath::Clamp(S.Scatter, 0.f, .65f);
                P.Style.Bearing += Seed.FRandRange(-18.f, 18.f) * Spread;
                P.Style.Size *= 1 + Seed.FRandRange(-Spread, Spread);
                P.Style.Spin *= 1 + Seed.FRandRange(-Spread, Spread);
                P.Style.Tilt.Roll += Seed.FRandRange(-45.f, 45.f) * Spread;
                P.Style.Revolution *= 1 + Seed.FRandRange(-Spread, Spread);
            }
            P.Fit = P.Style.Size / Extent;
            if (Extent.Z < .1)
                P.Fit.Z = 1;
            P.Birth = (Form ? Form->Birth : Now()) + P.Style.Delay + i * S.Stagger;
        }
    }
}
void UArcaneWeaving::UpdateStrokes(bool Clear)
{
    if (Playing.IsEmpty())
        return;
    const float Time = Now();
    for (int32 i = Playing.Num() - 1; i >= 0; --i)
    {
        auto &P = Playing[i];
        auto &S = P.Style;
        auto *C = P.Part.Get();
        const float Age = Time - P.Birth;
        const bool Stopped =
            S.Moment == EInkMoment::Motion && ((P.Spell == ETechnique::Stormflight && Flight <= Time) ||
                                               (P.Spell == ETechnique::Overcharge && Charge <= Time));
        if (!C || Clear || Stopped || Age >= S.Seconds)
        {
            if (C)
                C->DestroyComponent();
            Playing.RemoveAtSwap(i, 1, EAllowShrinking::No);
            continue;
        }
        if (Age < 0)
            continue;
        const float Linear = Age / S.Seconds;
        const float T = FMath::Lerp(Linear, 1.f - FMath::Cube(1.f - Linear), S.Snap);
        float Weight = FMath::SmoothStep(0.f, FMath::Max(.001f, S.Rise), Age) *
                       FMath::SmoothStep(0.f, FMath::Max(.001f, S.Fall), S.Seconds - Age);
        if (C->ComponentHasTag(FreezeFront))
        {
            if (auto* Ice = Cast<UMaterialInstanceDynamic>(C->GetMaterial(0)))
            {
                const float Front = P.Spell == ETechnique::Encroach ? FMath::Clamp(2.f * Linear, .18f, 1.f)
                                                                   : FMath::Min(1.f, Age / FMath::Max(.001f, S.Rise));
                Ice->SetScalarParameterValue(FreezeFront, Front);
                Ice->SetScalarParameterValue(TEXT("Thaw"), FMath::SmoothStep(0.f, FMath::Max(.001f, S.Fall), S.Seconds - Age));
                Weight = 1.f;
            }
        }
        else if (auto* Heat = Cast<UMaterialInstanceDynamic>(C->GetMaterial(0)); Heat && Heat != S.Surface.Get())
        {
            const bool Detached = C->ComponentHasTag(BurnCoverage) && !C->GetAttachParent();
            if (Detached && S.Seconds - Age > S.Fall)
                S.Seconds = Age + S.Fall;
            Heat->SetScalarParameterValue(BurnCoverage, Weight);
            if (Detached)
                continue;
            Weight = 1.f;
        }
        if (S.Pulse > 0)
            Weight *= 1 + .09f * FMath::Sin(Age * S.Pulse * 2 * PI);
        FVector Scale = P.Fit * FMath::Lerp(FVector::OneVector, S.EndScale, T) * FMath::Max(.001f, Weight);
        const bool Ride = S.Moment == EInkMoment::Motion;
        FVector O = Ride ? Mage()->GetActorLocation() : P.Origin;
        FQuat Basis = Ride ? Mage()->GetActorQuat() : P.Frame;
        if (Ride && (P.Spell == ETechnique::FlashPropulsion || P.Spell == ETechnique::CometRush ||
                     P.Spell == ETechnique::ImpactDrive))
        {
            if (!Mage()->HasAuthority())
                Basis = Mage()->GetActorQuat();
            else if (!Direction.IsNearlyZero())
                Basis = Direction.Rotation().Quaternion();
        }
        if (Ride && P.Spell == ETechnique::Stormflight)
        {
            const FVector Velocity = Mage()->GetVelocity();
            const FVector Lean = Velocity.GetClampedToMaxSize2D(900.f) * .00042;
            Basis = FQuat::FindBetweenNormals(FVector::UpVector, FVector(Lean.X, Lean.Y, 1).GetSafeNormal());
        }
        // Bank the shard along the actual tangent, including on simulated proxies.
        // The visual lift never moves the authoritative release point.
        if (S.Moment == EInkMoment::Orbit && P.Spell == ETechnique::OrbitArsenal && ArsenalStyle)
        {
            const FVector Radial = (C->GetOwner()->GetActorLocation()-Mage()->GetActorLocation()).GetSafeNormal2D();
            const float Sweep = FMath::SmoothStep(0.f,.21f,Age);
            const float Height = Radial.Y*.8f + Radial.X*.6f;
            Basis = FRotator(ArsenalStyle->BankDegrees*Height - 46.f*(1.f-Sweep),
                Radial.Rotation().Yaw + (Rules.OrbitDegreesPerSecond >= 0 ? 90. : -90.),0).Quaternion();
            const FVector Lift = FVector::UpVector*(Height*ArsenalStyle->Lift - 60.f*(1.f-Sweep));
            O += Lift;
        }
        const FQuat Axis = Basis * FRotator(0, S.Bearing + S.Revolution * Age, 0).Quaternion();
        if (C->ComponentHasTag(WindLife))
        {
            if (auto* Gust = Cast<UMaterialInstanceDynamic>(C->GetMaterial(0)))
            {
                Gust->SetScalarParameterValue(WindLife, Linear);
                Gust->SetScalarParameterValue(TEXT("WindAngle"), Axis.Rotator().Yaw * PI / 180.f);
                Gust->SetScalarParameterValue(TEXT("WindFade"), Weight);
            }
            Scale = P.Fit;
        }
        const FQuat R = Axis * (S.Tilt + S.Spin * Age).Quaternion();
        FVector Path = FMath::Lerp(S.From, S.To, T);
        // Ballistic splinters rise quickly and fall away from the fracture.
        if ((P.Spell == ETechnique::Shatter || P.Spell == ETechnique::IceLance || P.Spell == ETechnique::FrostNova) &&
            S.Moment == EInkMoment::Burst && S.Copies > 1)
            Path.Z += .5f * 980.f * S.Seconds * S.Seconds * Linear * (1.f - Linear);
        if (S.Moment == EInkMoment::Trail && (P.Spell == ETechnique::Shatter || P.Spell == ETechnique::IceLance ||
            P.Spell == ETechnique::FrostNova || P.Spell == ETechnique::Encroach))
            Path.Z += .5f * 980.f * S.Seconds * S.Seconds * Linear * (1.f - Linear);
        // Let the detached tops kick outward instead of receding into the floor.
        if (((P.Spell == ETechnique::Encroach && S.Moment == EInkMoment::Body) ||
             (P.Spell == ETechnique::FrostNova && S.Moment == EInkMoment::Burst)) &&
            S.Copies > 1 && S.Size.Z > 100 && S.Fall > 0)
        {
            const float Break = FMath::SmoothStep(0.f, S.Fall, Age - S.Seconds + S.Fall);
            Path += FVector(59., 0., S.Size.Z * .6) * Break;
        }
        if (S.Flutter != 0)
        {
            const double FlutterPhase = Age * 12 + FMath::DegreesToRadians(S.Bearing);
            Path.Y += S.Flutter * FMath::Sin(FlutterPhase);
            Path.Z += S.Flutter * .72 * FMath::Sin(FlutterPhase * 1.61);
        }
        // Fire walls climb from a fixed footprint, then dissipate at full height.
        if ((P.Spell == ETechnique::InfernoField || P.Spell == ETechnique::Eruption) &&
            S.MatchRadius && S.Size.Z > 10 && S.Rise > 0)
        {
            const float Lift = FMath::SmoothStep(0.f, S.Rise, Age);
            Scale.Z *= FMath::Max(.01f, Lift);
            Path.Z *= Lift;
        }
        FVector Center = O + Axis.RotateVector(Path);
        if (Ride && S.VelocityLag > 0)
            Center -= (Mage()->GetVelocity() * S.VelocityLag).GetClampedToMaxSize(85.);
        const FTransform Pose(R, Center - R.RotateVector(C->GetStaticMesh()->GetBounds().Origin * Scale), Scale);
        // Remain attached through the movement step, including root motion and network correction.
        if (Ride)
            C->SetWorldTransform(Pose);
        else
            C->SetRelativeTransform(Pose);
        if (!C->IsVisible())
            C->SetVisibility(true);
    }
}

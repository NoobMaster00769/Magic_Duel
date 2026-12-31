#include "ArcaneWeaving.h"
#include "OrbitArsenalVfx.h"
#include "MageCharacter.h"
#include "MageSpellVfx.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

void UArcaneWeaving::MotionInk_Implementation(ETechnique Spell)
{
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
            auto *C = NewObject<UStaticMeshComponent>(Form ? static_cast<AActor *>(Form) : Mage());
            C->SetMobility(EComponentMobility::Movable);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);
            C->SetCanEverAffectNavigation(false);
            C->SetCastShadow(false);
            C->SetVisibleInRayTracing(false);
            C->SetStaticMesh(S.Mesh);
            for (int32 j = 0; j < C->GetNumMaterials(); ++j)
                C->SetMaterial(j, S.Surface);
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
        if (S.Pulse > 0)
            Weight *= 1 + .09f * FMath::Sin(Age * S.Pulse * 2 * PI);
        const FVector Scale = P.Fit * FMath::Lerp(FVector::OneVector, S.EndScale, T) * FMath::Max(.001f, Weight);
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
        const FQuat R = Axis * (S.Tilt + S.Spin * Age).Quaternion();
        FVector Path = FMath::Lerp(S.From, S.To, T);
        if (S.Flutter != 0)
        {
            const double FlutterPhase = Age * 12 + FMath::DegreesToRadians(S.Bearing);
            Path.Y += S.Flutter * FMath::Sin(FlutterPhase);
            Path.Z += S.Flutter * .72 * FMath::Sin(FlutterPhase * 1.61);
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

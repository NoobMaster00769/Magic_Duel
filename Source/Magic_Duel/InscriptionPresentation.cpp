#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "MageSpellVfx.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "TimerManager.h"

namespace
{
const FTransform HiddenMark(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);

// A smooth partial loop can preview Tempest before the gameplay recognizer closes it.
// Sharp corners and inconsistent turns keep the unbound quill until recognition.
bool IsRoundPreview(const TArray<FIntPoint>& Points)
{
    if (Points.Num() < 9)
        return false;
    double Curvature = 0;
    FVector2D Previous = FVector2D::ZeroVector;
    for (int32 Index = 1; Index <= 6; ++Index)
    {
        const int32 A = (Index - 1) * (Points.Num() - 1) / 6;
        const int32 B = Index * (Points.Num() - 1) / 6;
        const FVector2D Direction = FVector2D(Points[B] - Points[A]).GetSafeNormal();
        if (Direction.IsNearlyZero())
            return false;
        if (Index > 1)
        {
            const double Turn = FMath::Atan2(FVector2D::CrossProduct(Previous, Direction),
                                             FVector2D::DotProduct(Previous, Direction));
            if (FMath::Abs(Turn) > 1.25 || (Curvature != 0 && Turn * Curvature < -.04))
                return false;
            Curvature += Turn;
        }
        Previous = Direction;
    }
    return FMath::Abs(Curvature) > 1.0;
}
}
void UArcaneWeaving::InitInk()
{
    BoltRandom.GenerateNewSeed();
    for (const auto& Entry : FusionLooks)
    {
        const auto& Look = Entry.Value;
        FusionAssets.AddUnique(Look.Skin.LoadSynchronous());
        if (!Look.WindSheets.IsNull())
            FusionAssets.AddUnique(Look.WindSheets.LoadSynchronous());
        for (auto* L : {&Look.First, &Look.Second, &Look.Contact})
        {
            FusionAssets.AddUnique(L->System.LoadSynchronous());
            FusionAssets.AddUnique(L->Material.LoadSynchronous());
        }
    }
    if (!PyreOverflow.IsNull())
        WarmOverflow = PyreOverflow.LoadSynchronous();
    if (!FunnelMaterial.IsNull())
        WarmFunnel = FunnelMaterial.LoadSynchronous();
    if (!WindScatter.IsNull())
        WarmScatter = WindScatter.LoadSynchronous();
    if (!AirRibbons.IsNull())
        WarmWind = AirRibbons.LoadSynchronous();
    if (!FrostRibbons.IsNull())
        WarmRibbons = FrostRibbons.LoadSynchronous();
    auto *M = Mage();
    if (!InkPlane)
        return;
    auto Prepare = [&](UStaticMeshComponent *Comp) {
        Comp->SetMobility(EComponentMobility::Movable);
        Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Comp->SetCanEverAffectNavigation(false);
        Comp->SetCastShadow(false);
        Comp->SetStaticMesh(InkPlane);
        Comp->RegisterComponent();
    };

    for (const auto &It : Rules.Styles)
    {
        if (auto* System = It.Value.SealSystem.LoadSynchronous())
            SealSystems.Add(It.Key, System);
        if (auto *Parent = It.Value.SealMaterial.LoadSynchronous())
            SealMIDs.Add(It.Key, UMaterialInstanceDynamic::Create(Parent, this));
        if (!Artwork || !Artwork->Auras.Contains(It.Key))
            if (auto *Aura = It.Value.Aura.LoadSynchronous())
                WarmAuras.AddUnique(Aura);
    }
    if (Rules.WarningMaterial)
    {
        AimDisc = NewObject<UStaticMeshComponent>(M);
        AimDisc->SetVisibility(false);
        Prepare(AimDisc);
        AimMaterial = AimDisc->CreateDynamicMaterialInstance(0, Rules.WarningMaterial);
    }
    SealFX = NewObject<UNiagaraComponent>(M);
    SealFX->SetAutoActivate(false);
    SealFX->SetAutoDestroy(false);
    SealFX->SetTranslucentSortPriority(2);
    SealFX->ComponentTags.Add(TEXT("InscriptionSeal"));
    SealFX->RegisterComponent();
    Plate = NewObject<UStaticMeshComponent>(M);
    Plate->ComponentTags.Add(TEXT("InscriptionSeal"));
    Plate->SetVisibility(false);
    Plate->SetTranslucentSortPriority(2);
    Prepare(Plate);
    Brush = NewObject<UInstancedStaticMeshComponent>(M);
    Brush->SetTranslucentSortPriority(4);
    Brush->SetVisibleInRayTracing(false);
    Brush->SetVisibility(false);
    Prepare(Brush);
    if (auto *Material = Rules.QuillMaterial.LoadSynchronous())
        BrushInk = Brush->CreateDynamicMaterialInstance(0, Material);
    TArray<FTransform> Pool;
    Pool.Init(HiddenMark, 128);
    Brush->AddInstances(Pool, false, false, false);
}
// Tempest owns ground discharges for as long as its bit is present.
void UArcaneWeaving::UpdateTempest(float Time)
{
    const bool Storm = (AuraMask & 1) != 0;
    for (int32 Index = GroundBolts.Num() - 1; Index >= 0; --Index)
    {
        auto &Bolt = GroundBolts[Index];
        if (!Storm || !Bolt.Component.IsValid() || Time >= Bolt.Expires)
        {
            if (auto *FX = Bolt.Component.Get())
                FX->DestroyComponent();
            GroundBolts.RemoveAtSwap(Index);
        }
    }
    if (!Storm || AuraReleaseStart >= 0.f || !GroundLightning || Time < NextBolt || GroundBolts.Num() >= 4)
        return;

    NextBolt = Time + .15f;
    auto *M = Mage();
    const FVector Base = M->GetActorLocation();
    const auto *Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
    const FRotator View = Camera ? Camera->GetCameraRotation() : M->GetActorRotation();
    const float ViewYaw = View.Yaw;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(TempestGround), false, M);
    Query.AddIgnoredActor(Rival.Get());
    for (int32 Try = 0; Try < 3; ++Try)
    {
        // Keep strikes on the far side of the mage, clear of the shoulder camera.
        // The seal occupies the inner lane on the right of the character.
        const bool SealSide = StrikeSide > 0;
        const float Angle = ViewYaw + StrikeSide * (SealSide ? BoltRandom.FRandRange(60.f, 78.f)
                                                             : BoltRandom.FRandRange(34.f, 66.f));
        const float Radius = FMath::Lerp(float(BoltRadius.X), float(BoltRadius.Y),
                                        SealSide ? BoltRandom.FRandRange(.61f, 1.f) : BoltRandom.FRandRange(0.f, .55f));
        const float Distance = FMath::Max(0.f, Radius);
        const FVector Center = Base + FRotator(0, Angle, 0).Vector() * Distance;
        FHitResult Floor;
        if (!GetWorld()->LineTraceSingleByChannel(Floor, Center + FVector(0,0,60), Center - FVector(0,0,2400),
                                                  ECC_Visibility, Query) || Floor.ImpactNormal.Z < .6)
            continue;
        // Keep the bolt at the sampled point even if the player dashes. Owner cleanup
        // and a short lifetime also bound systems authored with infinite emitter loops.
        auto *Bolt = NewObject<UNiagaraComponent>(M);
        Bolt->SetAutoActivate(false);
        Bolt->SetAsset(GroundLightning);
        if (!bShowDarkImpact)
            Bolt->SetEmitterEnable(TEXT("ImpactFlareDark"), false);
        // NS_StylizedLightning travels down from its origin to local Z = -1000.
        const FVector BoltOrigin = Floor.ImpactPoint + FVector::UpVector * (1000.f * BoltScale);
        Bolt->SetWorldTransform(FTransform(FRotator(0, Angle, 0), BoltOrigin, FVector(BoltScale)));
        Bolt->RegisterComponent();
        Bolt->Activate();
        GroundBolts.Add(FGroundBolt{Bolt, Time + FMath::Clamp(BoltLifetime, .05f, 2.f)});
        StrikeStart = Time;
        StrikeSide *= -1.f;
        FollowStrike = !FollowStrike;
        NextBolt = Time + (FollowStrike ? FMath::Max(.1f, ReturnStrikeDelay)
                                        : FMath::Max(.1f, BoltRandom.FRandRange(BoltInterval.X, BoltInterval.Y)));
        break;
    }
}

void UArcaneWeaving::PaintInk()
{
    if (GetNetMode() == NM_DedicatedServer)
        return;
    auto *M = Mage();
    if (AimMaterial)
    {
        const bool Own = M->IsLocallyControlled() && !Bot;
        const bool Preview = Own && Phase == EWeavePhase::Ready;
        const auto &Technique = Active();
        const bool Ground = Technique.Targeting == ESpellAim::Ground;
        const bool Self = Technique.Form == EWeaveForm::Self;
        bool Show =
            Technique.Radius > 0 && ((Preview && Ground) || (Phase == EWeavePhase::Casting && (Ground || Self)));
        if (Show)
        {
            const FVector Center = Preview ? TargetPoint(Technique)
                                   : Self  ? M->GetActorLocation() - FVector(0, 0, 85)
                                           : Point;
            AimDisc->SetWorldTransform(FTransform(FQuat::Identity, Center, FVector(Technique.Radius / 47.f)));
            AimMaterial->SetVectorParameterValue(TEXT("Fire"), Own ? Rules.FriendlyMark : Rules.EnemyMark);
            AimMaterial->SetScalarParameterValue(
                TEXT("Progress"),
                Preview ? 0.f : FMath::Clamp((Now() - Started) / FMath::Max(.01f, Until - Started), 0.f, 1.f));
        }
        AimDisc->SetVisibility(Show);
    }
    const bool DodgeHold = Phase == EWeavePhase::Dodging && HeldUntil > 0 &&
                           (Now() < HeldUntil || HeldPhase == EWeavePhase::Constructing);
    bool Live = Choosing() || Capturing || DodgeHold;
    // Reuse the artist's full Pyre/Frost stacks during release buildup, even for direct casts.
    // While drawing or holding the inscription the original fusion still owns the aura.
    const int32 CastBase = Phase != EWeavePhase::Casting ? 0 :
        (Current == ETechnique::Supernova || Current == ETechnique::PlasmaLance || Current == ETechnique::MeteorForge || Current == ETechnique::CometRush ||
         Current == ETechnique::SteamVeil) ? 4 :
        (Current == ETechnique::CryoDischarge || Current == ETechnique::FrozenCircuit || Current == ETechnique::OrbitArsenal ||
         Current == ETechnique::GlacialPrison) ? 8 : 0;
    if (!CastBase && !Live && Painted.Points.IsEmpty() && AuraMask == 0 && Charge <= Now())
        return;
    if (Live)
    {
        Painted = (Capturing || PredictHold) ? LocalInk : Ink;
        FadeStart = -1;
    }
    else if (FadeStart < 0)
        FadeStart = Now();
    float Alpha = Live ? 1.f : 1 - FMath::Clamp((Now() - FadeStart) / FMath::Max(.01f, Rules.FadeSeconds), 0.f, 1.f);
    const bool Windup = !Live && Phase == EWeavePhase::Casting;
    const float Focus =
        Windup
            ? FMath::SmoothStep(0.f, FMath::Max(.01f, FMath::Min(Rules.FadeSeconds, Until - Started)), Now() - Started)
            : 0.f;
    if (Windup)
        Alpha = 1 - Focus;
    auto &I = Painted;
    const int CastSchool = Windup ? (CastBase ? CastBase : Active().Schools) : 0;
    const bool BodyCast = CastSchool == 1 || CastSchool == 2 || CastSchool == 4 || CastSchool == 8;
    int Mask = Live ? I.Schools : (BodyCast || FusionLooks.Contains(CastSchool)) ? CastSchool : Charge > Now() ? 1 : 0;
    // Let attached particles finish while the skin recedes. A new stroke can
    // interrupt this tail without reviving the old component.
    const float ReleaseDuration = FMath::Clamp(AuraReleaseSeconds, .05f, .36f);
    if (!Mask && AuraMask)
    {
        if (AuraReleaseStart < 0)
        {
            AuraReleaseStart = Now();
            for (auto Fx : Auras)
                if (IsValid(Fx))
                    Fx->Deactivate();
        }
        if (Now() - AuraReleaseStart < ReleaseDuration)
            Mask = AuraMask;
    }
    else
        AuraReleaseStart = -1.f;
    const float Fade = AuraReleaseStart < 0 ? 1.f :
        1.f - FMath::SmoothStep(0.f, ReleaseDuration, Now() - AuraReleaseStart);
    const auto* Fusion = FusionLooks.Find(Mask);
    if (Fusion && !Fusion->Skin.Get())
        Fusion = nullptr;
    if (AuraMask != Mask)
    {
        CarriedElement = Fusion && (Mask & AuraMask) && FMath::IsPowerOfTwo(uint32(AuraMask)) ? AuraMask : 0;
        for (auto A : Auras)
            if (IsValid(A))
                A->DestroyComponent();
        Auras.Reset();
        FusionParticles.Reset();
        for (auto Layer : FunnelLayers)
            if (IsValid(Layer))
                Layer->DestroyComponent();
        FunnelLayers.Reset();
        auto* Wind = Fusion ? Fusion->WindSheets.Get() : Mask == 2 ? WarmFunnel.Get() : nullptr;
        if (Wind && FunnelMesh)
        {
            // Preserve the authored strip IDs. The old ground plane occupied slot 2.
            for (int32 Index : {0, 1, 3})
            {
                auto *Layer = NewObject<UStaticMeshComponent>(M);
                Layer->SetupAttachment(M->GetRootComponent());
                Layer->SetStaticMesh(FunnelMesh);
                Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Layer->SetGenerateOverlapEvents(false);
                Layer->SetCanEverAffectNavigation(false);
                Layer->SetCastShadow(false);
                Layer->SetVisibleInRayTracing(false);
                const float Height = FunnelHeight * (Index == 1 ? .88f : 1.f);
                const float Radius = FunnelRadius * (Index == 1 ? .83f : 1.f);
                Layer->SetRelativeLocation(FVector(0, 0, Height * .5f + 2.f - M->GetSimpleCollisionHalfHeight()));
                Layer->SetRelativeScale3D(FVector(Radius / 50.f, Radius / 50.f, Height / 100.f));
                Layer->SetBoundsScale(2.f);
                Layer->SetMaterial(0, Wind);
                Layer->RegisterComponent();
                if (auto *Mat = Layer->CreateDynamicMaterialInstance(0))
                {
                    if (Fusion)
                        FusionParticles.Add(Mat);
                    Mat->SetScalarParameterValue(TEXT("Inner"), Index);
                    Mat->SetScalarParameterValue(TEXT("Span"), Radius);
                    Mat->SetScalarParameterValue(TEXT("Rise"), Height);
                    Mat->SetScalarParameterValue(TEXT("GustSeed"), BoltRandom.FRandRange(0.f, 6.28f));
                    Mat->SetScalarParameterValue(TEXT("Birth"), GetWorld()->GetTimeSeconds());
                }
                FunnelLayers.Add(Layer);
            }
        }
        if ((Mask == 2 || (Fusion && (Mask & 2))) && WarmScatter)
        {
            if (auto* Scatter = UNiagaraFunctionLibrary::SpawnSystemAttached(
                    WarmScatter, M->GetRootComponent(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
                    EAttachLocation::KeepRelativeOffset, true, true, ENCPoolMethod::None, false))
                Auras.Add(Scatter);
        }
        auto *Mesh = M->GetMesh();
        if (ChargeOverlay && Mesh->GetOverlayMaterial() == ChargeOverlay)
            Mesh->SetOverlayMaterial(PreviousOverlay);
        PreviousOverlay = nullptr;
        auto *Overlay = Fusion ? Fusion->Skin.Get() : Mask == 1 ? LightningOverlay.Get() : Mask == 2 ? AirOverlay.Get()
                                  : Mask == 4 ? FlameOverlay.Get() : Mask == 8 ? FrostOverlay.Get() : nullptr;
        ChargeOverlay = Overlay ? UMaterialInstanceDynamic::Create(Overlay, this) : nullptr;
        if (ChargeOverlay && Mesh->GetSkeletalMeshAsset())
        {
            if (Mask == 2 || Mask == 8)
                ChargeOverlay->SetScalarParameterValue(TEXT("PatternSeed"), BoltRandom.FRandRange(0.f, 71.f));
            PreviousOverlay = Mesh->GetOverlayMaterial();
            Mesh->SetOverlayMaterial(ChargeOverlay);
        }
        if (Fusion && ChargeOverlay)
        {
            int Side = -1;
            for (auto* L : {&Fusion->First, &Fusion->Second, &Fusion->Contact})
            {
                const int Region = Side++;
                if (!L->System.Get() || !L->Material.Get())
                    continue;
                if (auto* Fx = UNiagaraFunctionLibrary::SpawnSystemAttached(
                        L->System.Get(), Mesh, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
                        EAttachLocation::KeepRelativeOffset, true, false, ENCPoolMethod::None, false))
                {
                    auto* Mat = UMaterialInstanceDynamic::Create(L->Material.Get(), this);
                    Mat->SetScalarParameterValue(TEXT("Region"), Region);
                    FusionParticles.Add(Mat);
                    Fx->SetVariableMaterial(TEXT("User.FusionMaterial"), Mat);
                    Fx->Activate();
                    Auras.Add(Fx);
                }
            }
        }
        AuraMask = Mask;
        SurgeStart = Now();
        if (!(Mask & 1))
        {
            StrikeStart = -10.f;
            FollowStrike = false;
            StrikeSide = -1.f;
            NextBolt = 0;
        }
        LastAura = -10;
    }
    if ((Mask & 1) || !GroundBolts.IsEmpty())
        UpdateTempest(Now());
    if (Fusion && ChargeOverlay)
    {
        const float Rise = FMath::SmoothStep(0.f, FMath::Max(.01f, Fusion->RiseSeconds), Now() - SurgeStart);
        const float Arrival = CarriedElement ? (CarriedElement == (Mask & -Mask) ? -1.f : 2.f) : Fusion->FusionBlend;
        const float StrikePulse = (Mask & 1) ? FlashGain * (1.f - FMath::SmoothStep(0.f, .21f, Now() - StrikeStart)) : 0.f;
        auto Update = [&](UMaterialInstanceDynamic* Mat) {
            Mat->SetVectorParameterValue(TEXT("CenterWS"), FLinearColor(M->GetActorLocation()));
            Mat->SetVectorParameterValue(TEXT("RightWS"), FLinearColor(M->GetActorRightVector()));
            Mat->SetScalarParameterValue(TEXT("ActivationProgress"), (CarriedElement ? .36f + .64f * Rise : Rise) * Fade);
            Mat->SetScalarParameterValue(TEXT("ElementAIntensity"), Fusion->ElementAIntensity * (CarriedElement && CarriedElement != (Mask & -Mask) ? Rise : 1.f));
            Mat->SetScalarParameterValue(TEXT("ElementBIntensity"), Fusion->ElementBIntensity * (CarriedElement && CarriedElement == (Mask & -Mask) ? Rise : 1.f));
            Mat->SetScalarParameterValue(TEXT("BoundaryNoise"), Fusion->BoundaryNoise);
            Mat->SetScalarParameterValue(TEXT("BoundaryWidth"), Fusion->BoundaryWidth);
            Mat->SetScalarParameterValue(TEXT("FusionBlend"), FMath::Lerp(Arrival, Fusion->FusionBlend, Rise));
            Mat->SetScalarParameterValue(TEXT("StrikePulse"), StrikePulse);
            Mat->SetScalarParameterValue(TEXT("TransitionIntensity"),
                Fusion->TransitionIntensity * (Mask == 3 ? 1.f + StrikePulse : 1.f) * (CarriedElement ? Rise : 1.f));
            Mat->SetScalarParameterValue(TEXT("PairId"), Mask);
        };
        Update(ChargeOverlay);
        for (auto Mat : FusionParticles)
            Update(Mat);
    }
    else if (ChargeOverlay)
    {
        const float Progress = FMath::Clamp((Now() - SurgeStart) / FMath::Max(.1f, SurgeSeconds), 0.f, 1.f);
        const float Recoil = Mask == 1 ? 1.f - FMath::SmoothStep(0.f, .16f, Now() - StrikeStart) : 0.f;
        if (Mask == 2)
        {
            ChargeOverlay->SetVectorParameterValue(TEXT("CenterWS"), FLinearColor(M->GetActorLocation()));
            ChargeOverlay->SetVectorParameterValue(TEXT("RightWS"), FLinearColor(M->GetActorRightVector()));
            ChargeOverlay->SetScalarParameterValue(TEXT("ActivationProgress"), Progress);
        }
        ChargeOverlay->SetScalarParameterValue(TEXT("ChargePhase"), Progress);
        ChargeOverlay->SetScalarParameterValue(TEXT("ChargePower"), Mask == 2 ? SurgeStrength * AirIgnition : SurgeStrength);
        const float Flash = Mask == 4
            ? FlameFlicker * (.6f + .24f * FMath::Sin(Now() * 17.f) + .16f * FMath::Sin(Now() * 31.f))
            : Recoil * FlashGain;
        ChargeOverlay->SetScalarParameterValue(TEXT("ReturnFlash"), Flash);
    }
    if (ChargeOverlay)
    {
        const float Age = Now() - SurgeStart;
        const float Attack = FMath::Clamp(Age / FMath::Max(.1f, Fusion ? Fusion->RiseSeconds : SurgeSeconds), 0.f, 1.f);
        ChargeOverlay->SetVectorParameterValue(TEXT("CrestOrigin"), FLinearColor(M->GetActorLocation()));
        ChargeOverlay->SetScalarParameterValue(TEXT("CrestAge"), Attack);
        ChargeOverlay->SetScalarParameterValue(TEXT("CrestGain"), CrestIntensity);
        ChargeOverlay->SetScalarParameterValue(TEXT("CrestFade"), Fade);
        ChargeOverlay->SetScalarParameterValue(TEXT("CrestCarry"), CarriedElement ? 1.f : 0.f);
    }
    for (auto Layer : FunnelLayers)
        if (IsValid(Layer))
            Layer->SetScalarParameterValueOnMaterials(TEXT("CrestFade"), Fade);
    FVector Base = M->GetActorLocation();
    FLinearColor Mixed = FLinearColor::Black;
    if (Mask)
    {
        Auras.RemoveAll([](const auto &A) { return !IsValid(A.Get()) || !A->IsActive(); });
        const bool HasBody = Mask == 2 ? Auras.ContainsByPredicate([this](const auto& Fx) {
            return Fx->GetAsset() == AirBody;
        }) : !Auras.IsEmpty();
        const bool Spawn = AuraReleaseStart < 0 && !HasBody && Now() - LastAura > .35f;
        if (Spawn)
            LastAura = Now();
        int Parts = 0;
        for (int Bit : {1, 2, 4, 8})
            if (Mask & Bit)
            {
                auto *Style = Rules.Styles.Find(Bit);
                if (!Style)
                    continue;
                Mixed += Style->Ink;
                ++Parts;
                if (!Fusion && Spawn && Auras.Num() < 4)
                {
                    auto *BodySystem = Mask == 1 ? BodyLightning.Get() : Mask == 2 ? AirBody.Get() : Mask == 4 ? FlameBody.Get()
                                                  : Mask == 8 ? FrostBody.Get() : nullptr;
                    if (BodySystem && M->GetMesh()->GetSkeletalMeshAsset())
                    {
                        // Niagara's skeletal mesh data interface resolves its attachment parent.
                        if (auto *Body = UNiagaraFunctionLibrary::SpawnSystemAttached(
                                BodySystem, M->GetMesh(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
                                EAttachLocation::KeepRelativeOffset, true, true, ENCPoolMethod::None, false))
                        {
                            // Start the continuous body emitter with particles already in flight.
                            if (ChargeWarmupFrames > 0 && Now() - SurgeStart < .1f)
                                Body->AdvanceSimulation(FMath::Min(ChargeWarmupFrames, 12), 1.f / 60.f);
                            Auras.Add(Body);
                            auto *Wake = Mask == 8 ? WarmRibbons.Get() : Mask == 2 ? WarmWind.Get() : Mask == 4 ? WarmOverflow.Get() : nullptr;
                            if (Wake)
                            {
                                if (auto *Trails = UNiagaraFunctionLibrary::SpawnSystemAttached(
                                        Wake, M->GetMesh(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
                                        EAttachLocation::KeepRelativeOffset, true, true, ENCPoolMethod::None, false))
                                    Auras.Add(Trails);
                            }
                        }
                        continue;
                    }
                    const auto *Pair = Rules.Styles.Find(Mask);
                    bool Override = Pair && !Pair->Aura.IsNull() && Mask != Bit;
                    if (Override && Parts > 1 && (!Artwork || !Artwork->Auras.Contains(Mask)))
                        continue;
                    const auto &S = Override ? *Pair : *Style;
                    const auto *ArtAura = Artwork ? Artwork->Auras.Find(Mask) : nullptr;
                    if (auto *FX = ArtAura ? (Parts == 1 ? ArtAura->First.Get() : ArtAura->Second.Get()) : S.Aura.Get())
                    {
                        auto *A = UNiagaraFunctionLibrary::SpawnSystemAttached(
                            FX, M->GetRootComponent(), NAME_None, FVector(0, 0, -76), FRotator::ZeroRotator,
                            EAttachLocation::KeepRelativeOffset, true, false, ENCPoolMethod::None, false);
                        if (A)
                        {
                            A->SetRelativeScale3D(FVector(ArtAura ? ArtAura->Scale : S.Scale));
                            A->Activate();
                            Auras.Add(A);
                        }
                    }
                }
            }
        Mixed *= 1.f / FMath::Max(1, Parts);
        if (auto *Pair = Rules.Styles.Find(Mask))
            Mixed = Pair->Ink;
    }
    auto HideSeal = [&]() {
        if (SealFX && SealFX->IsActive())
            SealFX->DeactivateImmediate();
        if (Plate)
            Plate->SetVisibility(false);
    };
    if (Alpha <= 0 || I.Points.IsEmpty() || !InkPlane)
    {
        HideSeal();
        if (Brush)
            Brush->SetVisibility(false);
        BrushTail = -1;
        SealMask = 0;
        Painted = {};
        return;
    }
    const float Time = Now();
    const bool NewSeal = SealMask != I.Schools;
    if (NewSeal)
    {
        SealMask = I.Schools;
        SealStart = Time;
    }
    const bool Pair = I.First && I.First != I.Schools;
    const FVector X = FRotationMatrix(I.Facing).GetUnitAxis(EAxis::Y);
    const FVector Y = FRotationMatrix(I.Facing).GetUnitAxis(EAxis::Z);
    const double Span = Rules.PlaneSize;
    FVector O = Base + I.Facing.Vector() * Rules.PlaneDistance + X * Rules.PlaneSide + FVector(0, 0, Rules.PlaneHeight);
    if (Windup && Active().Look)
    {
        FVector Palm = O;
        if (M->GetCastingHandOrigin(*Active().Look, I.Facing.Vector(), Palm))
            O = FMath::Lerp(O, Palm, double(Focus));
    }
    auto *Style = Rules.Styles.Find(SealMask);
    auto *MID = SealMIDs.FindRef(SealMask).Get();
    if (Style && MID && Rules.Engrave)
    {
        if (NewSeal && Pair)
            MID->SetScalarParameterValue(TEXT("ReverseOrder"), I.First > (I.Schools ^ I.First) ? 1.f : 0.f);
        float T = FMath::Clamp(
            (Time - SealStart) / FMath::Max(.01f, Pair ? Style->MergeSeconds : Rules.SealBloomSeconds), 0.f, 1.f);
        float Pulse = FMath::Square(1 - T);
        float Kick = FMath::Sin(T * PI) * Style->BloomKick;
        if (ChargeOverlay)
        {
            const float Age = Time - SurgeStart;
            const float Snap = FMath::SmoothStep(.035f, .115f, Age);
            Kick += SealRebound * (2.f * Snap - 1.f) * (1.f - FMath::SmoothStep(.115f, .29f, Age));
        }
        // Compress before the final registration, then let the rings recoil.
        Kick += Style->BloomKick * (.74f * FMath::Exp(-FMath::Square((T - .78f) * 10.f))
                                   - .46f * FMath::Exp(-FMath::Square((T - .59f) * 11.f)));
        double Size = Span * .01 * (1 - .8 * Focus) * Rules.SealSize * (1 - .28 * Pulse + Kick + .10 * (1 - Alpha));
        const FQuat Face = FQuat(I.Facing.Vector(), FMath::DegreesToRadians(Style->EntryDegrees * (Pulse - Focus))) *
                           FRotationMatrix::MakeFromXY(-X, -Y).ToQuat();
        Size *= Style->SealScale;
        MID->SetScalarParameterValue(TEXT("Merge"), T);
        MID->SetScalarParameterValue(TEXT("Visibility"), Alpha);
        MID->SetScalarParameterValue(TEXT("Ignition"), Pulse + Kick * (Pair ? Rules.LinkStrength : 1.f));
        MID->SetScalarParameterValue(TEXT("Etch"), Rules.EtchWeight);
        MID->SetScalarParameterValue(TEXT("Runes"), Rules.RuneCount / 36.f);
        MID->SetScalarParameterValue(TEXT("Motion"), Rules.RingSpeed / .32f);
        MID->SetScalarParameterValue(TEXT("Brightness"),
                                     Rules.Glow * .185f * (1 + FMath::Sin(PI * Focus) * Style->BloomKick * 7));
        if (auto* System = SealSystems.FindRef(SealMask).Get())
        {
            // The original Circle mesh is a 100 cm plane at 2.5x scale.
            Plate->SetVisibility(false);
            SealFX->SetWorldTransform(FTransform(Face, O, FVector(Size / 2.5)));
            if (SealFX->GetAsset() != System || !SealFX->IsActive())
            {
                SealFX->DeactivateImmediate();
                SealFX->SetAsset(System);
                SealFX->SetVariableMaterial(TEXT("User.SealFace"), MID);
                SealFX->Activate(true);
            }
        }
        else
        {
            if (SealFX->IsActive())
                SealFX->DeactivateImmediate();
            Plate->SetWorldTransform(FTransform(Face, O, FVector(Size, Size, 1)));
            if (Plate->GetMaterial(0) != MID)
                Plate->SetMaterial(0, MID);
            Plate->SetVisibility(true);
        }
    }
    else
        HideSeal();
    using V = FVector2D;
    Brush->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXY(X, Y).ToQuat(), O));
    auto Map = [&](V P) { return FVector(P.X * Span, P.Y * Span, 0); };
    int Keep = 0;
    if (!BrushInk)
        return;
    const bool ElectricQuill = SealMask == 1 || (!SealMask && Live && IsRoundPreview(I.Points));
    BrushInk->SetVectorParameterValue(
        TEXT("Tint"), SealMask == 2 ? AirInk : ElectricQuill ? Rules.Styles.FindRef(1).Ink
                                    : I.Schools ? FLinearColor::LerpUsingHSV(Rules.UnboundInk, Mixed, .26f)
                                                : Rules.UnboundInk);
    BrushInk->SetScalarParameterValue(TEXT("ElectricFlow"), ElectricQuill ? TempestQuillFlow : 0.f);
    BrushInk->SetScalarParameterValue(TEXT("Visibility"), Alpha);
    TArray<FTransform, TInlineAllocator<4>> Marks;
    auto StrokeSegment = [&](V A, V B, double Width) {
        FVector Start = Map(A), End = Map(B);
        FVector D = End - Start;
        if (D.SizeSquared() < .001 || Width < .025)
            return;
        auto Rot = FRotationMatrix::MakeFromXZ(D, FVector::UpVector).ToQuat();
        Marks.Emplace(Rot, (Start + End) * .5,
                      FVector((D.Size() * 1.12 + Width * 1.1) / 100, Width * Rules.Thickness * .057, 1));
    };
    // Preserve the actual stroke curvature. Never replace a gesture with a direction icon.
    int Tail = Rules.Engrave ? I.Tail : 0;
    int Last = I.Points.Num() - 1;
    const bool Finish = Tail && I.Finish != EFinish::None && Phase != EWeavePhase::Drawing;
    if (Live && !Finish && BrushTail == Tail && BrushSerial == I.Serial && Last >= Tail + CachedSegments &&
        I.Points[Tail + CachedSegments] == BrushLast)
        Keep = CachedSegments;
    CachedSegments = 0;
    BrushTail = Finish ? -1 : Tail;
    BrushSerial = I.Serial;
    BrushLast = I.Points.Last();
    if (Last > Tail)
    {
        V Anchor(I.Points[Tail]);
        double Extent = 1;
        if (Finish)
            for (int k = Tail + 1; k <= Last; k++)
                Extent = FMath::Max(Extent, (V(I.Points[k]) - Anchor).Size());
        // While drawing, never turn the first edge of a possible second loop into a flick.

        if (Finish && SwishSerial != I.Serial)
        {
            SwishSerial = I.Serial;
            SwishStart = Time;
        }
        double Age01 = Finish ? FMath::Clamp((Time - SwishStart) / FMath::Max(.12f, Rules.SwishLifetime), 0.f, 1.f) : 0;
        double Head = FMath::Min(1., .3 + Age01 * 4.);
        double Erase = FMath::Clamp((Age01 - .28) / .72, 0., 1.);
        double Gain =
            Finish ? FMath::Clamp(1.06 / Extent, .00001, .055) : .78 / FMath::Max(double(Rules.DrawSpan), 20.);
        V Offset = Tail ? V(.23, 0) : V::ZeroVector;
        if (Finish)
        {
            V Axis = (V(I.Points.Last()) - Anchor).GetSafeNormal();
            Offset = V(0, Pair ? -.18 : -.12) - Axis * (Extent * Gain * .42);
        }
        int Segments = Finish ? FMath::Clamp(Last - Tail, 20, 48) : Last - Tail;
        auto Swish = [&](double U) {
            double F = U * (Last - Tail);
            int K = FMath::Min(FMath::FloorToInt(F) + Tail, Last - 1);
            V P = FMath::Lerp(V(I.Points[K]), V(I.Points[K + 1]), F - (K - Tail)) - Anchor;
            V Axis = (V(I.Points.Last()) - Anchor).GetSafeNormal();
            double Bend = Rules.SwishBend * (FMath::Sin(U * PI * 1.42 - .3) + .5 * U);
            return Offset + P * Gain + V(-Axis.Y, Axis.X) * (Finish ? Bend : 0.);
        };
        if (!Finish)
        {
            auto Position = [&](int Index) { return Offset + (V(I.Points[Tail + Index]) - Anchor) * Gain; };
            for (int k = Keep; k < Segments; ++k)
            {
                const double Left = Live ? 1. : FMath::Clamp(Alpha * Segments - k, 0., 1.);
                StrokeSegment(Position(k), FMath::Lerp(Position(k), Position(k + 1), Left), .8 * Left);
            }
            if (Live)
                CachedSegments = FMath::Min(Keep + Marks.Num(), Brush->GetInstanceCount());
            if (Artwork && Live && Artwork->PenFlare > 0)
            {
                const V Tip = Position(Segments);
                const double Flare = .012 * Artwork->PenFlare;
                for (int k = 0; k < 2; ++k)
                {
                    double A = Time * 3 + k * PI * .5;
                    V Ray = V(FMath::Cos(A), FMath::Sin(A)) * Flare;
                    StrokeSegment(Tip - Ray, Tip + Ray, 1.55 * Artwork->PenFlare);
                }
            }
        }
        else
            for (int k = 0; k < Segments; k++)
            {
                double U = (k + .5) / Segments;
                if (U < Erase || U > Head)
                    continue;
                double Width = FMath::Sin(PI * U) * (.6 + 2.8 * U) * (1 - Erase);
                {
                    V Drift = V(-.022, .047) * FMath::Sin(PI * U);
                    StrokeSegment(Swish(double(k) / Segments) + Drift, Swish(double(k + 1) / Segments) + Drift,
                                  Width * .21);
                }
                StrokeSegment(Swish(double(k) / Segments), Swish(double(k + 1) / Segments), Width);
            }
    }
    const int Capacity = Brush->GetInstanceCount();
    if (Marks.Num() > Capacity - Keep)
        Marks.SetNum(Capacity - Keep);
    const int Count = Keep + Marks.Num();
    while (Keep + Marks.Num() < BrushCount)
        Marks.Add(HiddenMark);
    if (!Marks.IsEmpty())
        Brush->BatchUpdateInstancesTransforms(Keep, MakeArrayView(Marks), false, false, true);
    BrushCount = Count;
    Brush->SetVisibility(Count > 0);
}

void UArcaneWeaving::Punctuation(UNiagaraSystem *System, FVector Location, float Size, float Life)
{
    if (!System || !Artwork || Artwork->MovementScale <= 0 || GetNetMode() == NM_DedicatedServer)
        return;
    if (auto *FX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
            GetWorld(), System, Location, Mage()->GetActorRotation(), FVector(Size * Artwork->MovementScale)))
    {
        FTimerHandle End;
        GetWorld()->GetTimerManager().SetTimer(
            End, FTimerDelegate::CreateWeakLambda(FX, [FX] { FX->DestroyComponent(); }), Life, false);
    }
}
void UArcaneWeaving::EvadeInk_Implementation()
{
    if (Artwork)
        Punctuation(Artwork->DodgeGlint, Mage()->GetActorLocation(), .28f, .32f);
}
void UArcaneWeaving::MovementInk(float Dt)
{
    if (!Artwork || GetNetMode() == NM_DedicatedServer)
        return;
    auto *M = Mage();
    auto *Move = M->GetCharacterMovement();
    const bool Air = Move->IsFalling() || Move->IsFlying();
    const bool Dash = Phase == EWeavePhase::Dodging;
    FVector Feet = M->GetActorLocation() - FVector(0, 0, 80);
    if (Phase != EWeavePhase::Countdown && Phase != EWeavePhase::Finished)
    {
        if (Dash && !PrevDash)
            Punctuation(Artwork->Evasion, Feet, .14f, .26f);
        if (Air != PrevAir && (Air ? M->GetVelocity().Z > 110 : PreviousVertical < -170))
            Punctuation(Artwork->FootDust, Feet, Air ? .08f : FMath::Clamp(-PreviousVertical * .00024f, .09f, .22f),
                        .35f);
        if (!Air && !Dash && Artwork->StepSpacing > 0 && M->GetVelocity().Size2D() > 225)
        {
            FootDistance += M->GetVelocity().Size2D() * Dt;
            if (FootDistance >= Artwork->StepSpacing)
            {
                FootDistance = 0;
                RightFoot = !RightFoot;
                Punctuation(Artwork->FootDust, Feet + M->GetActorRightVector() * (RightFoot ? 14 : -14), .054f, .18f);
            }
        }
    }
    PreviousVertical = M->GetVelocity().Z;
    PrevAir = Air;
    PrevDash = Dash;
}

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "ArcaneWeaving.h"
#include "SpellWorld.h"
#include "PyreLight.h"
#include "Camera/PlayerCameraManager.h"
#include "ArcBoltLightning.h"
#include "MeteorForgeVfx.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "MageAnimationData.h"
#include "MageCharacter.h"
#include "MageCombatAttributes.h"
#include "MageCombatEffect.h"
#include "MagePlayerState.h"
#include "MageSandbox.h"
#include "MageSpellData.h"
#include "MageSpellVfx.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

using Tech = ETechnique;
using PhaseType = EWeavePhase;
using Cmd = EWeaveCommand;

namespace
{
// Only cosmetic. Each sample is one instance of the artist's event-driven spike cluster.
void FrostFront(UArcaneWeaving& W, const FTechnique& T, FVector Site, float Size, TFunction<void(FVector)> Fracture)
{
    UWorld* World = W.GetWorld();
    if (!World || World->GetNetMode() == NM_DedicatedServer || Size <= 0)
        return;
    const bool Nova = T.Id == Tech::FrostNova;
    const bool Field = T.Id == Tech::Encroach;
    const bool Break = T.Id == Tech::Shatter;
    const int Count = Nova ? 21 : Field ? 20 : Break ? 10 : 3;
    const float Facing = (Site - W.Mage()->GetActorLocation()).Rotation().Yaw;
    const auto* View = UGameplayStatics::GetPlayerCameraManager(World, 0);
    const FVector ToView = View ? (View->GetCameraLocation() - Site).GetSafeNormal2D() : FVector::ZeroVector;
    FRandomStream Rng(193 + int(T.Id));
    for (int i = 0; i < Count; ++i)
    {
        const float Progress = float(i) / (Count - 1);
        const float Side = i % 2 ? 1.f : -1.f;
        float Angle = Facing;
        float Reach = 0, Delay = 0, Height = 1.f;
        if (Nova)
        {
            // An inner snap followed by a wider, staggered crown.
            const bool Outer = i >= 7;
            Angle += (Outer ? (i - 7) * (360.f / 14.f) + 19.f : i * (360.f / 7.f)) + Rng.FRandRange(-8.f,8.f);
            Reach = T.Radius * (Outer ? Rng.FRandRange(.76f,.92f) : Rng.FRandRange(.32f,.47f));
            Delay = .096f * Reach / T.Radius;
            Height = Outer ? Rng.FRandRange(1.22f,1.79f) : .82f;
        }
        else if (Field)
        {
            // Follow the same half-duration spread as the gameplay field.
            Angle += i * 137.508f + Rng.FRandRange(-13.f,13.f);
            Reach = T.Radius * (.12f + .74f * Progress * Progress);
            Delay = Reach <= .18f * T.Radius ? 0.f : T.Duration * .5f * Reach / T.Radius;
            Height = Rng.FRandRange(.65f,1.02f) + Progress * .43f;
        }
        else if (Break)
        {
            // The fracture forks left and right, splitting farther apart at the far end.
            const float Step = (i / 2) * .25f;
            const float Across = Side * (.23f + .53f * Step);
            const float Along = -.52f + Step * .94f;
            Angle += FMath::RadiansToDegrees(FMath::Atan2(Across, Along));
            Reach = T.Radius * FMath::Sqrt(Across * Across + Along * Along);
            Delay = Progress * .073f;
            Height = 1.61f - .78f * Step;
        }
        else
        {
            Reach = (i - 1) * 58.f;
            Height = i == 1 ? 1.65f : .62f;
            Delay = i * .026f;
        }
        const FVector Probe = Site + FRotator(0, Angle, 0).Vector() * Reach;
        FHitResult Floor;
        FCollisionQueryParams Query(NAME_None, false, W.Mage());
        Query.AddIgnoredActor(W.Rival.Get());
        if (!World->LineTraceSingleByObjectType(Floor, Probe + FVector(0,0,45), Probe - FVector(0,0,180),
                                                 FCollisionObjectQueryParams(ECC_WorldStatic), Query) ||
            Floor.ImpactNormal.Z < .55f)
            continue;
        // Preserve the base but trim ice on the near side of the camera.
        if (Nova || Field || Break)
        {
            const float Near = FVector::DotProduct(ToView, (Probe - Site).GetSafeNormal2D());
            Height *= 1.f - (Nova ? .72f : .51f) * FMath::SmoothStep(.59f, .98f, Near);
        }
        const FVector Scale = FVector(1.f, 1.f, Height) * Size * Rng.FRandRange(.86f,1.12f);
        const FVector Place = Floor.ImpactPoint + Floor.ImpactNormal * 2.f;
        const auto Rotation = FRotationMatrix::MakeFromZX(Floor.ImpactNormal, FRotator(0, Angle, 0).Vector()).Rotator();
        auto Bloom = [&W, Place, Rotation, Scale, Id = T.Id, Fracture, Scatter = Rng.FRandRange(.87f,1.1f)]()
        {
            if (W.Phase == PhaseType::Countdown || W.Phase == PhaseType::Finished || !W.Def(Id).Burst)
                return;
            if (auto* Crystals = UNiagaraFunctionLibrary::SpawnSystemAtLocation(&W, W.Def(Id).Burst, Place, Rotation, Scale))
            {
                // Only retime the cosmetic burst. The field radius still follows gameplay time.
                const float Rate = Id == Tech::Shatter ? 2.65f : Id == Tech::FrostNova ? 1.68f :
                                   Id == Tech::IceLance ? 1.85f : 1.16f;
                Crystals->SetCustomTimeDilation(Rate);
                // Skip the empty spawn frames of the event-driven ground emitters.
                if (Id != Tech::IceLance)
                    Crystals->AdvanceSimulation(Id == Tech::Shatter ? 3 : 5, 1.f / 60.f);
                // Break while the spikes are standing, before their authored reverse growth curve.
                const float Hold = W.Art(Id)->BurstWindow * Scatter;
                // Pause near peak growth. Extending the hold must not replay the shrink curve.
                FTimerHandle Peak;
                W.GetWorld()->GetTimerManager().SetTimer(Peak, FTimerDelegate::CreateWeakLambda(Crystals,
                    [Crystals]() { Crystals->SetPaused(true); }), FMath::Min(.84f / Rate, Hold * .85f), false);
                FTimerHandle Cut;
                W.GetWorld()->GetTimerManager().SetTimer(Cut, FTimerDelegate::CreateWeakLambda(&W,
                    [Weak = TWeakObjectPtr<UNiagaraComponent>(Crystals), Place, Fracture]()
                    {
                        if (auto* FX = Weak.Get())
                        {
                            FX->DestroyComponent();
                            Fracture(Place);
                        }
                    }), Hold, false);
            }
        };
        if (Delay <= 0)
            Bloom();
        else
        {
            FTimerHandle Handle;
            World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(&W, Bloom), Delay, false);
        }
    }
}
}

void UArcaneWeaving::Cue_Implementation(Tech Id, FVector Where)
{
    auto &T = Def(Id);
    // Overcharge catches a single sky channel before the sustained body aura takes over.
    if (Id == Tech::Overcharge && Mage() && GetNetMode() != NM_DedicatedServer)
    {
        if (const auto* Style = Art(Id); Style && Style->ShowBurst && Style->Look && Style->Look->Field.System)
        {
            const auto& Channel = Style->Look->Field;
            const FVector Chest = Where + FVector(0, 0, 38);
            const FVector Crown = Chest + FVector::UpVector * Style->Look->LineSpacing * 5.;
            ArcBoltLightning::Pulse(*Mage(), Channel, Crown, Chest, 1.f, Style->BurstWindow * .29f);
            ArcBoltLightning::Pulse(*Mage(), Channel, FMath::Lerp(Crown, Chest, .73f),
                                    Chest + Mage()->GetActorRightVector() * 68., .37f, Style->BurstWindow * .19f);
        }
    }
    if (Id == Tech::ThunderDive)
        DiveImpact(Where);
    if (Id == Tech::PlasmaLance)
        PlasmaImpact(Where);
    if (Id == Tech::Supernova)
        NovaImpact(Where);
    if (Id == Tech::MeteorForge)
        ForgeImpact(Where);
    if (Id == Tech::CometRush)
        CometImpact(Where);
    if (Id == Tech::OrbitArsenal)
        ArsenalImpact(Where);
    if (Id == Tech::CryoDischarge)
        CryoImpact(Where);
    if (Id == Tech::FrozenCircuit && CircuitStyle && GetNetMode() != NM_DedicatedServer)
        for (TActorIterator<AWeaveForm> It(GetWorld()); It; ++It)
            if (It->Id == Id && It->Source == this && It->GetActorLocation().Equals(Where, 2.))
                It->FlashCircuit(true);
    if (Id == Tech::Eruption && GetNetMode() != NM_DedicatedServer)
    {
        // One rising plume. Its wide base is distributed inside the Niagara system.
        PyreLayer(Id, Where);
    }
    else if ((T.Schools & 4) && Id != Tech::InfernoField)
        PyreLayer(Id, Where);
    if (Mage() && (Id == Tech::Fireball || Id == Tech::Eruption || Id == Tech::FlameSurge))
    {
        const bool Vent = Id == Tech::Eruption;
        PyreLight::Glow(*Mage(), nullptr, Where + FVector(0, 0, Vent ? 115 : 55),
                        Vent ? 78.f : (Id == Tech::Fireball ? 118.f : 42.f),
                        Id == Tech::FlameSurge ? 370.f : 500.f, Vent ? .85f : .46f);
    }
    // World-space leaf wakes mark pressure direction even after the caster has moved.
    if ((Id == Tech::Repulse || Id == Tech::Grasp || Id == Tech::Ascension || Id == Tech::ImpactDrive) &&
        Mage() && GetNetMode() != NM_DedicatedServer)
    {
        if (const auto* Style = Art(Id); Style && Style->UseStrokes && Style->ShowTravel)
        {
            const bool Riding = Id == Tech::ImpactDrive || Id == Tech::Ascension;
            auto Sustain = [this, Style](UNiagaraComponent* FX, float Seconds)
            {
                if (!FX)
                    return;
                FX->SetRelativeScale3D(FVector(Style->TravelScale));
                FX->AdvanceSimulation(3, 1.f / 60.f);
                FTimerHandle End;
                GetWorld()->GetTimerManager().SetTimer(End,
                    FTimerDelegate::CreateWeakLambda(FX, [FX]() { FX->Deactivate(); }), Seconds, false);
            };
            if (Style->Travel)
                Sustain(UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Style->Travel, Where),
                        Riding ? .14f : Style->BurstWindow);
            if (WarmWind && !Riding && Id == Tech::Repulse && Where.Equals(Mage()->GetActorLocation(), 100.))
                Sustain(UNiagaraFunctionLibrary::SpawnSystemAttached(WarmWind, Mage()->GetMesh(), NAME_None,
                    FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true, true,
                    ENCPoolMethod::None, false), Style->BurstWindow);
        }
    }
    DrawStrokes(Id, EInkMoment::Burst, Where);
    if (T.Form == EWeaveForm::Ray)
        DrawStrokes(Id, EInkMoment::Beam, Where);
    const auto *CueArt = Art(Id);
    if (T.Burst && (!CueArt || !CueArt->UseStrokes || CueArt->ShowBurst))
    {
        if (Id == Tech::ArcBolt && GetNetMode() != NM_DedicatedServer && CueArt && T.Look &&
            T.Look->Flight.System && T.Look->Flight.System != CueArt->Travel && Mage())
            ArcBoltLightning::Contact(*Mage(), *T.Look, Where + CueArt->BurstOffset, CueArt->BurstWindow);
        if (CueArt && (Id == Tech::IceLance || Id == Tech::FrostNova || Id == Tech::Encroach || Id == Tech::Shatter))
        {
            FrostFront(*this, T, Where + CueArt->BurstOffset, CueArt->BurstScale, [this, Id](FVector Base)
            {
                if (Phase != PhaseType::Countdown && Phase != PhaseType::Finished)
                    DrawStrokes(Id, EInkMoment::Trail, Base);
            });
        }
        else
        {
            FMageNiagaraLook Burst = T.Look ? T.Look->Impact : FMageNiagaraLook{};
            Burst.System = T.Burst;
            Burst.Scale = CueArt ? CueArt->BurstScale : 1;
            MageVfx::SpawnBurst(*GetWorld(), Burst, Where + (CueArt ? CueArt->BurstOffset : FVector::ZeroVector),
                                FRotator::ZeroRotator);
        }
    }
    if (T.Sound)
        UGameplayStatics::PlaySoundAtLocation(this, T.Sound, Where);
}
void UArcaneWeaving::Impact(Tech Id, FVector Center)
{
    const auto &T = Def(Id);
    if (!T.Burst && T.Look)
        Mage()->PlaySpellImpact(*T.Look, Center, FVector::UpVector);
    Cue(Id, Center);
}
void UArcaneWeaving::Shoot(Tech Id, FVector Start, FVector Dir, float Scale)
{
    auto *Bolt = GetWorld()->SpawnActor<AWeaveForm>();
    Bolt->Init(this, Id, EFormKind::Bolt, Start,
               FMath::Min(Rules.ShotLifetime, Def(Id).MaxRange / FMath::Max(1.f, Def(Id).SpeedOrRange)));
    Bolt->Velocity = Dir * Def(Id).SpeedOrRange;
    Bolt->Scale = Scale;
}
void UArcaneWeaving::Field(Tech Id, FVector Where)
{
    auto *F = GetWorld()->SpawnActor<AWeaveForm>();
    F->Init(this, Id,
            Id == Tech::GlacialPrison ? EFormKind::Prison
            : Id == Tech::MeteorForge ? EFormKind::Meteor
                                      : EFormKind::Field,
            Where, Def(Id).Duration);
    F->Goal = Point;
}
// Pick a single field so overlapping hazards never multiply a cast.
AWeaveForm *UArcaneWeaving::FieldAt(FVector Site, Tech Cast) const
{
    if (!Mage() || !Mage()->HasAuthority())
        return nullptr;
    AWeaveForm *Best = nullptr;
    double Distance = TNumericLimits<double>::Max();
    for (TActorIterator<AWeaveForm> It(GetWorld()); It; ++It)
    {
        if (It->Kind != EFormKind::Field || !IsValid(It->Source) || It->Expires <= Now())
            continue;
        const bool Own = It->Source == this;
        const bool Enemy = It->Source->Mage() == Rival.Get();
        const auto FieldId = It->Id;
        const bool Counter = Enemy && ((Cast == Tech::Repulse && Rules.DisperseVeil && FieldId == Tech::SteamVeil) ||
                                       (Cast == Tech::FrostNova && Rules.QuenchInferno && FieldId == Tech::InfernoField));
        const bool Combo = Own && ((Cast == Tech::ChainDischarge && Rules.ConductCircuit && FieldId == Tech::FrozenCircuit) ||
                                    (Cast == Tech::Grasp && Rules.VortexFieldPull > 1.f &&
                                     (FieldId == Tech::InfernoField || FieldId == Tech::Encroach || FieldId == Tech::FrozenCircuit)));
        if (FieldId == Tech::FrozenCircuit && (!It->Powered(Site) || It->SuppressedUntil > Now())) continue;
        if (!Counter && !Combo)
            continue;
        const double D = FVector::Distance(It->GetActorLocation(), Site);
        if (D <= (Counter ? Def(Cast).Radius : It->Radius) && D < Distance)
        {
            Distance = D;
            Best = *It;
        }
    }
    return Best;
}

void UArcaneWeaving::Dispel(Tech Cast, FVector Center)
{
    if (auto *FieldActor = FieldAt(Center, Cast))
    {
        const FVector Site = FieldActor->GetActorLocation();
        FieldActor->Destroy();
        // The flash is cosmetic. It must not apply Steam Veil's vision penalty.
        Cue(Cast == Tech::FrostNova ? Tech::SteamVeil : Tech::Repulse, Site);
    }
}

void UArcaneWeaving::Release()
{
    if (!Mage()->HasAuthority() || Phase != PhaseType::Casting || Now() < Until)
        return;
    auto &T = Active();
    auto Id = Current;
    float Time = Now();
    if (Mana() < T.Cost || Ends[(int)Id] > Time)
    {
        Enter(PhaseType::Neutral);
        return;
    }
    ChangeMana(-T.Cost);
    Ends[(int)Id] = Time + T.Cooldown;
    LastSpend = Time;
    if (Flight > Time)
        --Shots;
    Enter(PhaseType::Recovery, T.Recovery);
    const FVector P = Mage()->GetActorLocation();
    FVector Dir = Aim(), Hand = P + Dir * 55;
    const auto* Library = Impacts ? Impacts.Get() : GetDefault<USpellImpactLibrary>();
    if (const auto* Response = Library->Responses.Find(Id); Response && Response->CastRecoilDegrees > 0)
        Recoil(-Dir.GetSafeNormal2D(), Response->CastRecoilDegrees, Response->RecoverySeconds * .8f, true);
    if (T.Look)
        Mage()->GetCastingHandOrigin(*T.Look, Dir, Hand);
    Mage()->PlaySpellPresentation(FGameplayTag::RequestGameplayTag(T.AnimationTag, false), Dir, T.Look, T.CastAnimation,
                                  T.Recovery);
    if (const auto *Style = Art(Id);
        Style && Style->UseStrokes &&
        Style->Strokes.ContainsByPredicate([](const auto &Layer) { return Layer.Moment == EInkMoment::Motion; }))
        MotionInk(Id);
    float Scale = 1;
    if (Charge > Time && T.Amplifiable)
    {
        Scale = Rules.OverchargeMultiplier;
        Charge = 0;
    }
    if (T.Form == EWeaveForm::Shot)
    {
        FVector AimPoint =
            P + Dir * (Rival && Locked && !Manual ? FMath::Max(100.f, Mage()->GetDistanceTo(Rival)) : 1800.f);
        if (FloatEnd > Time && Rival && !Manual && !HiddenBySteam() && (Id == Tech::IceLance || Id == Tech::ArcBolt))
            AimPoint = Rival->GetActorLocation();
        FVector Shot = (AimPoint - Hand).GetSafeNormal();
        if (FloatEnd > Time && Id == Tech::IceLance)
        {
            for (int i = -1; i <= 1; ++i)
                Shoot(Id, Hand, Shot.RotateAngleAxis(i * 6.f, FVector::UpVector), .55f);
        }
        else
            Shoot(Id, Hand, Shot, Scale);
        return;
    }
    if (T.Form == EWeaveForm::Wave)
    {
        auto *Wave = GetWorld()->SpawnActor<AWeaveForm>();
        Wave->Init(this, Id, EFormKind::Wave, P, T.Duration);
        Wave->Velocity = Dir.GetSafeNormal2D() * T.SpeedOrRange;
        return;
    }
    if (T.Form == EWeaveForm::Dash || Id == Tech::ThunderDive)
    {
        NextForceWake = 0;
        if (Id == Tech::FlashPropulsion) FSpellWorld::Resolve(*this,Id,P);
        if (Art(Id) && Id == Tech::FlashPropulsion)
            Cue(Id, P);
        Direction = Dir.GetSafeNormal2D();
        Origin = P;
        Destination = Point;
        MotionEnd = Time + T.Duration;
        HitDash = false;
        if (Id == Tech::CometRush && Mage()->GetVelocity().Size2D() > Rules.MomentumThreshold)
            Direction *= Rules.RushMultiplier;
        if (Id == Tech::ThunderDive)
        {
            Mage()->GetCharacterMovement()->RemoveRootMotionSource(TEXT("StormLift"));
            Flight = FloatEnd = 0;
            Takeoff = Time;
        }
        Until += T.Duration;
        return;
    }
    switch (Id)
    {
    case Tech::Overcharge:
        Charge = Time + T.Duration;
        break;
    case Tech::Ascension:
        FSpellWorld::Resolve(*this, Id, P);
        if (auto* Victim = Other(); Victim && FSpellWorld::Rules(*this).UpdraftLift > 0 &&
            Mage()->GetDistanceTo(Rival) <= 250 &&
            Victim->ASC() && !Victim->ASC()->HasMatchingGameplayTag(MageTags::DodgeInvulnerable) &&
            Victim->Mage()->GetCharacterMovement()->IsMovingOnGround() &&
            FSpellWorld::Clear(*this, P, Rival->GetActorLocation()))
        {
            auto* Movement = Victim->Mage()->GetCharacterMovement();
            Movement->SetMovementMode(MOVE_Falling);
            Movement->Velocity.Z = FSpellWorld::Rules(*this).UpdraftLift;
            Victim->Recoil((Rival->GetActorLocation()-P).GetSafeNormal2D(),10,.3f,false);
        }
        FloatEnd = Time + T.Duration;
        SetMovement();
        Mage()->GetCharacterMovement()->Velocity.Z = T.SpeedOrRange;
        break;
    case Tech::Stormflight: {
        Flight = Time + T.Duration;
        Shots = Rules.AirShots;
        SetMovement();
        auto *Move = Mage()->GetCharacterMovement();
        Move->Velocity.Z = 0;
        auto Lift = MakeShared<FRootMotionSource_ConstantForce>();
        Lift->InstanceName = TEXT("StormLift");
        Lift->AccumulateMode = ERootMotionAccumulateMode::Additive;
        Lift->Duration = FMath::Clamp(Rules.StormLiftSeconds, .05f, FMath::Max(.05f, T.Duration));
        Lift->Force = FVector::UpVector * Rules.StormLiftHeight / Lift->Duration;
        Move->RemoveRootMotionSource(Lift->InstanceName);
        Move->ApplyRootMotionSource(Lift);
        break;
    }
    case Tech::Repulse:
        Dispel(Id, P);
        FSpellWorld::Resolve(*this, Id, P);
        Strike(T, P);
        break;
    case Tech::Grasp:
    case Tech::Eruption:
        FSpellWorld::Resolve(*this, Id, Point);
        Strike(T, Point);
        Impact(Id, Point);
        return;
    case Tech::FrostNova:
        Dispel(Id, P);
        FSpellWorld::Resolve(*this, Id, P);
        Strike(T, P);
        break;
    case Tech::ChainDischarge:
    case Tech::Shatter: {
        FHitResult Hit;
        FCollisionQueryParams Params(NAME_None, false, Mage());
        FVector End = P + Dir * T.SpeedOrRange;
        const bool Blocked = GetWorld()->SweepSingleByChannel(Hit, P, End, FQuat::Identity, ECC_Visibility,
                                             FCollisionShape::MakeSphere(T.HitRadius), Params);
        if (Id == Tech::Shatter)
        {
            // Orbiting shards can intercept a fracture ray without stopping their owner's shots.
            AWeaveForm* Shard = nullptr;
            double Closest = Blocked ? Hit.Distance : T.SpeedOrRange;
            for (TActorIterator<AWeaveForm> It(GetWorld()); It; ++It)
            {
                if (It->Kind != EFormKind::Orbit || It->Source == this) continue;
                const FVector Gap = It->GetActorLocation()-P;
                const double Along = FVector::DotProduct(Gap,Dir);
                if (Along > 0 && Along < Closest && (Gap-Dir*Along).Size() < T.HitRadius+24)
                {
                    Closest = Along;
                    Shard = *It;
                }
            }
            if (Shard)
            {
                End = Shard->GetActorLocation();
                if (T.Look) Mage()->PlayVisualLine(*T.Look,Hand,End);
                FSpellWorld::Shatter(*Shard,End);
                return;
            }
        }
        if (Blocked)
        {
            End = Hit.ImpactPoint;
            if (Hit.GetActor() == Rival)
                Strike(T, End, Scale, true);
            if (auto *F = Cast<AWeaveForm>(Hit.GetActor()))
            {
                if (Id == Tech::Shatter)
                    Strike(T, F->GetActorLocation());
            }
        }
        if (Hit.bBlockingHit) FSpellWorld::Resolve(*this,Id,End,Hit.GetActor());
        if (T.Look && Id == Tech::ChainDischarge)
            ChainStrike(Hand, End, false, FVector::ZeroVector);
        else if (T.Look)
            Mage()->PlayVisualLine(*T.Look, Hand, End);
        Impact(Id, End);
        return;
    }
    case Tech::InfernoField:
    case Tech::Encroach:
    case Tech::FrozenCircuit:
    case Tech::GlacialPrison:
        if (Id == Tech::GlacialPrison)
            Strike(T, Point);
        Field(Id, Point);
        return;
    case Tech::MeteorForge:
        // Keep the falling body in the sight line and below overhead cover.
        {
            const float Height = Rules.DropHeight * (ForgeStyle ? ForgeStyle->HeightMultiplier : 1.f);
            const float Slope = ForgeStyle ? ForgeStyle->EntrySlope : .22f;
            const FVector Top = Point + FVector::UpVector * Height - Dir.GetSafeNormal2D() * Height * Slope;
            FHitResult Roof;
            FCollisionQueryParams Query(NAME_None, false, Mage());
            Query.AddIgnoredActor(Rival);
            const bool Covered = GetWorld()->LineTraceSingleByChannel(Roof, Point, Top, ECC_WorldStatic, Query);
            FVector Spawn = Covered ? Roof.ImpactPoint - FVector::UpVector * Rules.RockRadius : Top;
            Spawn.Z = FMath::Max(Spawn.Z, Point.Z + Rules.RockRadius);
            Field(Id, Spawn);
        }
        return;
    case Tech::Supernova:
    case Tech::SteamVeil:
        Field(Id, Point);
        return;
    case Tech::ThermalShock:
        Field(Id, Point);
        return;
    case Tech::OrbitArsenal:
        Shards = FMath::Clamp(Rules.OrbitCount, 1, 8);
        OrbitEnd = Time + T.Duration;
        for (int i = 0; i < Shards; ++i)
        {
            auto *F = GetWorld()->SpawnActor<AWeaveForm>();
            F->Index = i;
            F->Init(this, Id, EFormKind::Orbit, P, T.Duration);
        }
        // Summoning is carried by the wind. Reserve the shatter cue for real impacts.
        return;
    default:
        break;
    }
    Impact(Id, P);
}
void UArcaneWeaving::Simulate(float Dt)
{
    auto *Move = Mage()->GetCharacterMovement();
    FVector P = Mage()->GetActorLocation();
    if (Bot && Rival && Phase == PhaseType::Neutral)
    {
        FVector To = (Rival->GetActorLocation() - P).GetSafeNormal2D();
        float D = Mage()->GetDistanceTo(Rival);
        Mage()->AddMovementInput(To * (D > 1250  ? 1
                                       : D < 550 ? -1
                                                 : 0) +
                                     FVector::CrossProduct(To, FVector::UpVector) * FMath::Sin(Now() * 2.f),
                                 1, true);
    }
    if (Flight > Now() || FloatEnd > Now())
        WasAir = true;
    if (WasAir && Move->IsMovingOnGround() && Flight <= Now() && FloatEnd <= Now())
    {
        WasAir = false;
        if (Phase == PhaseType::Neutral)
            Enter(PhaseType::Recovery, Rules.LandingRecovery);
    }
    if (MotionEnd <= 0)
        return;
    const auto &T = Active();
    bool Dive = Current == Tech::ThunderDive;
    bool Finish = Now() >= MotionEnd || Phase != PhaseType::Recovery;
    if (Dive)
    {
        float Alpha = FMath::Clamp((Now() - Takeoff) / FMath::Max(.01f, T.Duration), 0.f, 1.f);
        FVector Delta = FMath::Lerp(Origin, Destination + FVector(0, 0, 90), Alpha) +
                        FVector(0, 0, 4 * Rules.DiveHeight * Alpha * (1 - Alpha)) - P;
        FHitResult Stop;
        Mage()->AddActorWorldOffset(Delta, true, &Stop);
        Finish |= Stop.bBlockingHit && Stop.ImpactNormal.Z < .6;
    }
    else if (!Finish)
    {
        FHitResult Block;
        Mage()->AddActorWorldOffset(Direction * T.SpeedOrRange * FMath::Min(Dt, MotionEnd - Now()), true, &Block);
        Finish = Block.bBlockingHit;
        if (Current == Tech::CometRush && Now() >= NextForceWake)
        {
            NextForceWake = Now()+FSpellWorld::Rules(*this).TrailSpacing/FMath::Max(1.f,T.SpeedOrRange);
            FSpellWorld::Resolve(*this,Current,Mage()->GetActorLocation(),nullptr,true);
        }
        if (!HitDash && Rival && Mage()->GetDistanceTo(Rival) < T.Radius)
        {
            Strike(T, Mage()->GetActorLocation(),
                   Current == Tech::CometRush && Direction.Size() > 1 ? 1 + T.BonusDamage / FMath::Max(1.f, T.Damage)
                                                                      : 1);
            HitDash = true;
            if (Current != Tech::FlameSurge)
                Finish = true;
        }
    }
    if (Finish)
    {
        MotionEnd = 0;
        if (Phase == PhaseType::Recovery)
        {
            if (Dive)
                Strike(T, Mage()->GetActorLocation(),
                       1 + T.BonusDamage *
                               FMath::Clamp(float(Origin.Z - Destination.Z) / FMath::Max(1.f, Rules.DiveHeight), 0.f,
                                            1.f) /
                               FMath::Max(1.f, T.Damage));
            FSpellWorld::Resolve(*this,Current,Mage()->GetActorLocation());
            Impact(Current, Mage()->GetActorLocation());
            Enter(PhaseType::Recovery, T.Recovery);
        }
    }
}
void UArcaneWeaving::ProjectileHit(Tech Id, FVector Where, bool Direct, float Scale)
{
    auto &T = Def(Id);
    Impact(Id, Where);
    if (Direct || Id == Tech::Fireball || Id == Tech::CryoDischarge)
        Strike(T, Where, Direct ? Scale : Scale * .55f, Direct);
}
void UArcaneWeaving::Strike(const FTechnique &T, FVector Center, float Scale, bool Direct)
{
    if (!Mage()->HasAuthority() || !IsValid(Rival) || !ASC())
        return;
    FVector Delta = Rival->GetActorLocation() - Center;
    if (!Direct && (Delta.Size() > T.Radius + 35 ||
        !FSpellWorld::Clear(*this, Center + FVector(0,0,24), Rival->GetActorLocation())))
        return;
    auto *Target = Other();
    if (Target && (Target->Phase == PhaseType::Countdown || Target->Phase == PhaseType::Finished))
        return;
    if (Target && Target->ASC() && Target->ASC()->HasMatchingGameplayTag(MageTags::DodgeInvulnerable) &&
        Now() - Target->LastGlint > .35f)
    {
        Target->LastGlint = Now();
        Target->EvadeInk();
    }
    bool Cold = Target && Target->Chill > Now();
    auto Id = T.Id;
    bool Convert = Cold && T.ConvertsChill;
    if (!MageCombat::DamageActor(*ASC(), Rival, T.Damage * Scale + (Convert ? T.BonusDamage : 0)))
        return;
    if (!Target)
        return;
    if (Convert)
    {
        Target->Chill = Target->Frozen = 0;
        Target->Interrupt(Rules.StaggerTime);
    }
    if (T.ChillSeconds > 0)
    {
        Target->Chill = Now() + T.ChillSeconds;
        if (Id == Tech::Encroach && Cold)
            Target->Frozen = Now() + Rules.FreezeTime;
        if (Id == Tech::FrostNova)
            Target->Interrupt(Rules.StaggerTime);
    }
    ApplySpellImpact(T, *Target, Center, Scale, Convert);
}

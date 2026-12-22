#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "ArcaneWeaving.h"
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

using Tech = ETechnique;
using PhaseType = EWeavePhase;
using Cmd = EWeaveCommand;

void UArcaneWeaving::Cue_Implementation(Tech Id, FVector Where)
{
    auto &T = Def(Id);
    DrawStrokes(Id, EInkMoment::Burst, Where);
    if (T.Form == EWeaveForm::Ray)
        DrawStrokes(Id, EInkMoment::Beam, Where);
    const auto *CueArt = Art(Id);
    if (T.Burst && (!CueArt || !CueArt->UseStrokes || CueArt->ShowBurst))
    {
        FMageNiagaraLook Burst = T.Look ? T.Look->Impact : FMageNiagaraLook{};
        Burst.System = T.Burst;
        Burst.Scale = CueArt ? CueArt->BurstScale : 1;
        MageVfx::SpawnBurst(*GetWorld(), Burst, Where + (CueArt ? CueArt->BurstOffset : FVector::ZeroVector),
                            FRotator::ZeroRotator);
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
        if (Art(Id) && (Id == Tech::FlashPropulsion || Id == Tech::CometRush))
            Cue(Id, P);
        Direction = Dir.GetSafeNormal2D();
        Origin = P;
        Destination = Point;
        MotionEnd = Time + T.Duration;
        NextTrail = Time;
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
        for (TActorIterator<AWeaveForm> F(GetWorld()); F; ++F)
            if (F->Kind == EFormKind::Bolt && F->Source != this && Def(F->Id).Deflectable && !F->Reflected &&
                F->GetDistanceTo(Mage()) < T.Radius)
            {
                F->Reflected = true;
                F->Source = this;
                F->SetOwner(Mage());
                F->Velocity = Dir * F->Velocity.Size();
            }
        Strike(T, P);
        break;
    case Tech::Grasp:
    case Tech::Eruption:
        Strike(T, Point);
        Impact(Id, Point);
        return;
    case Tech::FrostNova:
        Strike(T, P);
        break;
    case Tech::ChainDischarge:
    case Tech::Shatter: {
        FHitResult Hit;
        FCollisionQueryParams Params(NAME_None, false, Mage());
        FVector End = P + Dir * T.SpeedOrRange;
        if (GetWorld()->SweepSingleByChannel(Hit, P, End, FQuat::Identity, ECC_Visibility,
                                             FCollisionShape::MakeSphere(T.HitRadius), Params))
        {
            End = Hit.ImpactPoint;
            if (Hit.GetActor() == Rival)
                Strike(T, End, Scale, true);
            if (auto *F = Cast<AWeaveForm>(Hit.GetActor()))
            {
                if (Id == Tech::Shatter)
                {
                    Strike(T, F->GetActorLocation());
                    F->Destroy();
                }
                else
                {
                    F->Integrity -= T.Damage;
                    if (F->Integrity <= 0)
                        F->Destroy();
                    if (Rival && F->GetDistanceTo(Rival) < T.Radius)
                    {
                        Strike(T, End, Rules.ChainScale * Scale, true);
                        if (T.Look)
                            Mage()->PlayVisualLine(*T.Look, End, Rival->GetActorLocation());
                    }
                }
            }
        }
        if (T.Look)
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
            const FVector Top =
                Point + FVector::UpVector * Rules.DropHeight - Dir.GetSafeNormal2D() * Rules.DropHeight * .22;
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
        break;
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
        Mage()->AddActorWorldOffset(Delta, true);
    }
    else if (!Finish)
    {
        FHitResult Block;
        Mage()->AddActorWorldOffset(Direction * T.SpeedOrRange * FMath::Min(Dt, MotionEnd - Now()), true, &Block);
        Finish = Block.bBlockingHit;
        if (Current == Tech::CometRush && Now() >= NextTrail)
        {
            auto *Trail = GetWorld()->SpawnActor<AWeaveForm>();
            Trail->Init(this, Current, EFormKind::Trail, P, .32f);
            NextTrail = Now() + .08f;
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
            if (!Art(Current) || (Current != Tech::FlashPropulsion && Current != Tech::CometRush))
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
    if (!IsValid(Rival) || !ASC())
        return;
    FVector Delta = Rival->GetActorLocation() - Center;
    if (!Direct && Delta.Size() > T.Radius + 35)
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
    if (T.Force > 0)
    {
        FVector Push = Delta.GetSafeNormal2D();
        if (Id == Tech::Grasp)
            Push = Delta.Size2D() < 100 ? (Mage()->GetActorLocation() - Rival->GetActorLocation()).GetSafeNormal2D()
                                        : -Push;
        Target->Mage()->LaunchCharacter(Push * T.Force + FVector(0, 0, Id == Tech::Eruption ? 420 : 155), true, true);
    }
}

#include "ArcaneWeaving.h"
#include "SpellWorld.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "MageCharacter.h"

using SpellId = ETechnique;

USpellImpactLibrary::USpellImpactLibrary()
{
    auto Set = [this](SpellId Id, float Push, float Duration, float Lift, float Bend, float Recovery,
                      float Kick, float RepeatWindow = .45f, float Repeat = .4f)
    {
        auto& R = Responses.Add(Id);
        R.Push = Push;
        R.PushSeconds = Duration;
        R.Lift = Lift;
        R.BendDegrees = Bend;
        R.RecoverySeconds = Recovery;
        R.CastRecoilDegrees = Kick;
        R.RepeatWindow = RepeatWindow;
        R.RepeatScale = Repeat;
    };
    // Extra speed, slide time, lift speed, hit angle, recovery, cast angle.
    // Heavy techniques already supply their base speed through FTechnique::Force.
    Set(SpellId::ArcBolt,         285, .105f,   0, 11, .20f, 4);
    Set(SpellId::ChainDischarge,  360, .13f,    0, 16, .27f, 6);
    Set(SpellId::Overcharge,        0, 0,       0,  0, .38f, 10);
    Set(SpellId::FlashPropulsion, 460, .15f,    0, 15, .25f, 2);
    Set(SpellId::Repulse,         890, .27f,  225, 22, .43f, 7);
    Set(SpellId::Grasp,             0, .23f,    0, 18, .32f, 5);
    Set(SpellId::Ascension,         0, 0,       0,  0, .32f, 7);
    Set(SpellId::ImpactDrive,       0, .29f,  275, 22, .43f, 2);
    Set(SpellId::Fireball,        535, .21f,  185, 17, .32f, 6);
    Set(SpellId::Eruption,          0, .17f,  520, 24, .51f, 8);
    Set(SpellId::FlameSurge,      525, .25f,    0, 17, .32f, 6);
    Set(SpellId::InfernoField,    125, .09f,    0, 10, .24f, 6, 2, .28f);
    Set(SpellId::IceLance,        380, .12f,    0, 13, .24f, 4);
    Set(SpellId::FrostNova,       525, .21f,  135, 17, .36f, 6);
    Set(SpellId::Encroach,          0, 0,       0, 10, .30f, 5, 2, .35f);
    Set(SpellId::Shatter,         545, .21f,  215, 20, .38f, 7);
    Set(SpellId::Stormflight,       0, 0,       0,  0, .42f, 9);
    Set(SpellId::ThunderDive,       0, .26f,  385, 23, .50f, 3);
    Set(SpellId::PlasmaLance,     770, .23f,  150, 21, .39f, 9);
    Set(SpellId::Supernova,         0, .32f,  440, 27, .58f, 11);
    Set(SpellId::CryoDischarge,   425, .17f,    0, 19, .32f, 7);
    Set(SpellId::FrozenCircuit,    95, .08f,    0, 14, .26f, 7, 2, .42f);
    Set(SpellId::MeteorForge,       0, .22f,  345, 25, .49f, 8);
    Set(SpellId::CometRush,         0, .32f,  260, 24, .45f, 2);
    Set(SpellId::OrbitArsenal,    230, .10f,    0, 11, .20f, 4, .35f, .65f);
    Set(SpellId::GlacialPrison,     0, 0,       0, 18, .36f, 7, 2, .30f);
    Set(SpellId::ThermalShock,    505, .21f,  310, 22, .42f, 8);
    Set(SpellId::SteamVeil,       125, .09f,    0,  8, .28f, 4, 2, .25f);
}

void UArcaneWeaving::ApplySpellImpact(const FTechnique& T, UArcaneWeaving& Victim, FVector Center,
                                     float Power, bool bConvert)
{
    const auto* Library = Impacts ? Impacts.Get() : GetDefault<USpellImpactLibrary>();
    const auto* R = Library->Responses.Find(T.Id);
    if (!R) R = GetDefault<USpellImpactLibrary>()->Responses.Find(T.Id);
    if (!R) return;

    auto* Pawn = Victim.Mage();
    auto* Move = Pawn->GetCharacterMovement();
    const FVector Position = Pawn->GetActorLocation();
    const FVector Offset = Position - Center;
    FVector Axis = (Position - Mage()->GetActorLocation()).GetSafeNormal2D();
    if (Axis.IsNearlyZero()) Axis = Mage()->GetActorForwardVector().GetSafeNormal2D();
    if ((T.Form == EWeaveForm::Ground || T.Id == SpellId::Fireball || T.Id == SpellId::CryoDischarge) && Offset.Size2D() > 45) Axis = Offset.GetSafeNormal2D();
    float Speed = (T.Force + R->Push) * R->ForceScale;
    if (T.Id == SpellId::Grasp)
    {
        Axis = Offset.Size2D() < 100 ? (Mage()->GetActorLocation() - Position).GetSafeNormal2D()
                                    : -Offset.GetSafeNormal2D();
        if (auto* Trap = FieldAt(Center, T.Id))
        {
            const FVector Toward = Trap->GetActorLocation() - Position;
            Axis = Toward.GetSafeNormal2D();
            Speed *= FMath::Clamp(Rules.VortexFieldPull, 1.f, 2.f) * FMath::Min(1.f, float(Toward.Size2D()) / 180.f);
            Speed = FMath::Min(Speed, float(Toward.Size2D()) / FMath::Max(.01f, R->PushSeconds));
            Cue(T.Id, Trap->GetActorLocation());
        }
    }

    const bool Repeat = Victim.LastImpactSpell == T.Id && Now() - Victim.LastImpactAt < R->RepeatWindow;
    Victim.LastImpactAt = Now();
    Victim.LastImpactSpell = T.Id;
    const float Weight = FMath::Clamp(Power * (bConvert ? Library->ChillBreakScale : 1.f), 0.f, 1.45f)
                       * (Repeat ? R->RepeatScale : 1.f);
    if (R->BendDegrees * Weight > 0)
        Victim.Recoil(Axis, FMath::Min(32.f, R->BendDegrees * Weight), R->RecoverySeconds, false);
    if (R->Lift >= 280 && Victim.Floating())
    {
        Victim.Flight = Victim.FloatEnd = 0;
        Move->RemoveRootMotionSource(TEXT("StormLift"));
        Victim.SetMovement();
    }
    if (Victim.Frozen > Now() || Move->MovementMode == MOVE_None) return;

    // One swept lateral drive. Do not overwrite existing jump, flight or dodge velocity.
    if (Speed * Weight > 0 && R->PushSeconds > 0 && !Axis.IsNearlyZero())
    {
        auto Drive = MakeShared<FRootMotionSource_ConstantForce>();
        Drive->InstanceName = TEXT("SpellPush");
        Drive->AccumulateMode = ERootMotionAccumulateMode::Additive;
        Drive->Duration = FMath::Clamp(R->PushSeconds, .01f, .45f);
        Drive->Force = Axis * FMath::Min(Speed * Weight, 1500.f);
        Move->RemoveRootMotionSource(Drive->InstanceName);
        Move->ApplyRootMotionSource(Drive);
        Victim.WallCheckUntil = Now()+Drive->Duration+.14f;
    }
    if (!Repeat && R->Lift * Weight > 0 && Move->IsMovingOnGround() && !Victim.Floating())
    {
        Move->SetMovementMode(MOVE_Falling);
        Move->Velocity.Z = FMath::Min(700.f, R->Lift * Weight);
    }
}

void UArcaneWeaving::Recoil_Implementation(FVector_NetQuantizeNormal RecoilDirection, float Degrees, float Seconds, bool bCaster)
{
    if (bCaster && bReceiving && Now() - ReactionStart < ReactionDuration * .5f) return;
    bReceiving = !bCaster;
    ReactionAxis = Mage()->GetActorQuat().UnrotateVector(RecoilDirection);
    ReactionStart = Now();
    ReactionAngle = Degrees;
    ReactionDuration = FMath::Clamp(Seconds, .10f, .8f);
}

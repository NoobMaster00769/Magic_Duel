#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "ArcaneWeaving.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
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

#include "Components/BoxComponent.h"

AWeaveForm::AWeaveForm()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    bReplicates = true;
    SetReplicateMovement(true);
}
void AWeaveForm::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AWeaveForm, Id);
    DOREPLIFETIME(AWeaveForm, Kind);
    DOREPLIFETIME(AWeaveForm, Radius);
    DOREPLIFETIME(AWeaveForm, Integrity);
}
void AWeaveForm::Init(UArcaneWeaving *W, Tech Spell, EFormKind Type, FVector Location, float Life)
{
    Source = W;
    SetOwner(W->Mage());
    Id = Spell;
    Kind = Type;
    SetActorLocation(Location);
    Start = Location;
    Birth = W->Now();
    Expires = Birth + Life;
    Next = Birth;
    Radius = Kind == EFormKind::Bolt ? W->Def(Id).HitRadius : W->Def(Id).Radius;
    if (Kind == EFormKind::Prison)
        Integrity = W->Rules.PrisonHP;
    if ((Kind == EFormKind::Field && Id != Tech::Supernova && Id != Tech::ThermalShock) || Kind == EFormKind::Prison)
        W->Impact(Id, Location);
}
void AWeaveForm::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!IsValid(GetOwner()))
    {
        if (HasAuthority())
            Destroy();
        return;
    }
    if (!Source)
        Source = GetOwner()->FindComponentByClass<UArcaneWeaving>();
    if (!IsValid(Source))
    {
        if (HasAuthority())
            Destroy();
        return;
    }
    auto &T = Source->Def(Id);
    if (!Shown)
    {
        Shown = true;
        auto *System = T.Travel.Get();
        if (!System && T.Look)
            System = (Kind == EFormKind::Field ? T.Look->Field.System : T.Look->Flight.System).Get();
        if (System && GetNetMode() != NM_DedicatedServer)
            if (auto *FX = UNiagaraFunctionLibrary::SpawnSystemAttached(System, RootComponent, NAME_None,
                                                                        FVector::ZeroVector, FRotator::ZeroRotator,
                                                                        EAttachLocation::KeepRelativeOffset, true))
                if (auto *Art = Source->Art(Id))
                    FX->SetRelativeScale3D(FVector(Art->TravelScale));
        if (Kind == EFormKind::Prison)
        {
            for (int i = 0; i < 8; ++i)
            {
                FRotator Rot(0, i * 45, 0);
                auto *Box = NewObject<UBoxComponent>(this);
                Box->SetupAttachment(RootComponent);
                Box->SetBoxExtent(FVector(12, Radius * .42f, 135));
                Box->SetRelativeLocationAndRotation(Rot.Vector() * Radius + FVector(0, 0, 135), Rot);
                Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                Box->RegisterComponent();
            }
        }
    }
    if (HasAuthority())
        Simulate(Dt);
    if (IsActorBeingDestroyed() || !Source->Rules.DebugShapes)
        return;
    FColor C = (T.Schools & 8)   ? FColor::Cyan
               : (T.Schools & 4) ? FColor::Orange
               : (T.Schools & 2) ? FColor::Purple
                                 : FColor::Yellow;
    if (Kind == EFormKind::Wave)
    {
        auto Side = FVector::CrossProduct(GetActorForwardVector(), FVector::UpVector) * Radius;
        DrawDebugLine(GetWorld(), GetActorLocation() - Side, GetActorLocation() + Side, FColor::Orange, false, -1, 0,
                      12);
    }
    else if (Kind == EFormKind::Prison)
        DrawDebugCylinder(GetWorld(), GetActorLocation(), GetActorLocation() + FVector(0, 0, 270), Radius, 8, C, false,
                          -1, 0, 5);
    else if (Kind == EFormKind::Field)
    {
        if (Id == Tech::Supernova)
            DrawDebugSphere(GetWorld(), GetActorLocation() + FVector(0, 0, 110), 80, 16, C, false, -1, 0, 3);
        if (Id == Tech::FrozenCircuit)
        {
            for (FVector Axis : {FVector::ForwardVector, FVector::RightVector})
            {
                FVector Side = FVector::CrossProduct(Axis, FVector::UpVector) * Source->Rules.CircuitWidth;
                for (float Sign : {-1.f, 1.f})
                {
                    FVector Mid = GetActorLocation() + Side * Sign;
                    DrawDebugLine(GetWorld(), Mid - Axis * Radius, Mid + Axis * Radius, C, false, -1, 0, 3);
                }
            }
        }
        DrawDebugCircle(GetWorld(), GetActorLocation(), Radius, 48, C, false, -1, 0, 4, FVector::ForwardVector,
                        FVector::RightVector, false);
    }
    else
        DrawDebugSphere(GetWorld(), GetActorLocation(),
                        Kind == EFormKind::Meteor ? 72
                        : Kind == EFormKind::Bolt ? Radius
                                                  : 17,
                        8, C, false, -1, 0, 2);
}
void AWeaveForm::Simulate(float Dt)
{
    auto &T = Source->Def(Id);
    float Time = Source->Now();
    auto *Enemy = Source->Rival.Get();
    FVector P = GetActorLocation();
    float A = FMath::Clamp((Time - Birth) / FMath::Max(.001f, Expires - Birth), 0.f, 1.f);
    if (Kind == EFormKind::Wave)
    {
        FVector End = P + Velocity * Dt;
        FHitResult Block;
        FCollisionQueryParams Params(NAME_None, false, GetOwner());
        if (GetWorld()->SweepSingleByChannel(Block, P, End, Velocity.Rotation().Quaternion(), ECC_Visibility,
                                             FCollisionShape::MakeBox(FVector(18, Radius, 70)), Params))
        {
            Source->ProjectileHit(Id, Block.ImpactPoint, Block.GetActor() == Enemy, 1);
            Destroy();
            return;
        }
        SetActorLocationAndRotation(End, Velocity.Rotation());
    }
    else if (Kind == EFormKind::Bolt)
    {
        FVector End = P + Velocity * Dt;
        FHitResult Result;
        FCollisionQueryParams Params(NAME_None, false, GetOwner());
        if (GetWorld()->SweepSingleByChannel(Result, P, End, FQuat::Identity, ECC_Visibility,
                                             FCollisionShape::MakeSphere(FMath::Max(1.f, Radius)), Params))
        {
            if (auto *Wall = Cast<AWeaveForm>(Result.GetActor()))
            {
                Wall->Integrity -= T.Damage * Scale;
                if (Wall->Integrity <= 0 || Id == Tech::Fireball || Id == Tech::PlasmaLance)
                {
                    Source->Impact(Tech::GlacialPrison, Wall->GetActorLocation());
                    Wall->Destroy();
                }
            }
            Source->ProjectileHit(Id, Result.ImpactPoint, Result.GetActor() == Enemy, Scale);
            Destroy();
            return;
        }
        SetActorLocationAndRotation(End, Velocity.Rotation());
    }
    else if (Kind == EFormKind::Orbit)
    {
        SetActorLocation(Source->Mage()->GetActorLocation() +
                         FRotator(0,
                                  Time * Source->Rules.OrbitDegreesPerSecond +
                                      360.f * Index / FMath::Max(1, Source->Rules.OrbitCount),
                                  0)
                                 .Vector() *
                             Source->Rules.OrbitRadius +
                         FVector(0, 0, 65));
    }
    else if (Kind == EFormKind::Meteor)
    {
        SetActorLocation(FMath::Lerp(Start, Goal, A) + FVector(0, 0, 3600 * A * (1 - A)));
        if (A >= 1)
        {
            Source->Impact(Id, Goal);
            Source->Strike(T, Goal);
        }
    }
    else if (Kind == EFormKind::Field)
    {
        auto *O = Source->Other();
        if (Id == Tech::Supernova || Id == Tech::ThermalShock)
        {
            if (A >= 1)
            {
                if (Id == Tech::ThermalShock)
                {
                    for (TActorIterator<AWeaveForm> It(GetWorld()); It; ++It)
                        if (It->Kind == EFormKind::Prison && It->GetDistanceTo(this) < T.Radius)
                        {
                            Source->Impact(Id, It->GetActorLocation());
                            It->Destroy();
                        }
                }
                Source->Strike(T, P);
                Source->Impact(Id, P);
            }
        }
        else
        {
            if (Id == Tech::Encroach)
                Radius = T.Radius * FMath::Clamp(A * 2, .18f, 1.f);
            bool Inside = IsValid(Enemy) && GetDistanceTo(Enemy) <= Radius + 25;
            if (Id == Tech::SteamVeil)
            {
                if (Inside && O)
                    O->Blind = Time + .15f;
                if (GetDistanceTo(Source->Mage()) < Radius)
                    Source->Blind = Time + .15f;
            }
            if (Id == Tech::FrozenCircuit && Inside)
            {
                if (O && O->ASC() && !O->ASC()->HasMatchingGameplayTag(MageTags::DodgeInvulnerable))
                    O->Chill = Time + T.ChillSeconds;
                FVector Offset = Enemy->GetActorLocation() - P;
                Inside = FMath::Min(FMath::Abs(Offset.X), FMath::Abs(Offset.Y)) <= Source->Rules.CircuitWidth;
            }
            if (Inside && Time >= Next && Time < Expires)
            {
                Next = Time + FMath::Max(.1f, T.PulsePeriod);
                float Amount = (!Hit && T.InitialDamage > 0) ? T.InitialDamage : T.Damage;
                if (T.DamageLimit > 0)
                    Amount = FMath::Min(Amount, T.DamageLimit - Applied);
                if (Amount > 0)
                {
                    FTechnique Pulse = T;
                    Pulse.Damage = Amount;
                    if (Id == Tech::FrozenCircuit)
                        Source->Impact(Id, P);
                    Source->Strike(Pulse, P, 1, true);
                    Hit = true;
                    Applied += Amount;
                }
            }
        }
    }
    if (Time >= Expires)
        Destroy();
}

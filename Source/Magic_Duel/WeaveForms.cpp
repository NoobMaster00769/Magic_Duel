#include "AbilitySystemComponent.h"
#include "FusionWind.h"
#include "AbilitySystemGlobals.h"
#include "ArcaneWeaving.h"
#include "SpellWorld.h"
#include "PyreLight.h"
#include "OrbitArsenalVfx.h"
#include "ArcBoltLightning.h"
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
#include "TimerManager.h"
#include "Sound/SoundBase.h"

using Tech = ETechnique;
using PhaseType = EWeavePhase;
using Cmd = EWeaveCommand;

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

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
    DOREPLIFETIME(AWeaveForm, bIce);
    DOREPLIFETIME(AWeaveForm, SuppressedUntil);
    DOREPLIFETIME(AWeaveForm, Id);
    DOREPLIFETIME(AWeaveForm, Kind);
    DOREPLIFETIME(AWeaveForm, Radius);
    DOREPLIFETIME(AWeaveForm, BrokenIce);
    DOREPLIFETIME_CONDITION(AWeaveForm, Goal, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(AWeaveForm, Birth, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(AWeaveForm, Expires, COND_InitialOnly);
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
    MaxFieldRadius = W->Def(Id).Radius;
    Radius = Kind == EFormKind::Bolt ? W->Def(Id).HitRadius : W->Def(Id).Radius;
    if (Kind == EFormKind::Prison || (Kind == EFormKind::Field && Id == Tech::FrozenCircuit))
        BuildIce();
    if ((Kind == EFormKind::Field && Id != Tech::Supernova && Id != Tech::ThermalShock) || Kind == EFormKind::Prison)
        W->Impact(Id, Location);
}
void AWeaveForm::ShowMeteor()
{
    const auto &Rules = Source->Rules;
    auto MakeMesh = [this](UStaticMesh *Mesh) {
        auto *Part = NewObject<UStaticMeshComponent>(this);
        Part->SetupAttachment(RootComponent);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetStaticMesh(Mesh);
        Part->RegisterComponent();
        return Part;
    };
    if (Rules.MeteorMesh)
    {
        Rock = MakeMesh(Rules.MeteorMesh);
        Rock->ComponentTags.Add(TEXT("ForgeRock"));
        const auto Bounds = Rules.MeteorMesh->GetBounds();
        float Size = Rules.RockRadius / FMath::Max(1., double(Bounds.SphereRadius));
        Rock->SetRelativeScale3D(FVector(Size));
        for (int i = 0; i < Rock->GetNumMaterials(); ++i)
            Rock->SetMaterial(i, Rules.MeteorSurface);
    }
    if (Source->ForgeStyle)
        BeginForgeRain();
    else if (!Rules.UseParticleTrail && Rules.MeteorTail && Rules.TailLength > 0)
    {
        Tail = UMaterialInstanceDynamic::Create(Rules.MeteorTail, this);
        const FVector Upstream = (GetActorLocation() - Goal).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
        const double Length = Rules.TailLength * Rules.RockRadius;
        for (float Roll : {0.f, 90.f})
        {
            auto *Ribbon = MakeMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
            auto Rot = Upstream.Rotation();
            Rot.Roll = Roll;
            Ribbon->SetRelativeTransform(FTransform(Rot, Upstream * (Length * .5 + Rules.RockRadius * .18),
                                                    FVector(Length * .01, Rules.RockRadius * .022, 1)));
            Ribbon->SetMaterial(0, Tail);
            Ribbon->SetCastShadow(false);
        }
    }
    if (Rules.WarningMaterial)
    {
        auto *Disc = MakeMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
        Disc->SetAbsolute(true, true, true);
        Disc->SetWorldTransform(FTransform(FQuat::Identity, Goal, FVector(Radius / 47.f)));
        Disc->SetCastShadow(false);
        Warning = Disc->CreateDynamicMaterialInstance(0, Rules.WarningMaterial);
    }
}
void AWeaveForm::UpdateArcWake(const FVector& Previous)
{
    const auto* Style = Source->Art(Id);
    if (!Style || !Style->ShowTravel || !Style->Look || !Style->Look->Flight.System ||
        Style->Look->Flight.System == Style->Travel)
        return;

    const auto& Look = *Style->Look;
    const FVector Head = GetActorLocation();
    if (!IsValid(ArcWake))
    {
        ArcOrigin = Previous;
        if (!HasAuthority())
        {
            // Initial replication may arrive part way through the shot.
            if (auto* Caster = Cast<AMageCharacter>(GetOwner()))
                Caster->GetCastingHandOrigin(Look, GetActorForwardVector(), ArcOrigin);
        }
    }
    else if (!Head.Equals(Previous, .5) && FVector::DotProduct(Head - Previous, ArcDirection) < 0.)
    {
        // A reflected projectile begins a new channel at the turn.
        ArcOrigin = Previous;
    }
    FVector Delta = Head - ArcOrigin;
    if (Delta.SizeSquared() < 1.)
        return;
    ArcDirection = Delta.GetSafeNormal();
    const FVector TailPoint = Head - Delta.GetClampedToMaxSize(4.f * FMath::Clamp(Look.LineSpacing, 60.f, 600.f));
    if (!IsValid(ArcWake))
        ArcWake = ArcBoltLightning::Strike(*this, Look.Flight.System, TailPoint, Head, Look.Flight.Scale);
    else
    {
        ArcBoltLightning::Fit(*ArcWake, TailPoint, Head, Look.Flight.Scale);
        if (ArcWake->IsComplete())
            ArcWake->Activate(true);
    }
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
    if (!IsValid(Source) || Source->GetOwner() != GetOwner())
        Source = GetOwner()->FindComponentByClass<UArcaneWeaving>();
    if (!IsValid(Source))
    {
        if (HasAuthority())
            Destroy();
        return;
    }
    if (FSpellWorld::Special(*this,Dt)) return;
    auto &T = Source->Def(Id);
    if (!Shown)
    {
        Shown = true;
        if (Kind == EFormKind::Prison || (Kind == EFormKind::Field && Id == Tech::FrozenCircuit))
            BuildIce();
        if (Kind == EFormKind::Meteor && GetNetMode() != NM_DedicatedServer)
            ShowMeteor();
        auto *System = T.Travel.Get();
        if (!System && T.Look)
            System = (Kind == EFormKind::Field ? T.Look->Field.System : T.Look->Flight.System).Get();
        if (const auto *Style = Source->Art(Id); Style && Style->UseStrokes)
        {
            Source->DrawStrokes(Id,
                                Kind == EFormKind::Orbit   ? EInkMoment::Orbit
                                : Kind == EFormKind::Trail ? EInkMoment::Trail
                                                           : EInkMoment::Body,
                                GetActorLocation(), this);
            if (Style->ShowTravel && Id == Tech::OrbitArsenal && GetNetMode() != NM_DedicatedServer)
            {
                const FVector Back = Kind == EFormKind::Orbit
                    ? FVector::UpVector : -GetActorForwardVector();
                FusionWind::Carry(Style->Look, RootComponent, FVector::ZeroVector, Back, Kind == EFormKind::Orbit ? T.Duration : .44f);
            }
            if (!Style->ShowTravel)
                System = nullptr;
        }
        if (Kind == EFormKind::Trail)
            System = nullptr;
        if (System && Id == Tech::OrbitArsenal && Kind == EFormKind::Bolt && Source->ArsenalStyle &&
            GetNetMode() != NM_DedicatedServer)
        {
            const auto& Style = *Source->ArsenalStyle;
            if (Style.Flight && Style.FlightScale > 0)
                if (auto* TailFX = UNiagaraFunctionLibrary::SpawnSystemAttached(Style.Flight, RootComponent,
                    NAME_None,FVector(-45,0,0),FRotator::ZeroRotator,EAttachLocation::KeepRelativeOffset,true))
                {
                    TailFX->SetRelativeScale3D(FVector(Style.FlightScale));
                    TailFX->ComponentTags.Add(TEXT("ArsenalLance"));
                }
            if (Style.Pressure && Style.LaunchScale>0)
                UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,Style.Pressure,GetActorLocation(),
                    GetActorRotation(),FVector(Style.LaunchScale));
        }
        if (Id == Tech::SteamVeil && System && Source->VeilStyle && GetNetMode() != NM_DedicatedServer)
        {
            StartVeil(System);
            System = nullptr;
        }
        if (System && GetNetMode() != NM_DedicatedServer)
        {
            if (Id == Tech::Fireball)
                PyreLight::Glow(*this, RootComponent, FVector::ZeroVector, 31.f, 355.f);
            else if (Id == Tech::FlameSurge || Id == Tech::InfernoField)
            {
                const bool Field = Id == Tech::InfernoField;
                for (float Side : {-1.f, 1.f})
                    PyreLight::Glow(*this, RootComponent, FVector(0, Side * Radius * (Field ? .69f : .46f), Field ? 91 : 0),
                                    Field ? 39.f : 18.f, Field ? 380.f : 290.f);
            }
            if (Id == Tech::Fireball || Id == Tech::PlasmaLance)
                Source->PyreLayer(Id, FVector::ZeroVector, RootComponent);
            else if (Id == Tech::FlameSurge)
            {
                // A single broad wake behind the moving crest.
                Source->PyreLayer(Id, FVector(-32,0,-59), RootComponent);
            }
            else if (Id == Tech::InfernoField)
            {
                // Continuous fire lives on the field surface. These short, field-owned
                // accents move between the rim and the hot pockets inside it.
                const float Remaining = Expires - Source->Now();
                FRandomStream Heat(FMath::RoundToInt(Birth*1000.f));
                // Stagger short runs of flame along the rim as the ground ignites.
                for (int32 i = 0; i < 9; ++i)
                {
                    const float Yaw = 40.f * i + Heat.FRandRange(-14.f,14.f);
                    const FVector Edge = FRotator(0,Yaw,0).Vector() * Radius * Heat.FRandRange(.81f,.95f);
                    const float Strength = Heat.FRandRange(.97f,1.62f);
                    FTimerHandle Ignite;
                    GetWorldTimerManager().SetTimer(Ignite, FTimerDelegate::CreateWeakLambda(this,[this,Edge,Strength] {
                        if (IsValid(Source))
                            Source->PyreLayer(Id,Edge,RootComponent,Strength,.41f);
                    }), .1f + Heat.FRandRange(.015f,.19f), false);
                }
                float At = .39f;
                float Angle = Heat.FRandRange(0.f,360.f);
                for (int32 i = 0; i < 30 && At < Remaining-.46f; ++i)
                {
                    Angle += Heat.FRandRange(67.f,169.f);
                    const bool Rim = i%3 != 1;
                    const float Power = Rim ? Heat.FRandRange(1.31f,1.98f) : Heat.FRandRange(.34f,.61f);
                    const FVector Offset = FRotator(0,Angle,0).Vector() * Radius *
                        (Rim ? Heat.FRandRange(.82f,.937f) : Heat.FRandRange(.19f,.68f));
                    FTimerHandle Timer;
                    GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this,[this,Offset,Power,Rim] {
                        if (!IsValid(Source)) return;
                        Source->PyreLayer(Id,Offset,RootComponent,Power,Rim ? .42f : .15f);
                        if (Rim && Source->Def(Id).Burst)
                            if (auto* Flash = UNiagaraFunctionLibrary::SpawnSystemAttached(Source->Def(Id).Burst,
                                RootComponent,NAME_None,Offset+FVector(0,0,47),FRotator::ZeroRotator,
                                EAttachLocation::KeepRelativeOffset,true))
                                Flash->SetRelativeScale3D(FVector(Power*.66f));
                    }),At,false);
                    At += Heat.FRandRange(.083f,.169f);
                }
            }
            else if (Id == Tech::ThermalShock || Id == Tech::Supernova)
                Source->PyreLayer(Id,FVector(0,0,38),RootComponent);
        }
        // Trail emitters sample the actual rock transform, including drops under cover.
        if (System && GetNetMode() != NM_DedicatedServer)
            if (auto *FX = UNiagaraFunctionLibrary::SpawnSystemAttached(System, RootComponent, NAME_None,
                                                                        FVector::ZeroVector, FRotator::ZeroRotator,
                                                                        EAttachLocation::KeepRelativeOffset, true))
                if (auto *Art = Source->Art(Id))
                    FX->SetRelativeScale3D(FVector(Art->TravelScale));
    }
    if (Kind == EFormKind::Field && T.Radius > 0 &&
        (Id == Tech::SteamVeil || Id == Tech::Encroach || Id == Tech::InfernoField))
    {
        const float Size = FMath::Clamp(Radius/T.Radius,.18f,1.4f);
        if (!FMath::IsNearlyEqual(float(GetActorScale3D().X),Size)) SetActorScale3D(FVector(Size));
    }
    if (Rock || Tail || Warning)
    {
        const float Progress = FMath::Clamp((Source->Now() - Birth) / FMath::Max(.01f, Expires - Birth), 0.f, 1.f);
        if (!ForgeStones.IsEmpty() && Source->ForgeStyle)
            UpdateForgeRain(Progress);
        if (Tail)
            Tail->SetScalarParameterValue(TEXT("Progress"), Progress);
        if (Rock)
        {
            const float Angle = Progress * Source->Rules.MeteorSpin;
            const FRotator Spin(Angle, .42 * Angle, -.74 * Angle);
            Rock->SetRelativeLocationAndRotation(
                -Spin.RotateVector(Rock->GetStaticMesh()->GetBounds().Origin * Rock->GetRelativeScale3D()), Spin);
        }
        if (Warning)
            Warning->SetScalarParameterValue(TEXT("Progress"), Progress);
    }
    if (Id == Tech::Supernova && Kind == EFormKind::Field && GetNetMode() != NM_DedicatedServer)
        UpdateNovaCore();
    const FVector Prior = HasAuthority() ? GetActorLocation() : LastArcHead;
    if (HasAuthority())
        Simulate(Dt);
    if (!IsActorBeingDestroyed() && Id == Tech::ArcBolt && Kind == EFormKind::Bolt && GetNetMode() != NM_DedicatedServer)
    {
        UpdateArcWake(Prior);
        LastArcHead = GetActorLocation();
    }
    if (!IsActorBeingDestroyed() && Id == Tech::PlasmaLance && Kind == EFormKind::Bolt && GetNetMode() != NM_DedicatedServer)
    {
        UpdatePlasmaWake(Prior);
        LastArcHead = GetActorLocation();
    }
    if (!IsActorBeingDestroyed() && Id == Tech::CryoDischarge && Kind == EFormKind::Bolt && GetNetMode() != NM_DedicatedServer)
    {
        UpdateCryoWake(Prior);
        LastArcHead = GetActorLocation();
    }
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
    if (Kind == EFormKind::Bolt)
    {
        FSpellWorld::CheckFlights(*this,Dt);
        if (IsActorBeingDestroyed()) return;
    }
    auto &T = Source->Def(Id);
    float Time = Source->Now();
    auto *Enemy = Source->Rival.Get();
    FVector P = GetActorLocation();
    float A = FMath::Clamp((Time - Birth) / FMath::Max(.001f, Expires - Birth), 0.f, 1.f);
    if (Kind == EFormKind::Wave)
    {
        FVector End = P + Velocity * Dt;
        FHitResult Floor;
        if (!GetWorld()->LineTraceSingleByObjectType(Floor,End+FVector(0,0,15),End-FVector(0,0,162),
            FCollisionObjectQueryParams(ECC_WorldStatic)) || Floor.ImpactNormal.Z < .6)
        {
            Source->Impact(Id,P);
            Destroy();
            return;
        }
        End.Z = Floor.ImpactPoint.Z+82;
        if (Time >= NextTrack)
        {
            NextTrack = Time + FSpellWorld::Rules(*Source).TrailSpacing/FMath::Max(1.f,T.SpeedOrRange);
            FSpellWorld::Resolve(*Source,Id,P,nullptr,true);
        }
        FHitResult Block;
        FCollisionQueryParams Params(NAME_None, false, GetOwner());
        if (GetWorld()->SweepSingleByChannel(Block, P, End, Velocity.Rotation().Quaternion(), ECC_Visibility,
                                             FCollisionShape::MakeBox(FVector(18, Radius, 70)), Params))
        {
            FSpellWorld::Resolve(*Source,Id,Block.ImpactPoint,Block.GetActor());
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
        const bool Blocked = GetWorld()->SweepSingleByChannel(Result, P, End, FQuat::Identity, ECC_Visibility,
                                             FCollisionShape::MakeSphere(FMath::Max(1.f, Radius)), Params);
        if (Blocked)
        {
            FSpellWorld::Resolve(*Source,Id,Result.ImpactPoint,Result.GetActor());
            Source->ProjectileHit(Id, Result.ImpactPoint, Result.GetActor() == Enemy, Scale);
            Destroy();
            return;
        }
        SetActorLocationAndRotation(End, Velocity.Rotation());
    }
    else if (Kind == EFormKind::Orbit)
    {
        const FVector Desired = Source->Mage()->GetActorLocation() +
                         FRotator(0,
                                  Time * Source->Rules.OrbitDegreesPerSecond +
                                      360.f * Index / FMath::Max(1, Source->Rules.OrbitCount),
                                  0)
                                 .Vector() *
                             Source->Rules.OrbitRadius +
                         FVector(0, 0, 65);
        FHitResult Stop;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(OrbitStop),false,GetOwner());
        Q.AddIgnoredActor(this);
        const FVector Pivot = Source->Mage()->GetActorLocation();
        const bool Blocked = GetWorld()->SweepSingleByChannel(Stop,Pivot,Desired,FQuat::Identity,
            ECC_Visibility,FCollisionShape::MakeSphere(12),Q);
        SetActorLocation(Blocked ? Stop.Location : Desired);
    }
    else if (Kind == EFormKind::Meteor)
    {
        const FVector Contact = Goal + FVector::UpVector * Source->Rules.RockRadius * .67;
        const FVector End = FMath::Lerp(Start, Contact, A * (.64f + .36f * A));
        FHitResult Stop;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(ForgeImpact),false,GetOwner());
        Q.AddIgnoredActor(this);
        const bool HitRock = GetWorld()->SweepSingleByChannel(Stop,P,End,FQuat::Identity,ECC_Visibility,
            FCollisionShape::MakeSphere(Source->Rules.RockRadius*.67f),Q);
        SetActorLocation(HitRock ? Stop.Location : End);
        if (HitRock || A >= 1)
        {
            const FVector Site = HitRock ? Stop.ImpactPoint : Goal;
            FSpellWorld::Resolve(*Source,Id,Site,Stop.GetActor());
            Source->Impact(Id,Site);
            Source->Strike(T,Site);
            Destroy();
            return;
        }
    }
    else if (Kind == EFormKind::Field)
    {
        auto *O = Source->Other();
        if (Id == Tech::Supernova || Id == Tech::ThermalShock)
        {
            if (A >= 1)
            {
                FSpellWorld::Resolve(*Source,Id,P);
                Source->Strike(T, P);
                Source->Impact(Id, P);
            }
        }
        else
        {
            if (Id == Tech::Encroach)
                Radius = MaxFieldRadius * FMath::Clamp(A * 2, .18f, 1.f);
            if (Id == Tech::SteamVeil && !FieldDrift.IsNearlyZero())
            {
                const FVector End = P + FieldDrift*Dt;
                FHitResult Cover;
                FCollisionQueryParams Q(SCENE_QUERY_STAT(VeilDrift),false,GetOwner());
                Q.AddIgnoredActor(Enemy);
                if (!GetWorld()->SweepSingleByChannel(Cover,P+FVector(0,0,48),End+FVector(0,0,48),
                    FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(24.f),Q))
                    SetActorLocation(End);
                else
                    FieldDrift = FVector::ZeroVector;
                FieldDrift *= FMath::Exp(-2.7f*Dt);
            }
            if ((Id == Tech::InfernoField || Id == Tech::Encroach) && Time >= NextContact && Time >= SuppressedUntil)
            {
                NextContact = Time+.48f;
                FSpellWorld::Resolve(*Source,Id,P,nullptr,true);
            }
            auto Within = [&](AActor* Pawn)
            {
                return IsValid(Pawn) && Time >= SuppressedUntil && GetDistanceTo(Pawn) <= Radius+25 &&
                    (ClearedRadius <= 0 || FVector::Dist2D(Pawn->GetActorLocation(),ClearedAt) > ClearedRadius) &&
                    FSpellWorld::Clear(*Source,P+FVector(0,0,24),Pawn->GetActorLocation(),this);
            };
            bool Inside = Within(Enemy);
            if (Id == Tech::Encroach)
            {
                if (Inside && O) O->SlipUntil = Time+.14f;
                if (Within(Source->Mage())) Source->SlipUntil = Time+.14f;
            }
            if (Id == Tech::SteamVeil)
            {
                if (Inside && O)
                    O->Blind = Time + .15f;
                if (Within(Source->Mage()))
                    Source->Blind = Time + .15f;
            }
            if (Id == Tech::FrozenCircuit && Inside)
            {
                Inside = Powered(Enemy->GetActorLocation());
                if (Inside && O && O->ASC() && !O->ASC()->HasMatchingGameplayTag(MageTags::DodgeInvulnerable))
                    O->Chill = Time + T.ChillSeconds;
                FVector Offset = Enemy->GetActorLocation() - P;
                Inside = Inside && FMath::Min(FMath::Abs(Offset.X), FMath::Abs(Offset.Y)) <= Source->Rules.CircuitWidth;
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

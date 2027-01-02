#include "SpellWorld.h"
#include "MageCharacter.h"
#include "MageSpellVfx.h"
#include "MageCombatEffect.h"
#include "ArcBoltLightning.h"
#include "AbilitySystemComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

using E = ETechnique;
using K = EFormKind;
namespace
{
const FVector SpellUp(0,0,1);
bool Structure(const AWeaveForm& F)
{
    return F.Kind == K::Prison || (F.Kind == K::Field && F.Id == E::FrozenCircuit);
}
bool FloorAt(UWorld* World, FVector Point, FHitResult& Floor, float Drop)
{
    return World->LineTraceSingleByObjectType(Floor, Point + SpellUp*26, Point-SpellUp*Drop,
        FCollisionObjectQueryParams(ECC_WorldStatic)) && Floor.ImpactNormal.Z > .58;
}
}

USpellWorldRules::USpellWorldRules()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Spike(TEXT("/Game/MyVFX/Spells/Meshes/SM_Spike01"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sheet(TEXT("/Engine/BasicShapes/Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ice(TEXT("/Game/MyVFX/Spells/Frost/MI_Frost_Attacks"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Fire(TEXT("/Game/MyVFX/Spells/Elemental/Instances/MI_Scorch"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Frost(TEXT("/Game/MyVFX/Spells/Elemental/Instances/MI_Fracture"));
    IceShard = Spike.Object;
    IceSurface = Ice.Object;
    Plane = Sheet.Object;
    Scorch = Fire.Object;
    Rime = Frost.Object;
}

const USpellWorldRules& FSpellWorld::Rules(const UArcaneWeaving& W)
{
    return W.WorldRules ? *W.WorldRules : *GetDefault<USpellWorldRules>();
}

AMageReactiveProp::AMageReactiveProp()
{
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Body);
    Body->SetMobility(EComponentMobility::Movable);
    Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    bReplicates = true;
    SetReplicateMovement(true);
}
void AMageReactiveProp::BeginPlay()
{
    Super::BeginPlay();
    Initial = GetActorTransform();
    Refresh();
}
void AMageReactiveProp::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AMageReactiveProp, Broken);
    DOREPLIFETIME(AMageReactiveProp, Coating);
}
void AMageReactiveProp::Refresh()
{
    Body->SetVisibility(!Broken);
    if (Broken) Body->SetSimulatePhysics(false);
    Body->SetCollisionEnabled(Broken ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    if (Loose && !Broken && Body->GetStaticMesh() && !Body->IsSimulatingPhysics())
        Body->SetSimulatePhysics(true);
    Body->SetOverlayMaterial(Coating);
}
void AMageReactiveProp::ResetProp()
{
    GetWorldTimerManager().ClearTimer(Thaw);
    Wear = 0;
    Broken = false;
    Coating = nullptr;
    Refresh();
    if (Loose && Body->IsSimulatingPhysics())
    {
        Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
        SetActorTransform(Initial, false, nullptr, ETeleportType::TeleportPhysics);
    }
}
void AMageReactiveProp::React(UArcaneWeaving& W, ETechnique Id, float Strength)
{
    if (Broken || !HasAuthority()) return;
    const int32 Mask = W.Def(Id).Schools;
    const bool Hot = (Mask & 4) && Id != E::SteamVeil;
    const bool Cold = !Hot && (Mask & 8) && Id != E::SteamVeil;
    const bool Brittle = Coating && Coating == W.FrostOverlay;
    if ((Hot && (Flammable || Brittle)) || (Cold && Freezable))
    {
        Coating = Cold ? W.FrostOverlay : Flammable ? W.FlameOverlay : nullptr;
        GetWorldTimerManager().SetTimer(Thaw, FTimerDelegate::CreateWeakLambda(this,[this]{
            Coating = nullptr;
            Refresh();
        }), 1.35f, false);
    }
    if (Breakable)
    {
        Wear += Strength * (Brittle && (Hot || Id == E::Shatter) ? 2.f : 1.f);
        Broken = Wear >= Durability;
        if (Broken)
            FSpellWorld::Fragments(W, Id, Body->Bounds.Origin, Brittle || Cold, 5);
    }
    Refresh();
    ForceNetUpdate();
}

bool FSpellWorld::Clear(UArcaneWeaving& W, FVector From, FVector To, AActor* Ignore)
{
    FCollisionQueryParams Q(SCENE_QUERY_STAT(SpellCover), false, W.Mage());
    Q.AddIgnoredActor(W.Rival.Get());
    if (Ignore) Q.AddIgnoredActor(Ignore);
    return !W.GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Q);
}

void FSpellWorld::Fragments(UArcaneWeaving& W, E Id, FVector Point, bool Ice, int Count)
{
    const auto& Settings = Rules(W);
    int Budget = FMath::Clamp(Settings.MaxFragments, 0, 24);
    for (TActorIterator<AWeaveForm> It(W.GetWorld()); It; ++It)
        if (It->Kind == K::Fragment && It->Source == &W) --Budget;
    for (int I = 0; I < FMath::Min(Budget, Count); ++I)
    {
        auto* F = W.GetWorld()->SpawnActor<AWeaveForm>();
        const FVector Side = FRotator(0, I*137.5 + FMath::FRandRange(-23.f,23.f),0).Vector();
        FVector Origin = Point + SpellUp*14 + Side*9;
        if (Id == E::Eruption)
        {
            FHitResult Ground;
            const FVector Vent = Point + Side * W.Def(Id).Radius * (.26 + .12*(I%3));
            if (FloorAt(W.GetWorld(),Vent,Ground,110) && Clear(W,Point+SpellUp*30,Vent+SpellUp*30))
                Origin = Ground.ImpactPoint + SpellUp*14;
        }
        F->Init(&W, Id, K::Fragment, Origin, Settings.FragmentLife);
        F->bIce = Ice;
        F->Radius = FMath::FRandRange(6.f,12.f);
        F->Velocity = (Side*FMath::FRandRange(.28f,.68f)+SpellUp*FMath::FRandRange(.32f,.88f))*Settings.ScatterSpeed;
        F->SetReplicateMovement(true);
        F->SetNetUpdateFrequency(30.f);
    }
}

void FSpellWorld::Patch(UArcaneWeaving& W, E Id, FVector Point, float Radius, bool Ice)
{
    FHitResult Floor;
    if (!FloorAt(W.GetWorld(),Point,Floor,210)) return;
    const auto& Settings = Rules(W);
    const bool Steam = Id == E::ThermalShock;
    const float Life = Steam ? Settings.SteamSeconds : Ice ? Settings.FrostSeconds : Settings.BurnSeconds;
    if (Life <= 0) return;
    int Count = 0;
    for (TActorIterator<AWeaveForm> It(W.GetWorld()); It; ++It)
    {
        if (It->Kind != K::Surface) continue;
        if (It->Source == &W && ++Count >= 12) return;
        if (It->Id == Id && It->Source == &W && FVector::Dist2D(It->GetActorLocation(),Point) < Radius*.5) return;
    }
    auto* F = W.GetWorld()->SpawnActor<AWeaveForm>();
    F->Init(&W,Id,K::Surface,Floor.ImpactPoint+Floor.ImpactNormal*2,Life);
    F->SetActorRotation(FRotationMatrix::MakeFromZ(Floor.ImpactNormal).Rotator());
    F->Radius = Radius;
    F->bIce = Ice;
}

void FSpellWorld::Shatter(AWeaveForm& F, FVector At)
{
    if (!IsValid(&F) || !IsValid(F.Source)) return;
    auto& W = *F.Source;
    if (F.Kind == K::Orbit) W.Shards = FMath::Max(0, int(W.Shards)-1);
    if (Structure(F)) return; // Structural hits must go through Resolve.
    Fragments(W,F.Id,At,true,5);
    F.Destroy();
}

bool FSpellWorld::Special(AWeaveForm& F, float Dt)
{
    if (F.Kind != K::Fragment && F.Kind != K::Surface) return false;
    auto& W = *F.Source;
    const auto& V = Rules(W);
    const FVector P = F.GetActorLocation();
    const bool Chunk = F.Kind == K::Fragment;
    const bool Mist = F.Id == E::ThermalShock && !Chunk;
    if (!F.Shown && F.GetNetMode() != NM_DedicatedServer)
    {
        F.Shown = true;
        if (Mist)
        {
            if (auto* Cloud = W.Def(E::SteamVeil).Travel.Get())
                UNiagaraFunctionLibrary::SpawnSystemAttached(Cloud,F.GetRootComponent(),NAME_None,
                    FVector::ZeroVector,FRotator::ZeroRotator,EAttachLocation::KeepRelativeOffset,true);
        }
        else
        {
            auto* Mesh = Chunk ? (F.bIce ? V.IceShard.Get() : W.Rules.MeteorMesh.Get()) : V.Plane.Get();
            if (Mesh)
            {
                auto* Part = NewObject<UStaticMeshComponent>(&F);
                Part->SetupAttachment(F.GetRootComponent());
                Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Part->SetCanEverAffectNavigation(false);
                // Small, short-lived fragments use the ordinary mesh path and the original ice shader.
                Part->bDisallowNanite = true;
                Part->SetStaticMesh(Mesh);
                Part->SetCastShadow(Chunk);
                auto* Mat = Chunk ? (F.bIce ? V.IceSurface.Get() : W.Rules.MeteorSurface.Get())
                                  : (F.bIce ? V.Rime.Get() : V.Scorch.Get());
                if (Mat) Part->SetMaterial(0,Mat);
                const auto Bounds = Mesh->GetBounds();
                const double Size = F.Radius / FMath::Max(1., Chunk ? double(Bounds.SphereRadius) : double(Bounds.BoxExtent.X));
                Part->SetRelativeScale3D(FVector(Size*(Chunk && F.bIce ? 2. : 1.)));
                Part->SetRelativeLocation(-Bounds.Origin * Part->GetRelativeScale3D());
                Part->RegisterComponent();
            }
            if (!Chunk && !F.bIce)
            {
                const bool Trail = F.Id == E::CometRush || F.Id == E::FlameSurge;
                W.PyreLayer(E::InfernoField,FVector::ZeroVector,F.GetRootComponent(),
                    Trail ? .24f : .39f, FMath::Max(.1f,V.BurnSeconds-.3f));
            }
        }
    }
    if (!F.HasAuthority()) return true;
    if (W.Now() >= F.Expires) { F.Destroy(); return true; }
    if (Chunk)
    {
        if (F.Bounces >= 3) return true;
        if (!F.FieldDrift.IsZero())
        {
            const FVector Pull = F.FieldDrift-P;
            if (Pull.Size2D()<52) F.FieldDrift = FVector::ZeroVector;
            else F.Velocity = (F.Velocity+Pull.GetSafeNormal2D()*Dt*1460).GetClampedToMaxSize(950);
        }
        F.Velocity.Z -= 1120 * Dt;
        const FVector End = P + F.Velocity * Dt;
        FHitResult Hit;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(SpellChip),false,W.Mage());
        if (F.GetWorld()->SweepSingleByChannel(Hit,P,End,FQuat::Identity,ECC_Visibility,
                                               FCollisionShape::MakeSphere(F.Radius),Q))
        {
            if (Hit.bStartPenetrating)
            {
                F.SetActorLocation(P + Hit.Normal*(Hit.PenetrationDepth+1));
                if (++F.Bounces >= 3) F.Destroy();
                return true;
            }
            if (auto* Prop = Cast<AMageReactiveProp>(Hit.GetActor()))
                if (!F.Hit) Prop->React(W,F.Id,6);
            F.Hit = true;
            F.Velocity = F.Velocity.MirrorByVector(Hit.ImpactNormal)*.38;
            F.SetActorLocation(Hit.Location+Hit.ImpactNormal*2);
            if (++F.Bounces >= 3 || F.Velocity.Size() < 60) { F.Bounces = 3; F.Velocity = FVector::ZeroVector; }
        }
        else F.SetActorLocation(End);
        F.AddActorWorldRotation(FRotator(250*Dt,120*Dt,80*Dt));
    }
    else if (W.Now() >= F.Next)
    {
        F.Next = W.Now() + .09f;
        for (auto* Target : {&W,W.Other()})
        {
            if (!Target || !Target->ASC() || Target->Phase == EWeavePhase::Countdown || Target->Phase == EWeavePhase::Finished) continue;
            const FVector Pos = Target->Mage()->GetActorLocation();
            if (FVector::Dist2D(P,Pos) > F.Radius || FMath::Abs(Pos.Z-P.Z) > (Mist ? 240 : 125) ||
                !Clear(W,P+SpellUp*24,Pos)) continue;
            if (Mist) Target->Blind = W.Now()+.14f;
            else if (F.bIce) Target->SlipUntil = W.Now()+.16f;
            else if (Target != &W && W.Now() >= Target->NextBurn && W.Now() >= F.Birth+.3f && W.ASC())
            {
                Target->NextBurn = W.Now()+V.BurnInterval;
                MageCombat::DamageActor(*W.ASC(),Target->Mage(),V.BurnDamage);
            }
        }
    }
    return true;
}

void UArcaneWeaving::Conduct_Implementation(FVector_NetQuantize From, FVector_NetQuantize To)
{
    if (GetNetMode() == NM_DedicatedServer) return;
    if (const auto* Look = Def(ETechnique::ArcBolt).Look.Get())
    {
        const auto& V = FSpellWorld::Rules(*this);
        if (!IsValid(Mage()) || !Look->Flight.System || FVector::DistSquared(From,To)<25) return;
        auto* FX = ArcBoltLightning::Strike(*Mage(),Look->Flight.System,From,To,Look->Flight.Scale*V.LinkWidth);
        FX->ComponentTags.Add(TEXT("IceCurrent"));
        FX->AdvanceSimulation(2,1.f/60.f);
        FTimerHandle Timer;
        GetWorld()->GetTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(FX,[FX] {
            FX->DestroyComponent();
        }),V.LinkSeconds,false);
    }
}

void FSpellWorld::Relay(UArcaneWeaving& W, E Id, FVector At, AActor* Direct)
{
    if (!W.Rules.ConductCircuit) return;
    const bool Chain = Id == E::ChainDischarge;
    AActor* Previous = nullptr;
    const bool Passive = Id == E::Overcharge;
    const float Reach = Rules(W).RelayReach;
    const bool CanHit = Direct && Direct!=W.Rival && (Chain || Id==E::ArcBolt);
    if (auto* Ring = Cast<AWeaveForm>(Direct); Ring && Structure(*Ring))
    {
        const int32 Entry = Ring->Sector(At);
        TraceIce(W,*Ring,Entry,Id,CanHit);
        return;
    }
    TArray<AActor*, TInlineAllocator<3>> Used;
    FVector Base = At;
    for (int Hop=0; Hop < (Chain ? 3 : 1); ++Hop)
    {
        double Best = Reach;
        AActor* Node = nullptr;
        FVector Site = Base;
        int32 Entry = INDEX_NONE;
        auto Select = [&](AActor* Actor, FVector Contact, int32 Slot=INDEX_NONE)
        {
            if (Used.Contains(Actor)) return;
            const double Distance = Direct == Actor ? 0. : FVector::Dist(Base,Contact);
            FCollisionQueryParams Q(SCENE_QUERY_STAT(ArcRelay),false,W.Mage());
            Q.AddIgnoredActor(W.Rival.Get());
            Q.AddIgnoredActor(Actor);
            if (Previous) Q.AddIgnoredActor(Previous);
            if (Distance < Best && !W.GetWorld()->LineTraceTestByChannel(Base,Contact,ECC_Visibility,Q))
            {
                Best = Distance;
                Node = Actor;
                Entry = Slot;
                Site = Contact;
            }
        };
        for (TActorIterator<AMageReactiveProp> It(W.GetWorld()); It; ++It)
            if (!It->Broken && (It->Conductive || (It->Coating && It->Coating==W.FrostOverlay)))
                Select(*It,It->Body->Bounds.Origin);
        for (TActorIterator<AWeaveForm> It(W.GetWorld()); It; ++It)
        {
            if (It->Expires<=W.Now() || It->SuppressedUntil>W.Now()) continue;
            if (It->Source==&W && It->Kind==K::Field && It->Id==E::FrozenCircuit)
            {
                for (int32 I=0; I<It->CircuitTips.Num(); ++I)
                    if (It->Standing(I)) Select(*It,It->CircuitTips[I],I);
            }
            else if (!Passive && ((It->Kind==K::Surface && It->bIce) ||
                     (It->Kind==K::Field && It->Id==E::Encroach)))
            {
                const FVector Mid = It->GetActorLocation();
                const FVector Offset = (Base-Mid).GetClampedToMaxSize2D(It->Radius*.84f);
                const FVector Touch = Mid+FVector(Offset.X,Offset.Y,14);
                if (!It->ClearedRadius || FVector::Dist2D(Touch,It->ClearedAt)>It->ClearedRadius)
                    Select(*It,Touch);
            }
        }
        if (!Node) break;
        W.Conduct(Base,Site);
        Used.Add(Node);
        if (auto* Ice = Cast<AWeaveForm>(Node))
        {
            if (Entry!=INDEX_NONE)
            {
                if (Passive) Ice->FlashCircuit(false);
                else TraceIce(W,*Ice,Entry,Id,CanHit);
                return;
            }
            const FVector Mid = Ice->GetActorLocation()+SpellUp*14;
            if (Ice->ClearedRadius && FVector::Dist2D(Mid,Ice->ClearedAt)<=Ice->ClearedRadius) return;
            if (!Clear(W,Site,Mid)) return;
            W.Conduct(Site,Mid);
            Site = Mid;
        }
        // The initial ray already paid its damage. Only a blocked chain can jump to the rival.
        const bool FloorShock = Id==E::ArcBolt && Cast<AWeaveForm>(Node);
        if ((Chain || FloorShock) && CanHit && IsValid(W.Rival) &&
            FVector::Dist(Site,W.Rival->GetActorLocation()) <= (Chain ? Reach : Rules(W).IceJumpReach) &&
            Clear(W, Site, W.Rival->GetActorLocation(),Node))
        {
            W.Conduct(Site,W.Rival->GetActorLocation());
            W.Strike(W.Def(Id),Site,Chain ? W.Rules.ChainScale : Rules(W).IceShockScale,true);
            break;
        }
        Base = Site;
        Previous = Node;
    }
}

void FSpellWorld::Resolve(UArcaneWeaving& W, E Id, FVector Point, AActor* Direct, bool Trail)
{
    if (!W.Mage()->HasAuthority()) return;
    const auto& V = Rules(W);
    const auto& T = W.Def(Id);
    const bool Hot = (T.Schools & 4) && Id != E::SteamVeil;
    const bool Cold = !Hot && (T.Schools & 8) && Id != E::SteamVeil;
    const bool Blast = Id == E::Supernova || Id == E::MeteorForge || Id == E::ThunderDive ||
        Id == E::Eruption || Id == E::ThermalShock || Id == E::Fireball;
    const bool Pull = Id == E::Grasp;
    const bool Gust = Id == E::Repulse || Id == E::ImpactDrive;
    if (Id == E::Repulse && !Trail) W.ReturnUntil = W.Now()+V.ReturnWindow;
    const bool Lift = Id == E::Ascension;
    const bool WakeOnly = Id == E::FlashPropulsion || Id == E::Stormflight;
    const bool Pulse = Trail && (Id == E::InfernoField || Id == E::Encroach);
    const float Range = Lift ? 250.f : WakeOnly ? 215.f : Trail && !Pulse ? 145.f :
                        FMath::Max(85.f,T.Radius);
    const float Strength = WakeOnly || Lift || Pull ? 0.f : Trail ? 12.f : T.Damage;
    const FVector Origin = Point + SpellUp * (T.Form == EWeaveForm::Ground ? 38 : 0);
    FVector Exclusion = FVector::ZeroVector;
    float Cut = 0;
    if (Pulse)
        for (TActorIterator<AWeaveForm> It(W.GetWorld()); It; ++It)
            if (It->Source == &W && It->Id == Id && It->Kind == K::Field && It->GetActorLocation().Equals(Point,1))
            {
                Exclusion = It->ClearedAt;
                Cut = It->ClearedRadius;
                break;
            }
    if (!Trail && (Id == E::ArcBolt || Id == E::ChainDischarge || Id == E::CryoDischarge ||
                   Id == E::PlasmaLance || Id == E::ThunderDive))
        Relay(W,Id,Origin,Direct);
    auto Flow = [&](FVector Where)
    {
        const FVector Out = (Where-Point).GetSafeNormal2D();
        const FVector Force = Pull ? -Out*.76 + FVector::CrossProduct(Out,SpellUp)*.38 + SpellUp*.17 :
            Lift ? SpellUp*.93 + Out*.12 : Out*.84 + SpellUp*(Id == E::Eruption ? .94 : .40);
        return Force*V.ScatterSpeed*(WakeOnly ? .4 : 1.);
    };
    for (TActorIterator<AMageReactiveProp> It(W.GetWorld()); It; ++It)
    {
        auto* Body = It->Body.Get();
        if (Cut > 0 && FVector::Dist2D(Body->Bounds.Origin,Exclusion) <= Cut) continue;
        if (It->Broken || (*It != Direct && (Body->Bounds.GetBox().ComputeSquaredDistanceToPoint(Origin) > Range*Range ||
            !Clear(W,Origin,Body->Bounds.Origin,*It)))) continue;
        if (It->Loose && Body->IsSimulatingPhysics() && Body->GetMass() <= V.LooseMassLimit)
        {
            const FVector Vel = Body->GetPhysicsLinearVelocity();
            Body->SetPhysicsLinearVelocity((Vel*.32+Flow(Body->Bounds.Origin)).GetClampedToMaxSize(1250));
        }
        if (Strength > 0) It->React(W,Id,Strength);
    }
    for (TActorIterator<AWeaveForm> It(W.GetWorld()); It; ++It)
    {
        auto& F = **It;
        if (!IsValid(F.Source) || F.Expires <= W.Now()) continue;
        const FVector Site = F.GetActorLocation();
        if (!Structure(F) && Cut > 0 && FVector::Dist2D(Site,Exclusion) <= Cut) continue;
        const bool Enemy = F.Source != &W;
        const bool Wall = Structure(F);
        const bool Zone = F.Kind == K::Surface || F.Kind == K::Field;
        const double Gap = FVector::Dist(Origin,Site);
        if (&F != Direct && (Gap > Range + (Wall || Zone ? F.Radius : 0) ||
            !Clear(W,Origin,Site + (Zone || Wall ? SpellUp*35 : FVector::ZeroVector),&F))) continue;
        if (F.Kind == K::Fragment)
        {
            if (Blast || Pull || Gust || Lift || WakeOnly || Id == E::CometRush || Id == E::FrostNova)
            {
                F.Bounces = 0;
                F.Velocity = (F.Velocity*.25+Flow(Site)).GetClampedToMaxSize(1250);
                if (Pull) F.FieldDrift = Point;
            }
            continue;
        }
        if (F.Kind == K::Bolt && Enemy && F.Source->Def(F.Id).Deflectable && !F.Reflected)
        {
            if (Gust)
            {
                Redirect(W,F);
            }
            else if (Pull || Lift)
            {
                const FVector Bias = Lift ? SpellUp : (Point-Site).GetSafeNormal();
                F.Velocity = (F.Velocity.GetSafeNormal()+Bias*V.Bend).GetSafeNormal()*F.Velocity.Size();
                F.SetActorRotation(F.Velocity.Rotation());
                F.ForceNetUpdate();
            }
            else if (Id == E::Supernova || (Hot && F.Id == E::OrbitArsenal))
            {
                W.Cue(F.Id,Site);
                F.Destroy();
            }
            continue;
        }
        if (F.Kind == K::Wave && Enemy && Id == E::Repulse)
        {
            W.Cue(E::SteamVeil,Site);
            F.Destroy();
            continue;
        }
        if (F.Kind == K::Orbit && Enemy && (Hot || Id == E::Shatter))
        {
            Shatter(F,Site);
            continue;
        }
        if (Wall)
        {
            const bool Circuit = F.Id == E::FrozenCircuit;
            if (Gust && Enemy && Circuit && V.DisruptTime > 0)
            {
                F.SuppressedUntil = W.Now()+V.DisruptTime;
                W.Cue(E::Repulse,Site);
            }
            // Friendly currents charge the network. Enemy direct hits stress a single node.
            const bool Electric = Id == E::ArcBolt || Id == E::ChainDischarge || Id == E::CryoDischarge;
            if (Electric && (!Enemy || &F != Direct)) continue;
            if (!(Electric || Hot || Id == E::Shatter || Id == E::ThunderDive || Id == E::ImpactDrive ||
                Id == E::FrostNova || Id == E::IceLance || Id == E::OrbitArsenal)) continue;

            if (Id == E::Shatter && &F != Direct) continue;
            const int32 N = F.IceHP.Num();
            const FVector Aim = FVector::DistSquared2D(Point,Site)<25 ? W.Mage()->GetActorLocation() : Point;
            const int32 Main = F.Sector(Aim);
            const bool Fracture = Id == E::Shatter || Id == E::ThermalShock;
            // One point of contact and at most two neighbours. A missed shot through
            // an existing gap cannot automatically jump to the next intact pillar.
            for (int32 Delta : {0,-1,1})
            {
                if (!N || (Delta && (!Blast || Trail || V.BlastSpill<=0))) break;
                const int32 I = (Main+Delta+N)%N;
                if (!F.Standing(I)) continue;
                const FVector Foot = F.CircuitFeet.IsValidIndex(I) ? F.CircuitFeet[I] :
                    Site+FRotator(0,360.f*I/N,0).Vector()*F.Radius;
                if (Cut > 0 && FVector::Dist2D(Foot,Exclusion)<=Cut) continue;
                const FVector Contact = Foot+SpellUp*FMath::Clamp(Origin.Z-Foot.Z,24.,130.);
                if (&F != Direct || Delta)
                {
                    if (FVector::Dist2D(Origin,Foot)>Range+15 || !Clear(W,Origin,Contact,&F)) continue;
                }
                float& HP = F.IceHP[I];
                if (!Delta && Fracture) HP = 0;
                else HP -= Strength*(Hot ? V.MeltMultiplier : 1.f)*(Delta ? V.BlastSpill : 1.f);
                if (HP>0)
                {
                    if (!Trail && !Delta) Fragments(W,F.Id,Contact,true,1);
                    continue;
                }
                F.BrokenIce |= 1u<<I;
                if (F.CircuitTips.IsValidIndex(I) && W.Now()>=F.SuppressedUntil)
                    W.Conduct(F.CircuitTips[I],Foot);
                Fragments(W,F.Id,Foot+SpellUp*64,true,V.BreakChips);
                F.RefreshIce();
                F.ForceNetUpdate();
            }
            if (N && F.BrokenIce == (1u<<N)-1) F.Destroy();
            continue;
        }
        if (!Zone || F.Id == Id || WakeOnly || F.Id == E::ThermalShock || F.Id == E::Supernova) continue;
        if (F.Id == E::SteamVeil)
        {
            if (Pull || Lift || Id == E::ImpactDrive)
                F.FieldDrift = Flow(Site)*.42;
            else if ((Hot || Cold) && !Trail)
                F.Radius = FMath::Clamp(F.Radius*(Hot ? 1.18f : .72f),F.Source->Def(F.Id).Radius*.48f,
                                        F.Source->Def(F.Id).Radius*1.4f);
            continue;
        }
        if (Gust && F.Id == E::InfernoField)
        {
            // A pressure wave lifts embers but leaves the persistent heat intact.
            W.Cue(E::ImpactDrive,Site);
            continue;
        }
        const bool Frost = F.Kind == K::Surface ? F.bIce : F.Id == E::Encroach;
        if (Frost && (Id == E::Shatter || Id == E::ThunderDive || Hot))
        {
            if (Hot) W.Cue(E::SteamVeil,Site);
            else Fragments(W,Id,Point,true,4);
        }
        else if (!Frost && Cold && (F.Kind == K::Surface || F.Id == E::InfernoField))
        {
            if (F.Id == E::InfernoField && (!Enemy || !W.Rules.QuenchInferno)) continue;
            W.Cue(E::SteamVeil,Site);
        }
        else if (F.Kind != K::Surface || Id != E::ThunderDive) continue;
        if (F.Kind == K::Surface || F.Radius < 125 || Id == E::ThermalShock || Id == E::Supernova)
            F.Destroy();
        else
        {
            // Limit a counter to a local pocket and erode the edge of the field.
            const FVector Offset = (Point-Site).GetClampedToMaxSize(F.Radius*.78f);
            F.ClearedAt = Site+FVector(Offset.X,Offset.Y,0);
            F.ClearedRadius = FMath::Clamp(Range*.56f,70.f,F.Radius*.66f);
            F.MaxFieldRadius *= .84f;
            F.Radius *= .84f;
            F.SuppressedUntil = W.Now()+.22f;
            if (!Trail && (Hot || Cold)) Patch(W,Id,F.ClearedAt,F.ClearedRadius,Cold);
        }
    }
    if (Trail && (Id == E::CometRush || Id == E::FlameSurge))
        Patch(W,Id,Point,V.TrailSpacing*.78f,false);
    if (Trail || WakeOnly) return;
    if (Id == E::Fireball || Id == E::MeteorForge || Id == E::Eruption || Id == E::PlasmaLance)
        Patch(W,Id,Point,FMath::Clamp(Range*.56f,80.f,235.f),false);
    if (Id == E::FrostNova || Id == E::CryoDischarge)
        Patch(W,Id,Point,Range*.86f,true);
    if (Id == E::ThermalShock) Patch(W,Id,Point,Range,false);
    if (Blast && Id != E::ThermalShock) Fragments(W,Id,Point,false,Id == E::Fireball ? 3 : 6);
    if (Id == E::IceLance || Id == E::OrbitArsenal || Id == E::CryoDischarge || Id == E::Shatter)
        Fragments(W,Id,Point,true,4);
}

void FSpellWorld::Movement(UArcaneWeaving& W)
{
    auto* Move = W.Mage()->GetCharacterMovement();
    const bool Slip = W.Now() < W.SlipUntil && W.Phase != EWeavePhase::Countdown && W.Phase != EWeavePhase::Finished;
    if (Slip != W.bSliding)
    {
        if (Slip)
        {
            W.DryFriction = Move->GroundFriction;
            W.DryBrake = Move->BrakingDecelerationWalking;
        }
        const float Grip = Slip ? FMath::Clamp(Rules(W).Traction,.1f,1.f) : 1.f;
        Move->GroundFriction = W.DryFriction*Grip;
        Move->BrakingDecelerationWalking = W.DryBrake*Grip;
        W.bSliding = Slip;
    }
    if (!W.Mage()->HasAuthority()) return;
    const FVector At = W.Mage()->GetActorLocation();
    if (W.Flight > W.Now() && W.Now() >= W.NextForceWake)
    {
        W.NextForceWake = W.Now()+.18f;
        Resolve(W,E::Stormflight,At,nullptr,true);
    }
    if (W.Charge > W.Now() && W.Now() >= W.NextSpark)
    {
        W.NextSpark = W.Now()+.52f;
        Relay(W,E::Overcharge,At,nullptr);
        FHitResult Floor;
        if (FloorAt(W.GetWorld(),At + W.Mage()->GetActorRightVector()*95,Floor,210))
            W.Conduct(At,Floor.ImpactPoint);
    }
}

void UArcaneWeaving::OnSpellWall(UPrimitiveComponent*, AActor* Obstacle, UPrimitiveComponent*, FVector, const FHitResult& Contact)
{
    if (!Mage()->HasAuthority() || !Obstacle || Obstacle == Rival || FMath::Abs(Contact.ImpactNormal.Z) > .5 ||
        Phase == EWeavePhase::Countdown || Phase == EWeavePhase::Finished) return;
    auto* Move = Mage()->GetCharacterMovement();
    if (WallCheckUntil <= Now() && Flight <= Now()) return;
    if (FVector::DotProduct(Move->Velocity, Contact.ImpactNormal) > -310.) return;
    WallCheckUntil = 0;
    Flight = 0;
    Move->RemoveRootMotionSource(TEXT("StormLift"));
    Move->RemoveRootMotionSource(TEXT("SpellPush"));
    Recoil(Contact.ImpactNormal,17,.28f,false);
    if (FSpellWorld::Rules(*this).WallStagger > 0)
        Interrupt(FSpellWorld::Rules(*this).WallStagger);
}

// Two fronts travel around the rim. Each delayed hop rechecks its parent,
// so destroying a node mid-discharge cuts only that branch.
void FSpellWorld::TraceIce(UArcaneWeaving& W, AWeaveForm& Ring, int32 Entry, E Id, bool CanHit)
{
    if (!Ring.HasAuthority() || !Ring.Standing(Entry) || Ring.SuppressedUntil>W.Now()) return;
    const auto& V = Rules(W);
    const bool Chain = Id==E::ChainDischarge;
    const int32 N = Ring.IceHP.Num();
    const int32 Budget = FMath::Clamp(Chain ? V.ChainNodes : V.BoltNodes,1,N);
    struct FCurrent { uint32 Live = 0; bool Paid = false; };
    auto State = MakeShared<FCurrent>();
    auto Step = [Weak = TWeakObjectPtr<UArcaneWeaving>(&W), &Ring, State, Id, Chain, CanHit, N](int32 Parent,int32 I)
    {
        auto* Caster = Weak.Get();
        if (!Caster || !IsValid(Caster->Mage()) || !IsValid(Ring.Source) || Ring.Expires<=Caster->Now() ||
            Ring.SuppressedUntil>Caster->Now() || !Ring.Standing(I) || !Ring.Standing(Parent) ||
            (I!=Parent && !(State->Live & (1u<<Parent))) || (State->Live & (1u<<I))) return;
        const auto& Settings = Rules(*Caster);
        auto Tip = [&Ring,N](int32 J) {
            return Ring.CircuitTips.IsValidIndex(J) ? Ring.CircuitTips[J] :
                Ring.GetActorLocation()+FRotator(0,360.f*J/N,0).Vector()*Ring.Radius+SpellUp*164;
        };
        const FVector A = Tip(Parent), B = Tip(I);
        if (FVector::Dist(A,B)>Settings.RelayReach || !Clear(*Caster,A,B,&Ring)) return;
        State->Live |= 1u<<I;
        if (I!=Parent) Caster->Conduct(A,B);
        const FVector Foot = Ring.CircuitFeet.IsValidIndex(I) ? Ring.CircuitFeet[I] : B-SpellUp*150;
        Caster->Conduct(Foot,B);
        if (!CanHit || State->Paid || !IsValid(Caster->Rival)) return;
        const FVector Target = Caster->Rival->GetActorLocation();
        const float Reach = Chain ? Settings.RelayReach : Settings.IceJumpReach;
        if (FVector::Dist(B,Target)>Reach) return;
        // A prison can conduct inward. On the outside, never jump across its far wall.
        if (Ring.Kind==K::Prison && FVector::Dist2D(Target,Ring.GetActorLocation())>Ring.Radius &&
            FVector::DotProduct((B-Ring.GetActorLocation()).GetSafeNormal2D(),Target-B)<-15) return;
        if (!Clear(*Caster,B,Target,&Ring)) return;
        State->Paid = true;
        if (Chain) Caster->ChainStrike(B,B,true,Target);
        else Caster->Conduct(B,Target);
        const float Scale = Chain ? Caster->Rules.ChainScale : Settings.IceShockScale;
        if (Scale>0) Caster->Strike(Caster->Def(Id),B,Scale,true);
    };
    Step(Entry,Entry);
    if (Ring.Source==&W && Ring.Id==E::FrozenCircuit && Id!=E::Overcharge)
        Ring.Next = W.Now();
    for (int32 Kth=1; Kth<Budget; ++Kth)
    {
        const int32 Sign = (Kth%2) ? 1 : -1;
        const int32 Distance = (Kth+1)/2;
        const int32 I = (Entry+Distance*Sign+N)%N;
        const int32 Parent = (I-Sign+N)%N;
        FTimerHandle Timer;
        Ring.GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(&Ring,
            [Step,Parent,I] { Step(Parent,I); }),V.HopSeconds*Distance,false);
    }
}

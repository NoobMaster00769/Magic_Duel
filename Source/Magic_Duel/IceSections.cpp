#include "ArcaneWeaving.h"
#include "SpellWorld.h"
#include "GlacialPrisonVfx.h"
#include "FrozenCircuitVfx.h"
#include "Components/BoxComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

void AWeaveForm::BuildIce()
{
    if (!IceHP.IsEmpty()) return;
    const bool Prison = Kind == EFormKind::Prison;
    const auto& V = FSpellWorld::Rules(*Source);
    const float Reach = Radius * (Prison ? 1.f : Source->Rules.CircuitWallReach);
    // Keep an opening wider than the fighter capsule, including both adjacent box corners.
    const int32 Desired = Prison ? (Source->BlizzardStyle ? Source->BlizzardStyle->Clusters : 8)
                                : (Source->CircuitStyle ? Source->CircuitStyle->Clusters : 9);
    const int32 Count = FMath::Clamp(Desired,5,FMath::Clamp(FMath::FloorToInt(2*PI*Reach/121.f),5,Prison ? 24 : 14));
    IceHP.Init(FMath::Max(1.f,Source->Rules.PrisonHP*(Prison ? V.PillarDurability : V.NodeDurability)),Count);
    IceWalls.SetNum(Count);
    IceCores.SetNum(Count);
    IceCrowns.SetNum(Count);
    RemovedIce = BrokenIce; // Initial replication must not replay old shatters.
    const float Height = Prison ? 270.f : Source->Rules.CircuitWallHeight;
    if (!Prison) StartCircuit();
    for (int32 I=0; I<Count && Height>0; ++I)
    {
        if (!Standing(I)) continue;
        const FRotator Facing(0, I*360.f/Count, 0);
        auto* Wall = NewObject<UBoxComponent>(this);
        IceWalls[I] = Wall;
        Wall->SetupAttachment(RootComponent);
        Wall->SetBoxExtent(FVector(12,Reach*FMath::Tan(PI/Count)+1.,Height*.5+12.));
        Wall->SetRelativeLocationAndRotation(Facing.Vector()*Reach+FVector(0,0,Height*.5-12.),Facing);
        Wall->SetCanEverAffectNavigation(false);
        Wall->CanCharacterStepUpOn = ECB_No;
        Wall->SetGenerateOverlapEvents(false);
        Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Wall->SetCollisionObjectType(ECC_WorldDynamic);
        Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
        Wall->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        if (Prison) Wall->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Wall->ComponentTags.Add(Prison ? TEXT("PrisonWall") : TEXT("CircuitWall"));
        Wall->RegisterComponent();
    }
    if (Prison && GetNetMode()!=NM_DedicatedServer) StartBlizzard();
}

int32 AWeaveForm::Sector(FVector Point) const
{
    if (IceHP.IsEmpty()) return INDEX_NONE;
    const FVector Delta = Point-GetActorLocation();
    const int32 N = IceHP.Num();
    return (N + FMath::RoundToInt(FMath::Atan2(Delta.Y,Delta.X)*N/(2*PI)))%N;
}

bool AWeaveForm::Powered(FVector Point) const
{
    if (!BrokenIce) return true;
    const FVector D = Point-GetActorLocation();
    if (D.SizeSquared2D()<FMath::Square(Source->Rules.CircuitWidth)) return true;
    // Clip each electrical half-lane at its feeding node, even at the edge of the lane.
    const FVector Axis = FMath::Abs(D.X)>FMath::Abs(D.Y) ? FVector(D.X,0,0) : FVector(0,D.Y,0);
    return Standing(Sector(Point)) && Standing(Sector(GetActorLocation()+Axis));
}

void AWeaveForm::RefreshIce()
{
    if (!IsValid(Source)) return;
    for (int32 I=0; I<IceHP.Num(); ++I)
    {
        const uint32 Bit = 1u << I;
        if (!(BrokenIce & Bit) || (RemovedIce & Bit)) continue;
        RemovedIce |= Bit;
        if (IceWalls[I].IsValid()) IceWalls[I]->DestroyComponent();
        if (IceCores[I].IsValid()) IceCores[I]->DestroyComponent();
        if (IceCrowns[I].IsValid()) IceCrowns[I]->DestroyComponent();
        if (GetNetMode()==NM_DedicatedServer) continue;
        const FRotator Facing(0,I*360.f/IceHP.Num(),0);
        const FVector Center = CircuitTips.IsValidIndex(I) ? CircuitTips[I] :
            GetActorLocation()+Facing.Vector()*Radius+FVector(0,0,98);
        if (Source->BlizzardStyle && Source->BlizzardStyle->Shatter)
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,Source->BlizzardStyle->Shatter,Center,
                Facing,FVector(Source->BlizzardStyle->BurstScale));
    }
}

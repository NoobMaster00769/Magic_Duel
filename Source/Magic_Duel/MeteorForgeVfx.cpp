#include "MeteorForgeVfx.h"
#include "FusionWind.h"
#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

void AWeaveForm::BeginForgeRain()
{
    const auto& V = *Source->ForgeStyle;
    const auto& Rules = Source->Rules;
    const auto* Art = Source->Art(Id);
    if (!Rock || !Art || !Art->ShowTravel)
        return;
    Rock->SetRelativeScale3D(Rock->GetRelativeScale3D()*V.MainScale);
    const int Count = FMath::Clamp(V.Fragments,0,7);
    const FVector Z = FVector::UpVector;
    FRandomStream Stream(FMath::RoundToInt(Birth*100.f));
    const float Azimuth = Stream.FRandRange(0,360);
    FCollisionQueryParams Q(SCENE_QUERY_STAT(ForgeFloor),false,GetOwner());
    Q.AddIgnoredActor(Source->Rival.Get());
    const FVector Fall = GetActorLocation()-Goal;
    FusionWind::Carry(Art->Look, RootComponent, FVector::ZeroVector, Fall, Source->Def(Id).Duration);
    for (int i=0; i<Count; ++i)
    {
        const float Size = V.FragmentScale*Stream.FRandRange(.64f,1.12f);
        const FVector Offset = FRotator(0,Azimuth + 137.51f*i,0).Vector()*Radius*V.Spread*Stream.FRandRange(.62f,1.f);
        const FVector Probe = Goal+Offset;
        FHitResult Floor, Ceiling;
        const auto Static = FCollisionObjectQueryParams(ECC_WorldStatic);
        if (!GetWorld()->LineTraceSingleByObjectType(Floor,Probe+Z*125.,Probe-Z*220.,Static,Q) || Floor.ImpactNormal.Z < .5)
            continue;
        const FVector Site = Floor.ImpactPoint;
        FVector Origin = Site+Fall*Stream.FRandRange(.73f,1.19f)+Offset*.44;
        if (GetWorld()->LineTraceSingleByObjectType(Ceiling,Site+Z*4.,Origin,Static,Q))
            Origin = Ceiling.ImpactPoint - Z*Rules.RockRadius*Size;
        if (Origin.Z-Site.Z < Rules.RockRadius*Size*2.)
            continue;
        auto* Stone = NewObject<UStaticMeshComponent>(this);
        Stone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Stone->SetCanEverAffectNavigation(false);
        Stone->SetStaticMesh(Rules.MeteorMesh);
        Stone->SetWorldScale3D(Rock->GetRelativeScale3D()*(Size/FMath::Max(.1f,V.MainScale)));
        Stone->SetWorldRotation(Stream.VRand().Rotation());
        Stone->SetWorldLocation(Origin);
        for (int j=0; j<Stone->GetNumMaterials(); ++j)
            Stone->SetMaterial(j,Rules.MeteorSurface);
        Stone->ComponentTags.Add(TEXT("ForgeFragment"));
        Stone->RegisterComponent();
        ForgeStones.Add(Stone);
        ForgeOrigins.Add(Origin);
        ForgeSites.Add(Site);
        ForgeSizes.Add(Size);
        Stone->SetVisibility(false);
    }
}

void AWeaveForm::UpdateForgeRain(float Progress)
{
    const auto& V = *Source->ForgeStyle;
    for (int i=0; i<ForgeStones.Num(); ++i)
    {
        auto* Stone = ForgeStones[i].Get();
        if (!IsValid(Stone))
            continue;
        const float Order = float(i)/FMath::Max(1,ForgeStones.Num()-1);
        const float Delay = Order * V.Stagger;
        if (Progress < Delay)
            continue;
        const float Time = FMath::Clamp((Progress-Delay)/(1.f-V.Stagger),0.f,1.f);
        const FVector Site = ForgeSites[i];
        const float Size = ForgeSizes[i];
        const FVector Center = FMath::Lerp(ForgeOrigins[i], Site+FVector::UpVector*Size*Source->Rules.RockRadius*.55,
                                            Time*(.64f+.36f*Time));
        Stone->SetWorldLocation(Center-Stone->GetComponentTransform().TransformVector(Stone->GetStaticMesh()->GetBounds().Origin));
        if (!Stone->IsVisible())
        {
            Stone->SetVisibility(true);
            FusionWind::Carry(Source->Def(Id).Look, Stone, Stone->GetStaticMesh()->GetBounds().Origin,
                              ForgeOrigins[i] - Site, Source->Def(Id).Duration, Size);
            Source->PyreLayer(Id,Stone->GetStaticMesh()->GetBounds().Origin,Stone,Size);
            if (auto* Wake = UNiagaraFunctionLibrary::SpawnSystemAttached(Source->Def(Id).Travel,Stone,NAME_None,
                FVector::ZeroVector,FRotator::ZeroRotator,EAttachLocation::KeepRelativeOffset,true))
                {
                    // Send the air stream and the luminous wake up the actual entry path.
                    const FRotator Draft = FRotationMatrix::MakeFromZ(ForgeOrigins[i]-Site).Rotator();
                    Wake->SetWorldRotation(Draft);
                    Wake->SetWorldScale3D(FVector(Size,Size,Size*(1.f+V.EntrySlope)));
                }
        }
        if (Time >= 1.f)
        {
            Source->PyreLayer(Id,Site,nullptr,Size*.7f);
            FusionWind::Gust(Source->Def(Id).Look, this, Site, Site - Goal + FVector(0,0,115), .12f, Size);
            if (V.Burst)
                UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,V.Burst,Site,FRotator::ZeroRotator,FVector(Size*1.75f));
            TArray<USceneComponent*> Trails;
            Stone->GetChildrenComponents(false,Trails);
            for (auto* Child : Trails)
                Child->DestroyComponent();
            Stone->DestroyComponent();
            ForgeStones[i] = nullptr;
        }
    }
}

void UArcaneWeaving::ForgeImpact(FVector Site)
{
    const auto* Entry = Art(ETechnique::MeteorForge);
    if (!ForgeStyle || !Entry || !Entry->ShowBurst || GetNetMode()==NM_DedicatedServer)
        return;
    const auto& V = *ForgeStyle;
    auto Bloom = [this](FVector Point, float Size, float Delay, bool Column) {
        FTimerHandle Handle;
        GetWorld()->GetTimerManager().SetTimer(Handle,FTimerDelegate::CreateWeakLambda(this,[this,Point,Size,Column] {
            if (!ForgeStyle || Phase==EWeavePhase::Countdown || Phase==EWeavePhase::Finished)
                return;
            auto* FX = Column ? ForgeStyle->Column.Get() : ForgeStyle->Burst.Get();
            if (FX)
                UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,FX,Point,FRotator::ZeroRotator,FVector(Size));
        }), FMath::Max(.001f,Delay), false);
    };
    const float Reach = Def(ETechnique::MeteorForge).Radius*V.RadiusFraction;
    const float First = FMath::FRandRange(0.f,360.f);
    const int Count = FMath::Clamp(V.Plumes,0,8);
    for (int i=0; i<Count; ++i)
    {
        const FVector Axis = FRotator(0,First + (i+FMath::FRandRange(-.22f,.22f))*360/Count,0).Vector();
        const float T = FMath::FRandRange(.55f,1.f);
        Bloom(Site+Axis*Reach*T+FVector::UpVector*40.,FMath::FRandRange(1.13f,1.74f),V.Expansion*T,false);
    }
    for (int i=0; i<3; ++i)
        Bloom(Site + FVector::UpVector*V.ColumnHeight*(i+1)/3.,V.ColumnSize*(1.f-i*.18f),.024f+i*V.Expansion*.58f,true);
}

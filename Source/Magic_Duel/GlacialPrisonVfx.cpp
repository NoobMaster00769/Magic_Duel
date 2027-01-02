#include "GlacialPrisonVfx.h"
#include "FusionWind.h"
#include "ArcaneWeaving.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"

void AWeaveForm::StartBlizzard()
{
    const auto* Art = Source->Art(Id);
    if (!Source->BlizzardStyle || !Art || !Art->ShowTravel)
        return;
    const auto& V = *Source->BlizzardStyle;
    FRandomStream Rng(FMath::RoundToInt(Birth*1000.f));
    const int32 Count = V.Clusters > 0 ? IceHP.Num() : 0;
    // Two fronts close from the far rim. Hold the one-shot growth at its crest.
    for (int32 i=0; V.Ice && i<Count; ++i)
    {
        const float Angle = 360.f*(i+Rng.FRandRange(-.21f,.21f))/Count;
        const FVector Radial = FRotator(0,Angle,0).Vector();
        const FVector Base = Radial*Radius*Rng.FRandRange(.95f,1.06f);
        const float Size = V.IceScale*Rng.FRandRange(1.f-FMath::Min(.85f,V.HeightVariance),1.1f);
        const FRotator Facing(0,Rng.FRandRange(-180,180),0);
        const float Delay = V.SpreadTime*(1.f-Radial.X)*.5f;
        FTimerHandle Timer;
        GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(this,[this,Base,Facing,Size,i] {
            if (!Standing(i) || !IsValid(Source) || !Source->BlizzardStyle || !Source->BlizzardStyle->Ice)
                return;
            auto* Ice = NewObject<UNiagaraComponent>(this);
            IceCrowns[i] = Ice;
            Ice->SetAutoActivate(false);
            Ice->SetAsset(Source->BlizzardStyle->Ice);
            Ice->SetupAttachment(RootComponent);
            Ice->SetRelativeTransform(FTransform(Facing,Base,FVector(Size*.71f,Size*.71f,Size)));
            Ice->ComponentTags.Add(TEXT("PrisonIce"));
            Ice->RegisterComponent();
            Ice->Activate();
            // Carry spindrift off alternate crests as each section freezes.
            if (i % 2 == 0)
                FusionWind::Carry(Source->Def(Id).Look, RootComponent, Base + FVector(0,0,106),
                                  FVector(-Base.Y,Base.X,95), Source->Def(Id).Duration);
            FTimerHandle Freeze;
            GetWorldTimerManager().SetTimer(Freeze,FTimerDelegate::CreateWeakLambda(Ice,[Ice] {
                Ice->SetPaused(true);
            }), FMath::Max(.01f,Source->BlizzardStyle->HoldAt),false);
        }),FMath::Max(.001f,Delay),false);
    }
    if (V.Snow)
    {
        auto* Snow = NewObject<UNiagaraComponent>(this);
        Snow->SetupAttachment(RootComponent);
        Snow->SetAsset(V.Snow);
        Snow->SetRelativeScale3D(FVector(V.FlakeScale));
        Snow->ComponentTags.Add(TEXT("PrisonSnow"));
        Snow->RegisterComponent();
        Snow->Activate();
    }
    if (V.Gust && Source->FunnelMesh)
    {
        const float Span = Radius*V.WindSpan;
        for (int32 Layer : {0,1,3})
        {
            auto* Sheet = NewObject<UStaticMeshComponent>(this);
            Sheet->SetupAttachment(RootComponent);
            Sheet->SetStaticMesh(Source->FunnelMesh);
            Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Sheet->SetCanEverAffectNavigation(false);
            Sheet->SetGenerateOverlapEvents(false);
            Sheet->SetCastShadow(false);
            Sheet->SetVisibleInRayTracing(false);
            Sheet->SetRelativeLocation(FVector(0,0,V.WindHeight*.5f));
            Sheet->SetRelativeScale3D(FVector(Span/50.f,Span/50.f,V.WindHeight/100.f));
            Sheet->SetBoundsScale(2.f);
            Sheet->SetMaterial(0,V.Gust);
            Sheet->RegisterComponent();
            if (auto* Mat = Sheet->CreateDynamicMaterialInstance(0))
            {
                Mat->SetScalarParameterValue(TEXT("Inner"),Layer);
                Mat->SetScalarParameterValue(TEXT("Span"),Span);
                Mat->SetScalarParameterValue(TEXT("Rise"),V.WindHeight);
                Mat->SetScalarParameterValue(TEXT("GustSeed"),Rng.FRandRange(0.f,6.28f));
                Mat->SetScalarParameterValue(TEXT("Birth"),GetWorld()->GetTimeSeconds());
                Mat->SetScalarParameterValue(TEXT("CrestFade"),1.f);
            }
        }
    }
}

void AWeaveForm::Destroyed()
{
    if (Kind == EFormKind::Prison && GetNetMode()!=NM_DedicatedServer && IsValid(Source) &&
        Source->BlizzardStyle && Source->Art(Id) && Source->Art(Id)->ShowBurst && !GetWorld()->bIsTearingDown)
    {
        const auto& V = *Source->BlizzardStyle;
        const int32 Count = FMath::Clamp(V.Bursts,0,12);
        for (int32 i=0; V.Shatter && i<Count; ++i)
        {
            const FRotator Outward(0,i*360.f/Count,0);
            const FVector Site = GetActorLocation()+Outward.Vector()*Radius+FVector(0,0,104);
            if (!Standing(Sector(Site))) continue;
            FusionWind::Gust(Source->Def(Id).Look, this, Site, Outward.Vector() + FVector::UpVector, .11f);
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,V.Shatter,Site,Outward,FVector(V.BurstScale));
        }
    }
    Super::Destroyed();
}

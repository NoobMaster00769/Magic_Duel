#include "OrbitArsenalVfx.h"
#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void UArcaneWeaving::UpdateArsenalWind()
{
    if (GetNetMode() == NM_DedicatedServer)
        return;
    const bool Gathering = (Current == ETechnique::OrbitArsenal || Current == ETechnique::GlacialPrison) && Phase == EWeavePhase::Casting;
    if ((!Gathering && Shards <= 0) || !Mage() || !ArsenalStyle || !ArsenalStyle->Wind ||
        Phase == EWeavePhase::Countdown || Phase == EWeavePhase::Finished)
    {
        for (auto Layer : ArsenalGusts)
            if (Layer.IsValid())
                Layer->DestroyComponent();
        ArsenalGusts.Reset();
        if (auto* Old = ArsenalWind.Get())
        {
            Old->Deactivate();
            FTimerHandle Handle;
            GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Old,[Old] {
                Old->DestroyComponent();
            }), .58f, false);
            ArsenalWind.Reset();
        }
        return;
    }
    if (ArsenalGusts.IsEmpty() && FunnelMesh && ArsenalStyle->Gust)
    {
        // Reuse the Air material's flowing strips, omitting the ground wash.
        for (int i : {0,1,3})
        {
            auto* Sheet = NewObject<UStaticMeshComponent>(Mage());
            Sheet->SetupAttachment(Mage()->GetRootComponent());
            Sheet->SetStaticMesh(FunnelMesh);
            Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Sheet->SetCanEverAffectNavigation(false);
            Sheet->SetGenerateOverlapEvents(false);
            Sheet->SetCastShadow(false);
            Sheet->SetVisibleInRayTracing(false);
            const float Span = Rules.OrbitRadius*ArsenalStyle->GustSpread*(i==1 ? .84f : 1.f);
            const float Rise = ArsenalStyle->GustHeight*(i==1 ? .86f : 1.f);
            Sheet->SetRelativeLocation(FVector(0,0,ArsenalStyle->GustLift));
            Sheet->SetRelativeScale3D(FVector(Span/50.f,Span/50.f,Rise/100.f));
            Sheet->SetBoundsScale(2.f);
            Sheet->SetMaterial(0,ArsenalStyle->Gust);
            Sheet->RegisterComponent();
            if (auto* Mat = Sheet->CreateDynamicMaterialInstance(0))
            {
                Mat->SetScalarParameterValue(TEXT("Inner"),i);
                Mat->SetScalarParameterValue(TEXT("Span"),Span);
                Mat->SetScalarParameterValue(TEXT("Rise"),Rise);
                Mat->SetScalarParameterValue(TEXT("GustSeed"),FMath::FRandRange(0.f,6.28f));
                Mat->SetScalarParameterValue(TEXT("Birth"),GetWorld()->GetTimeSeconds());
                Mat->SetScalarParameterValue(TEXT("CrestFade"),1.f);
            }
            ArsenalGusts.Add(Sheet);
        }
    }
    if (ArsenalWind.IsValid())
        return;
    auto* Mesh = Mage()->GetMesh();
    if (!Mesh || !Mesh->GetSkeletalMeshAsset())
        return;
    ArsenalWind = UNiagaraFunctionLibrary::SpawnSystemAttached(ArsenalStyle->Wind, Mesh, NAME_None,
        FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false, true, ENCPoolMethod::None, false);
    if (auto* FX = ArsenalWind.Get())
    {
        FX->SetRelativeScale3D(FVector(ArsenalStyle->WindScale));
        if (ArsenalStyle->WarmupFrames > 0)
            FX->AdvanceSimulation(FMath::Min(12,ArsenalStyle->WarmupFrames),1.f/60.f);
    }
}

void UArcaneWeaving::ArsenalImpact(FVector Site)
{
    const auto* Entry = Art(ETechnique::OrbitArsenal);
    if (!ArsenalStyle || !Entry || !Entry->ShowBurst || !Mage() || GetNetMode()==NM_DedicatedServer)
        return;
    const auto& Style = *ArsenalStyle;
    const FVector Axis = (Site-Mage()->GetActorLocation()).GetSafeNormal();
    if (Style.Pressure && Style.ImpactScale>0)
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,Style.Pressure,Site,Axis.Rotation(),FVector(Style.ImpactScale));
    if (!Style.Fracture || Style.IceScale<=0)
        return;
    FHitResult Floor;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(ArsenalIce),false,Mage());
    Q.AddIgnoredActor(Rival.Get());
    const FVector Z = FVector::UpVector;
    if (GetWorld()->LineTraceSingleByObjectType(Floor,Site+Z*24.,Site-Z*185.,
        FCollisionObjectQueryParams(ECC_WorldStatic),Q) && Floor.ImpactNormal.Z>.55)
    {
        auto* Ice = NewObject<UNiagaraComponent>(Mage());
        Ice->SetAutoActivate(false);
        Ice->SetAutoDestroy(true);
        Ice->SetAsset(Style.Fracture);
        Ice->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZX(Floor.ImpactNormal,Axis).ToQuat(),
            Floor.ImpactPoint + Z*2.,FVector(Style.IceScale)));
        Ice->ComponentTags.Add(TEXT("ArsenalFracture"));
        Ice->RegisterComponent();
        Ice->Activate();
    }
}

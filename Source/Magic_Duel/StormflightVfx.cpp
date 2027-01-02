#include "StormflightVfx.h"
#include "FusionWind.h"
#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ArcBoltLightning.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"

namespace
{
void ExpireStormPart(UNiagaraComponent* Part, float Seconds)
{
    FTimerHandle Handle;
    Part->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Part, [Part] {
        Part->DestroyComponent();
    }), FMath::Clamp(Seconds, .025f, .8f), false);
}
}

// The server's replicated flight end time also covers mana exhaustion and Thunder Dive.
void UArcaneWeaving::UpdateStormflight()
{
    if (GetNetMode() == NM_DedicatedServer || (!StormVisible && Flight <= 0))
        return;
    const float Time = Now();
    auto* M = Mage();
    if (!M || Flight <= Time || Phase == EWeavePhase::Countdown || Phase == EWeavePhase::Finished)
    {
        if (auto* Body = StormBody.Get())
        {
            Body->Deactivate();
            ExpireStormPart(Body, .24f);
        }
        StormBody.Reset();
        StormVisible = false;
        return;
    }
    const auto* ArtEntry = Art(ETechnique::Stormflight);
    if (!ArtEntry || !StormStyle)
        return;
    const auto& V = *StormStyle;
    auto* Mesh = M->GetMesh();
    auto* Sky = ArtEntry->Burst.Get();
    const FVector Center = M->GetActorLocation();
    const FVector Z = FVector::UpVector;
    const bool Launch = !StormVisible;
    if (Launch)
    {
        StormVisible = true;
        if (WarmWind && Mesh)
            FusionWind::StopAfter(UNiagaraFunctionLibrary::SpawnSystemAttached(WarmWind, Mesh, NAME_None,
                FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true),
                FMath::Min(Flight - Time, ArtEntry->BurstWindow));
        StormStart = NextSky = NextWake = Time;
        SkyCount = WakeCount = 0;
        LiftAnchor = Center - Z * 88;
        if (ArtEntry->Travel && Mesh && Mesh->GetSkeletalMeshAsset())
        {
            StormBody = UNiagaraFunctionLibrary::SpawnSystemAttached(ArtEntry->Travel, Mesh, NAME_None,
                FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset,
                false, true, ENCPoolMethod::None, false);
            if (StormBody.IsValid() && V.WarmupFrames > 0)
                StormBody->AdvanceSimulation(FMath::Min(V.WarmupFrames, 12), 1.f / 60.f);
        }
    }
    if (!Sky || !Mesh)
        return;
    if (Time >= NextSky)
    {
        const float Width = Launch ? V.ColumnWidth : V.StrikeWidth;
        const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
        const float Yaw = Camera ? Camera->GetCameraRotation().Yaw : M->GetActorRotation().Yaw;
        const float Side = SkyCount % 2 ? -1.f : 1.f;
        const FVector Aim = FRotator(0, Yaw + Side * FMath::FRandRange(43.f, 76.f), 0).Vector();
        const FVector Spot = Launch ? Center : Center + Aim * V.StrikeDistance * FMath::FRandRange(.74f, 1.2f);
        FCollisionQueryParams Q(SCENE_QUERY_STAT(Stormflight), false, M);
        Q.AddIgnoredActor(Rival.Get());
        FHitResult Hit;
        if (Width > 0 && GetWorld()->LineTraceSingleByChannel(Hit, Spot + Z*40, Spot - Z*3500, ECC_Visibility, Q)
            && Hit.ImpactNormal.Z > .55)
        {
            if (Launch)
                LiftAnchor = Hit.ImpactPoint;
            auto* Bolt = NewObject<UNiagaraComponent>(M);
            Bolt->SetAutoActivate(false);
            Bolt->SetAsset(Sky);
            Bolt->SetEmitterEnable(TEXT("ImpactFlareDark"), false);
            const double Height = FMath::Max(double(V.SkyHeight), Center.Z - Hit.ImpactPoint.Z + 600.);
            Bolt->SetWorldTransform(FTransform(FRotator(0, Yaw, 0), Hit.ImpactPoint + Z * Height,
                                               FVector(Width, Width, Height / 1000.)));
            Bolt->ComponentTags.Add(TEXT("StormSky"));
            Bolt->RegisterComponent();
            Bolt->Activate();
            ExpireStormPart(Bolt, V.StrikeLife);
        }
        NextSky = Time + (SkyCount++ < 2 ? V.DoubleStrikeDelay : V.StrikeInterval * FMath::FRandRange(.8f, 1.23f));
    }
    if (Time < NextWake)
        return;
    NextWake = Time + FMath::Max(.055f, V.WakeInterval);
    // The sky emitter stays in world space. Its local-space copy follows animated sockets.
    auto* Wake = ArtEntry->Look ? ArtEntry->Look->Flight.System.Get() : nullptr;
    if (!Wake)
        return;
    const bool Lift = Time - StormStart < V.LiftArcSeconds;
    const FVector Velocity = M->GetVelocity();
    const FVector Back = (-Velocity * V.TrailSeconds).GetClampedToMaxSize(320.);
    for (int32 i = 0; i < 2; ++i)
    {
        const bool Right = (WakeCount+i)%2 != 0;
        const bool Foot = Lift || i == 0;
        const FName Socket = Foot ? (Right ? TEXT("foot_r") : TEXT("foot_l")) :
                                    (Right ? TEXT("hand_r") : TEXT("hand_l"));
        const FVector LimbSite = Mesh->GetSocketLocation(Socket);
        const FVector Out = M->GetActorRightVector() * (Right ? 1. : -1.);
        const FVector Tip = Lift ? LiftAnchor + Out * FMath::FRandRange(28.f, 102.f) :
            LimbSite + Back * FMath::FRandRange(.68f, 1.f) + (Out * FMath::FRandRange(.25f, .8f)
                - Z * FMath::FRandRange(.42f, 1.1f)) * V.IdleReach;
        const float Width = Lift ? V.LiftArcWidth : V.WakeWidth;
        if (Width > 0 && FVector::DistSquared(LimbSite, Tip) > 225.)
        {
            auto* Spark = ArcBoltLightning::Strike(*M, Wake, LimbSite, Tip, Width);
            // Follow the animating limb through turns without inheriting wrist or ankle rotation.
            Spark->SetAbsolute(false, true, true);
            Spark->AttachToComponent(Mesh, FAttachmentTransformRules::KeepWorldTransform, Socket);
            Spark->SetRelativeLocation(FVector::ZeroVector);
            ExpireStormPart(Spark, V.WakeLife);
            // Trace the charged slipstream along the actual limb-to-bolt vector.
            if (i == 0)
                FusionWind::Gust(ArtEntry->Look, M, LimbSite, Tip - LimbSite, V.WakeInterval * 1.2f);
        }
    }
    ++WakeCount;
}

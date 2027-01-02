#include "PlasmaLanceVfx.h"
#include "SupernovaVfx.h"
#include "CryoDischargeVfx.h"
#include "FrozenCircuitVfx.h"
#include "MeteorForgeVfx.h"
#include "CometRushVfx.h"
#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ArcBoltLightning.h"

namespace
{
void EndPlasma(UNiagaraComponent* Part, float Window)
{
    FTimerHandle Handle;
    Part->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Part, [Part] {
        Part->DestroyComponent();
    }), FMath::Clamp(Window, .03f, .45f), false);
}
}

void UArcaneWeaving::UpdatePlasmaCharge()
{
    const bool Rush = Current == ETechnique::CometRush && RushStyle;
    const bool Forge = Current == ETechnique::MeteorForge && ForgeStyle;
    const bool Circuit = Current == ETechnique::FrozenCircuit && CircuitStyle;
    const bool Cryo = Circuit || (Current == ETechnique::CryoDischarge && CryoStyle);
    const bool Nova = Current == ETechnique::Supernova && NovaStyle;
    if (GetNetMode() == NM_DedicatedServer ||
        (!Rush && !Forge && !Cryo && !Nova && Current != ETechnique::PlasmaLance && !PlasmaHeat.IsValid() && !PlasmaCurrent.IsValid()))
        return;
    auto* Mesh = Mage() ? Mage()->GetMesh() : nullptr;
    const bool Running = Rush && Phase == EWeavePhase::Recovery && Until - Now() > Active().Recovery;
    const bool Charging = Mesh && Mesh->GetSkeletalMeshAsset() && (Running ||
        (Phase == EWeavePhase::Casting && (Rush || Forge || Cryo || Nova || (Current == ETechnique::PlasmaLance && PlasmaStyle))));
    const auto& V = PlasmaStyle ? *PlasmaStyle.Get() : *GetDefault<UPlasmaLanceVfx>();
    const int32 Warmup = Circuit ? CircuitStyle->WarmupFrames : Cryo ? CryoStyle->WarmupFrames : Nova ? NovaStyle->WarmupFrames : V.WarmupFrames;
    auto Layer = [&](TWeakObjectPtr<UNiagaraComponent>& Part, UNiagaraSystem* FX, float Lead) {
        if (!Charging || !FX || Lead <= 0 || (!Running && Until - Now() > Lead))
        {
            if (auto* Old = Part.Get())
            {
                Old->Deactivate();
                EndPlasma(Old, .16f);
                Part.Reset();
            }
            return;
        }
        if (Part.IsValid())
            return;
        Part = UNiagaraFunctionLibrary::SpawnSystemAttached(FX, Mesh, NAME_None, FVector::ZeroVector,
            FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false, true, ENCPoolMethod::None, false);
        if (Part.IsValid() && Warmup > 0)
            Part->AdvanceSimulation(FMath::Min(12, Warmup), 1.f / 60.f);
    };
    if (Rush)
    {
        Layer(PlasmaHeat, RushStyle->Fire, RushStyle->FireLead);
        Layer(PlasmaCurrent, RushStyle->Wind, RushStyle->WindLead);
        return;
    }
    if (Forge)
    {
        Layer(PlasmaHeat, ForgeStyle->Fire, ForgeStyle->FireLead);
        Layer(PlasmaCurrent, ForgeStyle->Air, ForgeStyle->AirLead);
        return;
    }
    if (Cryo)
    {
        // The original Frost skin and ribbons are already supplied by the cast aura.
        Layer(PlasmaHeat, nullptr, 0);
        if (Circuit)
            Layer(PlasmaCurrent, CircuitStyle->Electricity, CircuitStyle->LightningLead);
        else
            Layer(PlasmaCurrent, CryoStyle->Electricity, CryoStyle->LightningLead);
        return;
    }
    Layer(PlasmaHeat, Nova ? NovaStyle->Fire : V.Fire, Nova ? NovaStyle->FireLead : V.FireLead);
    Layer(PlasmaCurrent, Nova ? NovaStyle->Electricity : V.Electricity, Nova ? NovaStyle->LightningLead : V.LightningLead);
}

void AWeaveForm::UpdatePlasmaWake(const FVector& Previous)
{
    const auto* Entry = Source->Art(Id);
    if (!Entry || !Entry->ShowTravel || !Source->PlasmaStyle || !Source->PlasmaStyle->Channel)
        return;
    const auto& V = *Source->PlasmaStyle;
    const FVector Head = GetActorLocation();
    if (PlasmaRails.IsEmpty())
    {
        ArcOrigin = Previous;
        if (!HasAuthority() && Entry->Look)
            if (auto* Caster = Cast<AMageCharacter>(GetOwner()))
                Caster->GetCastingHandOrigin(*Entry->Look, GetActorForwardVector(), ArcOrigin);
    }
    else if (FVector::DotProduct(Head - Previous, ArcDirection) < -1.)
        ArcOrigin = Previous;
    const FVector Run = (Head - ArcOrigin).GetClampedToMaxSize(V.Length);
    if (Run.SizeSquared() < 1.)
        return;
    ArcDirection = Run.GetSafeNormal();
    FVector Side, Up;
    ArcDirection.FindBestAxisVectors(Side, Up);
    // Opposite streamers flare around the burning wake and collapse together at the leading point.
    const float Wave = FMath::Sin((Source->Now() - Birth) * V.PulseRate * 2.f * PI);
    const double Gap = FMath::Min(double(V.Spread), Run.Size()*.13) * (1. + Wave*.18);
    // Let the moving pressure between both rails steer the flame.
    if (auto* Fire = FindComponentByTag<UNiagaraComponent>(TEXT("PyreFlame")))
        Fire->SetRelativeLocation(FVector(-Gap*.24, Wave*Gap*.33, Gap*.18*(1.-Wave)));
    PlasmaRails.SetNum(4);
    auto Link = [&](int32 Index, const FVector& A, const FVector& B, float Width) {
        auto& Part = PlasmaRails[Index];
        if (!IsValid(Part))
        {
            Part = ArcBoltLightning::Strike(*this, V.Channel, A, B, Width);
            Part->ComponentTags.Add(TEXT("PlasmaRail"));
        }
        else
        {
            ArcBoltLightning::Fit(*Part, A, B, Width);
            if (Part->IsComplete())
                Part->Activate(true);
        }
    };
    for (int32 i = 0; i < 2; ++i)
    {
        const FVector Split = Head - Run * (i ? .38 : .57) +
            (Side * (i ? -.72 : 1.) + Up * (i ? .62 : -.45)) * Gap;
        Link(i*2, Head - Run * (i ? .78 : 1.), Split, V.ArcWidth * .65f);
        Link(i*2+1, Split, Head, V.ArcWidth);
    }
}

void UArcaneWeaving::PlasmaImpact(FVector Site)
{
    if (!PlasmaStyle || !PlasmaStyle->Channel || !Mage() || GetNetMode() == NM_DedicatedServer)
        return;
    const auto* Entry = Art(ETechnique::PlasmaLance);
    if (!Entry || !Entry->Look || !Entry->ShowBurst)
        return;
    const auto& V = *PlasmaStyle;
    const FVector Axis = (Site - Mage()->GetActorLocation()).GetSafeNormal(UE_SMALL_NUMBER, Mage()->GetActorForwardVector());
    FVector Side, Up;
    Axis.FindBestAxisVectors(Side, Up);
    const float Bias = FMath::FRandRange(0.f, 2.f*PI);
    const int32 Count = FMath::Clamp(V.Forks, 0, 8);
    for (int32 i = 0; i < Count; ++i)
    {
        const float Angle = Bias + (i + FMath::FRandRange(-.21f,.21f)) * 2.f*PI / Count;
        const FVector Out = Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
        const FVector Tip = Site + (Out - Axis * FMath::FRandRange(.08f,.6f)) * V.Reach * FMath::FRandRange(.57f,1.f);
        auto* Bolt = ArcBoltLightning::Strike(*Mage(), V.Channel, Site, Tip, V.ForkWidth * FMath::FRandRange(.68f,1.f));
        Bolt->ComponentTags.Add(TEXT("PlasmaHit"));
        EndPlasma(Bolt, V.FlashSeconds * FMath::FRandRange(.68f,1.f));
        // Ignite the end of alternate forks using the same short Pyre burst as the main impact.
        if (i % 2 == 0 && V.EmberScale > 0)
            MageVfx::SpawnBurst(*GetWorld(), Entry->Look->Impact, Tip, Out.Rotation(), V.EmberScale);
    }
}

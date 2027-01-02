#include "ThunderDiveVfx.h"
#include "FusionWind.h"
#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ArcBoltLightning.h"

namespace
{
void FadeDive(UNiagaraComponent* Part, float Seconds)
{
    FTimerHandle Handle;
    Part->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Part, [Part] {
        Part->DestroyComponent();
    }), FMath::Clamp(Seconds, .025f, .8f), false);
}
}

void UArcaneWeaving::UpdateDiveLightning()
{
    if (GetNetMode() == NM_DedicatedServer || (!DiveBody.IsValid() && Current != ETechnique::ThunderDive))
        return;
    // Recovery includes the movement duration only while the server is moving the caster.
    const bool Diving = Current == ETechnique::ThunderDive && Phase == EWeavePhase::Recovery &&
                        Until - Started > Def(ETechnique::ThunderDive).Recovery + .01f;
    auto* M = Mage();
    if (!Diving || !M || !DiveStyle)
    {
        if (auto* Body = DiveBody.Get())
        {
            Body->Deactivate();
            FadeDive(Body, .22f);
            DiveBody.Reset();
        }
        NextDiveSpark = 0;
        return;
    }
    auto* Mesh = M->GetMesh();
    const auto* Entry = Art(Current);
    if (!Mesh || !Mesh->GetSkeletalMeshAsset() || !Entry)
        return;
    const auto& V = *DiveStyle;
    if (!DiveBody.IsValid() && Entry->Travel)
    {
        DiveBody = UNiagaraFunctionLibrary::SpawnSystemAttached(Entry->Travel, Mesh, NAME_None,
            FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset,
            false, true, ENCPoolMethod::None, false);
        if (DiveBody.IsValid() && V.WarmupFrames > 0)
            DiveBody->AdvanceSimulation(FMath::Min(12, V.WarmupFrames), 1.f / 60.f);
    }
    if (!Entry->Look || !Entry->Look->Flight.System || Now() < NextDiveSpark || V.WakeWidth <= 0 || V.WakeLength <= 0)
        return;
    NextDiveSpark = Now() + FMath::Max(.05f, V.SparkInterval);
    const float Alpha = FMath::Clamp((Now()-Started) / FMath::Max(.01f, Def(Current).Duration), 0.f, 1.f);
    const FVector Ahead = (Point - M->GetActorLocation()).GetSafeNormal2D();
    const FVector Back = (FVector::UpVector * (2.6 * Alpha - 1.1) - Ahead).GetSafeNormal();
    for (int32 i = 0; i < 2; ++i)
    {
        const FName Bone = i ? TEXT("hand_r") : TEXT("hand_l");
        const FVector Hand = Mesh->GetSocketLocation(Bone);
        const FVector Tail = Hand + (Back + M->GetActorRightVector() * (i ? .25 : -.25)) *
            V.WakeLength * (.38f + Alpha) * FMath::FRandRange(.75f, 1.f);
        auto* Spark = ArcBoltLightning::Strike(*M, Entry->Look->Flight.System, Hand, Tail, V.WakeWidth);
        Spark->SetAbsolute(false, true, true);
        Spark->AttachToComponent(Mesh, FAttachmentTransformRules::KeepWorldTransform, Bone);
        Spark->SetRelativeLocation(FVector::ZeroVector);
        FadeDive(Spark, V.SparkInterval * 1.2f);
        if (!i)
            FusionWind::Gust(Entry->Look, M, Hand, Tail - Hand, V.SparkInterval);
    }
}

void UArcaneWeaving::DiveImpact(FVector Contact, bool Return)
{
    if (!DiveStyle || !Mage() || GetNetMode() == NM_DedicatedServer ||
        Phase == EWeavePhase::Countdown || Phase == EWeavePhase::Finished)
        return;
    const auto* Entry = Art(ETechnique::ThunderDive);
    if (!Entry || !Entry->Burst || !Entry->Look || !Entry->Look->Flight.System)
        return;
    auto& V = *DiveStyle;
    auto* M = Mage();
    const FVector Z = FVector::UpVector;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DiveContact), false, M);
    Query.AddIgnoredActor(Rival.Get());
    auto FloorAt = [&](FVector From, FVector& Site) {
        FHitResult Hit;
        if (!GetWorld()->LineTraceSingleByChannel(Hit, From, From - Z*210, ECC_Visibility, Query) ||
            Hit.ImpactNormal.Z < .56)
            return false;
        Site = Hit.ImpactPoint + Z*6;
        return true;
    };
    FVector Ground = Contact;
    const bool Landed = FloorAt(Contact, Ground);
    const float Width = V.ColumnWidth * (Return ? V.ReturnWidth : 1.f);
    if (Width > 0)
    {
        auto* Bolt = NewObject<UNiagaraComponent>(M);
        Bolt->SetAutoActivate(false);
        Bolt->SetAsset(Entry->Burst);
        Bolt->SetEmitterEnable(TEXT("ImpactFlareDark"), false);
        if (Return)
            Bolt->SetEmitterEnable(TEXT("ImpactFlareBright"), false);
        Bolt->SetWorldTransform(FTransform(FRotator(0, FMath::FRandRange(0.f, 360.f), 0),
            Ground + Z * V.Height, FVector(Width, Width, V.Height / 1000.f)));
        Bolt->ComponentTags.Add(TEXT("DiveColumn"));
        Bolt->RegisterComponent();
        Bolt->Activate();
        if (V.AdvanceFrames > 0)
            Bolt->AdvanceSimulation(FMath::Min(14, V.AdvanceFrames), 1.f/60.f);
        FadeDive(Bolt, V.ColumnLife * (Return ? .68f : 1.f));
    }
    // A broken front with short upward forks, sized from the actual gameplay radius.
    const int32 Count = FMath::Clamp(V.Branches, 0, 10);
    const float Radius = Def(ETechnique::ThunderDive).Radius * V.Reach;
    const float StartYaw = FMath::FRandRange(0.f, 360.f);
    auto Arc = [&](FVector A, FVector B, float Weight, float Life) {
        if (Weight <= 0 || FVector::DistSquared(A,B) < 4.)
            return;
        auto* Strand = ArcBoltLightning::Strike(*M, Entry->Look->Flight.System, A, B, Weight);
        Strand->ComponentTags.Add(TEXT("DiveFork"));
        FadeDive(Strand, Life);
    };
    // The original sky strike grows down over several frames. Bridge that travel on contact.
    if (Width > 0)
    {
        const FVector Lean = M->GetActorRightVector() * (Return ? -115. : 62.);
        const FVector Elbow = Ground + Z * (V.Height * .32) + Lean * .54;
        Arc(Ground + Z*V.Height + Lean, Elbow, Width*.84f, V.ColumnLife*.58f);
        Arc(Elbow, Ground, Width*.95f, V.ColumnLife*.58f);
        if (!Return && V.ForkWidth > 0)
            Arc(Elbow, Ground - Lean * 2.6 + Z*28, Width*V.ForkWidth*.55f, V.ColumnLife*.4f);
    }
    for (int32 i = 0; Landed && i < Count; i += Return ? 2 : 1)
    {
        const float Angle = StartYaw + 360.f * (i + FMath::FRandRange(-.24f,.24f)) / Count;
        const FVector Out = FRotator(0, Angle, 0).Vector();
        const FVector Side = FVector::CrossProduct(Z, Out);
        FVector End;
        if (!FloorAt(Ground + Z*90 + Out * Radius * FMath::FRandRange(.68f,1.f), End))
            continue;
        const FVector Root = Ground + Z*22;
        const FVector Split = FMath::Lerp(Root, End, FMath::FRandRange(.4f,.68f)) + Z*FMath::FRandRange(5.f,27.f);
        const float W = V.ArcWidth * FMath::FRandRange(.72f,1.f) * (Return ? .57f : 1.f);
        Arc(Root, Split, W, V.ArcLife);
        Arc(Split, End, W*.72f, V.ArcLife*.82f);
        if (!Return && i % 2 == 0)
            FusionWind::Gust(Entry->Look, M, Split, End - Split + Z * 45., V.ArcLife, 1.35f);
        if (!Return)
            Arc(Split, Split + Out*Radius*.22 + Side*FMath::FRandRange(-74.f,74.f) +
                Z * V.KickHeight * FMath::FRandRange(.22f,1.f), W*V.ForkWidth, V.ArcLife*.65f);
    }
    if (!Return && V.ReturnWidth > 0)
    {
        FTimerHandle Handle;
        GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Contact] {
            DiveImpact(Contact, true);
        }), FMath::Max(.06f, V.ReturnDelay), false);
    }
}

#include "MageSandbox.h"
#include "ArcaneWeaving.h"
#include "DrawDebugHelpers.h"

#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "MageCombatAttributes.h"
#include "MageCombatEffect.h"
#include "MageMannyCharacter.h"
#include "MagePlayerState.h"
#include "MageSpellActors.h"
#include "MageSpellData.h"
#include "MageSpellZone.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
void RestoreResources(UAbilitySystemComponent &AbilitySystem)
{
    FGameplayEffectQuery Query;
    Query.EffectDefinition = UMageTimedState::StaticClass();
    AbilitySystem.RemoveActiveEffects(Query);
    AbilitySystem.SetNumericAttributeBase(
        UMageCombatAttributes::GetHealthAttribute(),
        AbilitySystem.GetNumericAttribute(UMageCombatAttributes::GetMaxHealthAttribute()));
    AbilitySystem.SetNumericAttributeBase(
        UMageCombatAttributes::GetManaAttribute(),
        AbilitySystem.GetNumericAttribute(UMageCombatAttributes::GetMaxManaAttribute()));
    AbilitySystem.SetNumericAttributeBase(UMageCombatAttributes::GetResonanceAttribute(), 100.0f);
}

} // namespace

AMagePracticeTarget::AMagePracticeTarget()
{
    bReplicates = true;
    UCapsuleComponent *Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
    SetRootComponent(Capsule);
    Capsule->InitCapsuleSize(45.0f, 92.0f);
    Capsule->SetCollisionProfileName(TEXT("Pawn"));
    Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    UStaticMeshComponent *Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
    Mesh->SetupAttachment(Capsule);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetRelativeScale3D(FVector(0.75f, 0.75f, 1.6f));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> PaintedTarget(
        TEXT("/Game/Art/AnimeInk/Environment/MI_Arena_IndigoStone.MI_Arena_IndigoStone"));
    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> TargetInk(
        TEXT("/Game/Art/AnimeInk/Outlines/MI_Outline_Interactable.MI_Outline_Interactable"));
    Mesh->SetStaticMesh(Cylinder.Object);
    if (PaintedTarget.Get())
    {
        Mesh->SetMaterial(0, PaintedTarget.Get());
    }
    if (TargetInk.Get())
    {
        Mesh->SetOverlayMaterial(TargetInk.Get());
    }

    AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
    AbilitySystem->SetIsReplicated(true);
    AbilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
    Attributes = CreateDefaultSubobject<UMageCombatAttributes>(TEXT("Attributes"));
}

void AMagePracticeTarget::BeginPlay()
{
    Super::BeginPlay();
    AbilitySystem->InitAbilityActorInfo(this, this);
}

UAbilitySystemComponent *AMagePracticeTarget::GetAbilitySystemComponent() const
{
    return AbilitySystem;
}

void AMageSandboxHUD::DrawHUD()
{
    Super::DrawHUD();
    auto *Player = PlayerOwner ? Cast<AMageCharacter>(PlayerOwner->GetPawn()) : nullptr;
    if (!Canvas || !Player || !Player->Weaving)
        return;
    auto *W = Player->Weaving.Get();
    if (!W->Rules.RawHUD)
        return;
    if (W->Blind > W->Now())
        DrawRect(FLinearColor(.58f, .7f, .84f, W->Rules.SteamOpacity), 0, 0, Canvas->ClipX, Canvas->ClipY);
    float X = Canvas->ClipX * .5f, Y = Canvas->ClipY * .5f;
    float Now = W->Now();
    const FLinearColor Ink(.009f, .014f, .032f, .88f), White = FLinearColor::White, Gold(1, .72f, .2f),
                                                       Blue(.24f, .85f, 1), Pink(1, .29f, .32f);
    auto Text = [&](FString S, float L, float Top, FLinearColor C) { DrawText(S, C, L, Top, nullptr, 1.12f); };
    DrawRect(Ink, 18, 18, 345, 160);
    Text(FString::Printf(TEXT("YOU   %d   /   %d       HP %.0f     MP %.0f"), W->Wins,
                         W->Other() ? W->Other()->Wins : 0, W->Health(), W->Mana()),
         30, 27, White);
    DrawRect(Pink, 30, 49, 300 * W->Health() / FMath::Max(1.f, W->Rules.Vitality), 5);
    DrawRect(Blue, 30, 58, 3 * W->Mana(), 5);
    Text(W->Status(), 30, 69, Gold);
    const auto &I = W->Ink;
    if (W->Phase == EWeavePhase::Drawing)
    {
        FString S;
        const TCHAR *SchoolNames[] = {TEXT("Tempest"), TEXT("Vector"), TEXT("Pyre"), TEXT("Frost")};
        for (int i = 0; i < 4; i++)
            if (I.Schools & (1 << i))
                S += FString(SchoolNames[i]) + TEXT(" ");
        Text(S, 30, 95, Blue);
        auto Id = Inscription::Resolve(I, W->Rules);
        if (I.Sustained)
            Text(W->Feedback.IsEmpty() ? TEXT("Held • RMB to continue") : W->Feedback, 30, 117, White);
        else if (Id != ETechnique::Count)
            Text(W->Def(Id).Label, 30, 117, White);
    }
    else if (W->Choosing())
        Text(FString::Printf(TEXT("%.0f MP   %.1fs cooldown"), W->Active().Cost, W->Active().Cooldown), 30, 99, White);
    else if (W->Phase == EWeavePhase::Neutral || W->Phase == EWeavePhase::Recovery)
        Text(W->Feedback, 30, 99, Pink);
    Text(FString::Printf(TEXT("%s     Dodge %.1f"), W->Locked && !W->Manual ? TEXT("LOCK") : TEXT("FREE"),
                         FMath::Max(0.f, W->DodgeEnd - Now)),
         30, 151, Blue);
    if (auto *O = W->Other())
    {
        DrawRect(Ink, 2 * X - 350, 18, 330, 77);
        Text(FString::Printf(TEXT("RIVAL    HP %.0f"), O->Health()), 2 * X - 338, 26, White);
        DrawRect(Pink, 2 * X - 338, 48, O->Health() * 300 / FMath::Max(1.f, O->Rules.Vitality), 5);
        Text(O->Status(), 2 * X - 338, 61, Gold);
    }
    else if (auto *Dummy = Cast<AMagePracticeTarget>(W->Rival))
    {
        float HP = Dummy->GetAbilitySystemComponent()->GetNumericAttribute(UMageCombatAttributes::GetHealthAttribute());
        DrawRect(Ink, 2 * X - 300, 18, 280, 44);
        Text(FString::Printf(TEXT("Practice    HP %.0f    B to duel"), HP), 2 * X - 285, 31, Gold);
    }
    DrawRect(White, X - 6, Y, 13, 1);
    DrawRect(White, X, Y - 6, 1, 13);
    auto Mark = [&](UArcaneWeaving *C, FColor Color) {
        if (!C || C->Phase != EWeavePhase::Casting)
            return;
        auto &T = C->Active();
        if (T.Targeting == ESpellAim::Ground || T.Form == EWeaveForm::Self)
        {
            FVector P = T.Form == EWeaveForm::Self ? C->Mage()->GetActorLocation() - FVector(0, 0, 85) : C->Point;
            DrawDebugCircle(GetWorld(), P, T.Radius, 48, Color, false, -1, 0, 5, FVector::ForwardVector,
                            FVector::RightVector, false);
        }
    };
    Mark(W, FColor::Cyan);
    Mark(W->Other(), FColor::Red);
    FString Help = TEXT("Hold RMB draw   Release to aim   LMB cast / shard   Q cancel   MMB lock   Ctrl manual   Shift "
                        "dodge   B bot   R reset");
    if (W->Phase == EWeavePhase::Drawing)
        Help = I.Sustained ? (I.Schools == I.First
                                  ? TEXT("RMB draw another shape or flick up / right / down / left    Q cancel")
                                  : TEXT("RMB flick left or right    Q cancel"))
                           : TEXT("Circle Tempest    Triangle Vector    Square Pyre    Diamond Frost    Finish with a "
                                  "straight flick "
                                  "   Fusion left / right");
    else if (W->Phase == EWeavePhase::Ready)
    {
        const FString Key = W->Rules.ConfirmKey == EKeys::LeftMouseButton
                                ? TEXT("LMB")
                                : W->Rules.ConfirmKey.GetDisplayName().ToString();
        Help = TEXT("Aim    ") + Key + TEXT(" cast    Q cancel");
        if (W->Rules.ShowReady && W->CanFire())
        {
            const float Left = FMath::Clamp((W->Until - Now) / FMath::Max(.01f, W->Until - W->Started), 0.f, 1.f);
            const float Flash = FMath::Clamp(1.f - (Now - W->Started) * 5, 0.f, 1.f);
            const auto C = FLinearColor::LerpUsingHSV(W->Rules.ReadyColor, White, Flash);
            const float CueY = Y * 1.39f;
            DrawRect(Ink, X - 108, CueY, 216, 31);
            DrawRect(C, X - 108 * Left, CueY + 28, 216 * Left, 3);
            Text(TEXT("READY    /    ") + Key + TEXT("   CAST"), X - 76, CueY + 5, C);
        }
    }
    else if (W->Phase == EWeavePhase::Finished)
        Help = W->Wins >= 2 ? TEXT("Victory     R rematch") : TEXT("Defeat     R rematch");
    else if (W->Phase == EWeavePhase::Casting || W->Phase == EWeavePhase::Constructing)
    {
        DrawRect(Ink, X - 123, Y + 57, 246, 12);
        DrawRect(Gold, X - 120, Y + 60,
                 240 * FMath::Clamp((Now - W->Started) / FMath::Max(.001f, W->Until - W->Started), 0.f, 1.f), 6);
    }
    if (W->Floating())
    {
        Text(FString::Printf(TEXT("FLIGHT    %s rise    %s descend"), *W->Rules.JumpKey.GetDisplayName().ToString(),
                             *W->Rules.DescendKey.GetDisplayName().ToString()),
             30, 183, Blue);
    }
    if (W->Phase == EWeavePhase::Ready && W->Active().Targeting == ESpellAim::Ground)
    {
        DrawDebugCircle(GetWorld(), W->TargetPoint(W->Active()), W->Active().Radius, 40, FColor::Green, false, -1, 0, 4,
                        FVector::ForwardVector, FVector::RightVector, false);
        Text(FString::Printf(TEXT("Range %.0f m"), W->Active().SpeedOrRange / 100), X - 52, Y + 33, Gold);
    }
    DrawRect(Ink, 0, Y * 2 - 39, X * 2, 39);
    Text(Help, 18, Y * 2 - 29, White);
}

AMageSandboxGameMode::AMageSandboxGameMode()
{
    HUDClass = AMageSandboxHUD::StaticClass();
    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> PreviewLook(
        TEXT("/Game/Art/AnimeInk/Environment/MI_Arena_DarkSlate.MI_Arena_DarkSlate"));
    PreviewEnvironmentMaterial = PreviewLook.Get();
}

void AMageSandboxGameMode::ApplyEnvironmentPreview(UWorld &World) const
{
    if (!bPaintPlaceholderSurfaces || !PreviewEnvironmentMaterial || !World.IsGameWorld())
    {
        return;
    }
    // Only replace the engine's unstyled placeholder material in the runtime sandbox.
    // Artist-selected materials, level transforms, and the source map are preserved.
    int32 PaintedSlots = 0;
    for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
    {
        UStaticMeshComponent *Mesh = Actor->GetStaticMeshComponent();
        if (!Mesh || !Mesh->GetStaticMesh())
        {
            continue;
        }
        for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
        {
            const UMaterialInterface *Material = Mesh->GetMaterial(Index);
            const FString Path = Material ? Material->GetPathName() : FString();
            if (!Material || Path == TEXT("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial") ||
                Path == TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial") ||
                Path == TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))
            {
                Mesh->SetMaterial(Index, PreviewEnvironmentMaterial);
                ++PaintedSlots;
            }
        }
    }
    UE_LOG(LogTemp, Display, TEXT("Anime ink sandbox preview assigned %d engine placeholder material slots."),
           PaintedSlots);
}

void AMageSandboxGameMode::RestartPlayer(AController *NewPlayer)
{
    if (IsValid(NewPlayer) && !NewPlayer->GetPawn() && !MustSpectate(Cast<APlayerController>(NewPlayer)))
    {
        for (TActorIterator<AMageMannyCharacter> Candidate(GetWorld()); Candidate; ++Candidate)
        {
            if (!Candidate->GetController() && Candidate->IsNetStartupActor())
            {
                NewPlayer->SetPawn(*Candidate);
                RestartPlayerAtTransform(NewPlayer, Candidate->GetActorTransform());
                return;
            }
        }
    }
    Super::RestartPlayer(NewPlayer);
}

void AMageSandboxGameMode::ResetPractice()
{
    for (TActorIterator<AMageSpellZone> Zone(GetWorld()); Zone; ++Zone)
    {
        if (!Zone->IsNetStartupActor())
        {
            Zone->Destroy();
        }
    }
    for (TActorIterator<AMageSpellProjectile> Projectile(GetWorld()); Projectile; ++Projectile)
    {
        Projectile->Destroy();
    }
    for (TActorIterator<AMageGravityField> Field(GetWorld()); Field; ++Field)
    {
        Field->Destroy();
    }
    for (TActorIterator<AMagePlayerState> Player(GetWorld()); Player; ++Player)
    {
        MageCombat::InterruptChannel(Player->GetPawn());
        RestoreResources(*Player->GetAbilitySystemComponent());
        Player->ClearProjectileMemory();
        if (const UMageSpellData *Primary = GetPrimarySpell())
        {
            Player->InitializeSecondaryDiscipline(Primary->Discipline);
        }
    }
    for (TActorIterator<AMagePracticeTarget> Target(GetWorld()); Target; ++Target)
    {
        RestoreResources(*Target->GetAbilitySystemComponent());
    }
}

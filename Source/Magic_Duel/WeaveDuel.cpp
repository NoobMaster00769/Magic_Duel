#include "GameFramework/PlayerInput.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "ArcaneWeaving.h"
#include "SpellWorld.h"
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
#include "Sound/SoundBase.h"

using Tech = ETechnique;
using PhaseType = EWeavePhase;
using Cmd = EWeaveCommand;

void UArcaneWeaving::HandleInput(float Dt)
{
    auto *PC = Cast<APlayerController>(Mage()->GetController());
    if (!PC)
        return;
    auto Press = [PC](FKey K) { return PC->WasInputKeyJustPressed(K); };
    // A reliable release can still be in flight when the next mouse press arrives.
    if (Ink.Serial > LocalInk.Serial || (Ink.Serial == LocalInk.Serial && Ink.Sustained) ||
        (Phase != PhaseType::Neutral && Phase != PhaseType::Drawing))
        PredictHold = false;
    if (Press(Rules.DrawKey) && Phase == PhaseType::Recovery && Until - Now() <= Rules.InputBuffer)
        BufferedDraw = Now() + Rules.InputBuffer;
    if (!PC->IsInputKeyDown(Rules.DrawKey))
        BufferedDraw = -1;
    if (Press(Rules.PracticeBotKey))
        Command(Cmd::Bot);
    if (Press(Rules.ResetKey))
    {
        Capturing = PredictHold = false;
        BufferedCast = BufferedDraw = -1;
        Command(Cmd::Rematch);
        return;
    }
    if (Press(Rules.LockKey))
        Command(Cmd::Lock);
    if (Floating())
    {
        const int Axis = int(PC->IsInputKeyDown(Rules.JumpKey)) - int(PC->IsInputKeyDown(Rules.DescendKey));
        if (Axis && Frozen <= Now() && Phase != PhaseType::Stagger)
            Mage()->AddMovementInput(FVector::UpVector, Axis);
    }
    else if (Press(Rules.JumpKey))
        Command(Cmd::Jump);
    if (Press(Rules.DodgeKey) || Press(Rules.CancelKey))
    {
        // Submit the last complete shape even when Shift lands before the RMB release.
        if (Press(Rules.DodgeKey) && Capturing && LocalInk.Schools && LocalInk.Finish == EFinish::None)
            FinishInk(Sequence, Stroke);
        Capturing = PredictHold = false;
        BufferedCast = BufferedDraw = -1;
        Command(Press(Rules.DodgeKey) ? Cmd::Dodge : Cmd::Cancel);
        return;
    }
    if (!Capturing && (Press(Rules.DrawKey) || BufferedDraw >= Now()) &&
        (Phase == PhaseType::Neutral || (Phase == PhaseType::Drawing && (Ink.Sustained || PredictHold))))
    {
        Capturing = true;
        MousePath = FVector2D::ZeroVector;
        NextSample = 0;
        BufferedDraw = -1;
        LocalBase = PredictHold ? LocalInk : (Phase == PhaseType::Drawing ? Ink : FInscriptionTrace{});
        PredictHold = false;
        LocalInk = LocalBase;
        LocalInk.Sustained = false;
        Stroke.Reset();
        Stroke.Add({0, 0});
        Sequence = FMath::Max(Ink.Serial, Sequence) + 1;
        LocalInk.Serial = Sequence;
        LocalInk.Facing = Mage()->GetControlRotation();
        if (LocalInk.Points.IsEmpty())
            LocalInk.Points = Stroke;
        BeginInk(Sequence);
    }
    if (Capturing)
    {
        if (Phase != PhaseType::Drawing && (Phase != PhaseType::Neutral || Ink.Serial == Sequence))
        {
            Capturing = false;
            return;
        }
        // Camera sensitivity and smoothing must not change the shape or minimum stroke size.
        const float X = PC->PlayerInput ? PC->PlayerInput->GetRawKeyValue(EKeys::MouseX) : 0.f;
        const float Y = PC->PlayerInput ? PC->PlayerInput->GetRawKeyValue(EKeys::MouseY) : 0.f;
        MousePath += FVector2D(X, Rules.InvertY ? -Y : Y);
        FIntPoint P(FMath::RoundToInt(MousePath.X), FMath::RoundToInt(MousePath.Y));
        auto &Points = Stroke;
        if (P != Points.Last())
        {
            if (Points.Num() >= 128)
            {
                TArray<FIntPoint> Shorter;
                for (int i = 0; i < Points.Num(); i += 2)
                    Shorter.Add(Points[i]);
                Shorter.Add(Points.Last());
                Points = MoveTemp(Shorter);
            }
            Points.Add(P);
            ReadStroke(LocalInk, LocalBase, Points);
        }
        if (!PC->IsInputKeyDown(Rules.DrawKey))
        {
            Capturing = false;
            PredictHold = !Mage()->HasAuthority() && LocalInk.Schools && LocalInk.Finish == EFinish::None;
            FinishInk(Sequence, Points);
            if (Press(Rules.ConfirmKey) && LocalInk.Finish != EFinish::None)
                BufferedCast = Now() + Rules.InputBuffer;
        }
        else if (Now() >= NextSample)
        {
            PreviewInk(Sequence, Points);
            NextSample = Now() + .06f;
        }
        return;
    }
    if (Phase == PhaseType::Constructing && Press(Rules.ConfirmKey) && Until - Now() <= Rules.InputBuffer)
        BufferedCast = Now() + Rules.InputBuffer;
    if (Phase == PhaseType::Drawing)
    {
        if (Press(Rules.ConfirmKey) && LocalInk.Finish != EFinish::None)
            BufferedCast = Now() + Rules.InputBuffer;
        return;
    }
    if (Phase != PhaseType::Constructing && Phase != PhaseType::Ready)
        BufferedCast = -1;
    bool AimHeld = PC->IsInputKeyDown(EKeys::LeftControl);
    if (ManualHeld != AimHeld)
    {
        ManualHeld = AimHeld;
        Command(Cmd::Manual, AimHeld);
    }
    if (Phase == PhaseType::Ready && (Press(Rules.ConfirmKey) || BufferedCast >= Now()))
    {
        BufferedCast = -1;
        Command(Cmd::Confirm);
    }
    else if (Phase == PhaseType::Neutral && Press(Rules.ConfirmKey))
        Command(Cmd::Shard);
    if (Locked && Rival && !AimHeld && !HiddenBySteam())
    {
        auto R = (Rival->GetActorLocation() - Mage()->GetActorLocation()).Rotation();
        R.Pitch -= 6;
        PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), R, Dt, 10));
    }
}
bool UArcaneWeaving::HiddenBySteam() const
{
    return Blind > Now() || (Other() && Other()->Blind > Now());
}
FVector UArcaneWeaving::Aim() const
{
    auto P = Mage()->GetActorLocation();
    if (Active().Targeting != ESpellAim::Direction && (Locked || Bot) && Rival && !Manual && !HiddenBySteam())
        return (Rival->GetActorLocation() - P).GetSafeNormal();
    FVector Eye;
    FRotator Rot;
    Mage()->GetActorEyesViewPoint(Eye, Rot);
    if (auto *PC = Cast<APlayerController>(Mage()->GetController()))
        PC->GetPlayerViewPoint(Eye, Rot);
    FHitResult Hit;
    FVector Far = Eye + Rot.Vector() * 6000;
    const FCollisionQueryParams AimQuery(NAME_None, false, Mage());
    if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Far, ECC_Visibility, AimQuery))
    {
        // A third-person camera can be outside the cage. Don't aim back at
        // the wall behind the fighter when lining up an exit manually.
        const auto* Ring = Cast<AWeaveForm>(Hit.GetActor());
        if (Ring && !Ring->IceHP.IsEmpty() && FVector::DotProduct(Hit.ImpactPoint-P,Rot.Vector()) <= 0)
        {
            if (GetWorld()->LineTraceSingleByChannel(Hit, P, Far, ECC_Visibility, AimQuery))
                Far = Hit.ImpactPoint;
        }
        else
            Far = Hit.ImpactPoint;
    }
    return (Far - P).GetSafeNormal();
}
FVector UArcaneWeaving::TargetPoint(const FTechnique &T) const
{
    FVector P = Mage()->GetActorLocation();
    if (T.Targeting == ESpellAim::Self)
        return P;
    FVector D = Aim();
    bool Assist = (Locked || Bot) && Rival && !Manual && !HiddenBySteam();
    FVector To = Assist ? Rival->GetActorLocation() - P : D * T.SpeedOrRange;
    if (!Assist && D.Z < -.01f)
        To = D * FMath::Min((double)T.SpeedOrRange, 90 / -D.Z);
    FVector Goal = P + To.GetClampedToMaxSize(T.SpeedOrRange);
    if (T.Form == EWeaveForm::Ground && T.Id != Tech::MeteorForge)
    {
        FHitResult Cover;
        FCollisionQueryParams Check(SCENE_QUERY_STAT(GroundCover), false, Mage());
        Check.AddIgnoredActor(Rival);
        if (GetWorld()->LineTraceSingleByChannel(Cover,P,Goal,ECC_Visibility,Check))
            Goal = Cover.ImpactPoint + Cover.ImpactNormal * 12;
    }
    FHitResult Hit;
    FCollisionQueryParams Params(NAME_None, false, Mage());
    Params.AddIgnoredActor(Rival);
    if (GetWorld()->LineTraceSingleByChannel(Hit, Goal + FVector(0, 0, 120), Goal - FVector(0, 0, 2500), ECC_Visibility,
                                             Params))
        Goal = Hit.ImpactPoint + FVector(0, 0, 8);
    return Goal;
}
void UArcaneWeaving::SpawnBot()
{
    APlayerStart *Best = nullptr;
    float Dist = 0;
    for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
        if (It->GetDistanceTo(Mage()) > Dist)
        {
            Best = *It;
            Dist = Best->GetDistanceTo(Mage());
        }
    if (!Best || Dist < 150)
        return;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
    auto *Enemy =
        GetWorld()->SpawnActor<AMageCharacter>(AMageCharacter::StaticClass(), Best->GetActorTransform(), Params);
    if (!Enemy)
        return;
    // SpawnActor has already passed the controllerless movement initialization in ACharacter.
    Enemy->GetCharacterMovement()->bRunPhysicsWithNoController = true;
    Enemy->GetCharacterMovement()->SetDefaultMovementMode();
    Enemy->Weaving->Bot = true;
    Enemy->SetPlayerState(GetWorld()->SpawnActor<AMagePlayerState>());
    Rival = Enemy;
    Enemy->Weaving->Rival = Mage();
    Locked = true;
    ResetRound(true);
    Other()->ResetRound(true);
}
void UArcaneWeaving::Think()
{
    if (!Rival || Phase != PhaseType::Neutral)
        return;
    float D = Mage()->GetDistanceTo(Rival);
    if (Other() && Other()->Phase == PhaseType::Casting && FMath::FRand() < .45f && Now() > DodgeEnd)
    {
        Command(Cmd::Dodge);
        return;
    }
    Current = D < 400                 ? Tech::Repulse
              : FMath::FRand() < .34f ? Tech::Eruption
              : FMath::FRand() < .6f  ? Tech::IceLance
                                      : Tech::ArcBolt;
    if (Ends[(int)Current] > Now() || Mana() < Active().Cost)
        return;
    BeginInk(Ink.Serial + 1);
}
void UArcaneWeaving::ResetRound(bool NewMatch)
{
    if (!ASC())
        return;
    for (TActorIterator<AWeaveForm> It(GetWorld()); It; ++It)
        if (It->Source == this)
            It->Destroy();
    ReturnUntil = WallCheckUntil = SlipUntil = NextBurn = NextForceWake = NextSpark = 0;
    for (TActorIterator<AMageReactiveProp> It(GetWorld()); It; ++It) It->ResetProp();
    UpdateStrokes(true);
    Feedback.Reset();
    if (NewMatch)
        Wins = 0;
    Mage()->CancelSpellPresentation(FGameplayTag::RequestGameplayTag(Active().AnimationTag, false));
    auto *Move = Mage()->GetCharacterMovement();
    Move->RemoveRootMotionSource(TEXT("SpellPush"));
    ReactionStart = LastImpactAt = -10;
    LastImpactSpell = ETechnique::Count;
    Move->RemoveRootMotionSource(TEXT("MageGroundedDodge"));
    Move->RemoveRootMotionSource(TEXT("StormLift"));
    Move->StopMovementImmediately();
    Mage()->StopJumping();

    Mage()->SetActorTransform(Home, false, nullptr, ETeleportType::TeleportPhysics);
    ASC()->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(MageTags::DodgeInvulnerable));
    ASC()->SetNumericAttributeBase(UMageCombatAttributes::GetHealthAttribute(),
                                   ASC()->GetNumericAttribute(UMageCombatAttributes::GetMaxHealthAttribute()));
    ASC()->SetNumericAttributeBase(UMageCombatAttributes::GetManaAttribute(),
                                   ASC()->GetNumericAttribute(UMageCombatAttributes::GetMaxManaAttribute()));
    Ends.Init(0, Rules.Techniques.Num());
    Chill = Frozen = Blind = Flight = FloatEnd = Charge = DodgeEnd = MotionEnd = OrbitEnd = 0;
    WasAir = false;
    Shards = 0;
    LastSpend = -10;
    Enter(Other() ? PhaseType::Countdown : PhaseType::Neutral, Rules.Countdown);
    if (!Other())
        if (auto *Sandbox = GetWorld()->GetAuthGameMode<AMageSandboxGameMode>())
            Sandbox->ResetPractice();
}
void UArcaneWeaving::UpdateRound()
{
    if (Phase == PhaseType::Countdown)
    {
        if (Now() >= Until)
            Enter(PhaseType::Neutral);
        return;
    }
    if (Phase == PhaseType::Finished || !Other() || !Other()->ASC())
        return;
    if (Health() <= 0 || Other()->Health() <= 0)
    {
        auto *Opp = Other();
        if (Health() > 0)
            ++Wins;
        else if (Opp->Health() > 0)
            ++Opp->Wins;
        if (Wins >= 2 || Opp->Wins >= 2)
        {
            Enter(PhaseType::Finished);
            Opp->Enter(PhaseType::Finished);
            for (TActorIterator<AWeaveForm> It(GetWorld()); It; ++It)
                It->Destroy();
        }
        else
        {
            ResetRound(false);
            Opp->ResetRound(false);
        }
    }
}
FString UArcaneWeaving::Status() const
{
    FString S = StaticEnum<EWeavePhase>()->GetNameStringByValue((int64)Phase);
    if (Phase == PhaseType::Drawing && Ink.Sustained)
        S = TEXT("Sustained");
    if (Phase == PhaseType::Casting || Phase == PhaseType::Constructing || Phase == PhaseType::Ready)
        S += TEXT("  ") + Active().Label;
    if (Until > Now())
        S += FString::Printf(TEXT(" %.1fs"), Until - Now());
    if (Chill > Now())
        S += TEXT("  CHILL");
    if (Frozen > Now())
        S += TEXT("  FROZEN");
    if (Blind > Now())
        S += TEXT("  VEIL");
    if (Charge > Now())
        S += TEXT("  CHARGED");
    if (Flight > Now() || FloatEnd > Now())
        S += TEXT("  AIR");
    if (Shards)
        S += FString::Printf(TEXT("  %d shards"), Shards);
    return S;
}

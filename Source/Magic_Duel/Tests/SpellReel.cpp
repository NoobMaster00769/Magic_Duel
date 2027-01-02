#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "../ArcaneWeaving.h"
#include "../MageCharacter.h"
#include "../MageCombatAttributes.h"
#include "../MageCombatEffect.h"
#include "../MageSandbox.h"
#include "AbilitySystemComponent.h"
#include "Editor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "../InkRendererTools.h"
#include "../MageSpellVfx.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraSystemInstanceController.h"
#include "NiagaraEmitterInstance.h"
#include "Materials/MaterialInterface.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "InputKeyEventArgs.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "PlayInEditorDataTypes.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealClient.h"
#include "Slate/SceneViewport.h"
#include "Engine/GameViewportClient.h"
#include "Misc/FileHelper.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpellReel, "MagicDuel.Art.SpellReel",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSpellReel::RunTest(const FString &Parameters)
{
    auto *Settings = DuplicateObject(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
    Settings->SetPlayNetMode(PIE_Standalone);
    Settings->SetPlayNumberOfClients(1);
    Settings->SetRunUnderOneProcess(true);
    FRequestPlaySessionParams Request;
    Request.EditorPlaySettings = Settings;
    Request.GlobalMapOverride = TEXT("/Game/Tests/L_MageSandbox");
    Request.bAllowOnlineSubsystem = false;
    GEditor->RequestPlaySession(Request);
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand(
        [this, Index = 0, Frame = -2, Shot = 0, Returned = false, Vapor = false, PeakLinks = 0, InitialHP = FVector2D::ZeroVector, Cage = TWeakObjectPtr<AWeaveForm>(), StartAt = FVector::ZeroVector, Travel = 0., Rise = 0., RainLayers = 0, SawBody = false, SawSky = false, ChainHop = false, SawChannel = false, SawJump = false, Wait = 0.f, Deadline = FPlatformTime::Seconds() + 600]() mutable {
            if (FPlatformTime::Seconds() > Deadline)
            {
                AddError(TEXT("Reel timeout"));
                return true;
            }
            UWorld *World = GEditor->PlayWorld;
            auto *PC = World ? World->GetFirstPlayerController() : nullptr;
            auto *M = PC ? Cast<AMageCharacter>(PC->GetPawn()) : nullptr;
            if (!M || !M->GetAbilitySystemComponent() || World->GetTimeSeconds() < 1 ||
                FScreenshotRequest::IsScreenshotRequested())
                return false;
            auto *W = M->Weaving.Get();
            const bool Film = FParse::Param(FCommandLine::Get(), TEXT("FilmCasts"));
            const bool Tempest = Film && FParse::Param(FCommandLine::Get(),TEXT("TempestReview"));
            const bool DuelShot = Tempest && (Index==int(ETechnique::ArcBolt) || Index==int(ETechnique::IceLance));
            const bool Route = Tempest && (Index==int(ETechnique::ChainDischarge) || Index==int(ETechnique::GlacialPrison));
            const bool Clash = Film && FParse::Param(FCommandLine::Get(),TEXT("ClashReview")) &&
                (Index==int(ETechnique::Repulse) || Index==int(ETechnique::IceLance));
            const bool Breach = Film && FParse::Param(FCommandLine::Get(), TEXT("BreachReview")) &&
                (Index==int(ETechnique::Shatter) || Index==int(ETechnique::Fireball));
            const bool Review = Film && FParse::Param(FCommandLine::Get(), TEXT("ForceReview"));
            const bool Chain = Film && FParse::Param(FCommandLine::Get(), TEXT("ChainReview"));
            const bool FlightReview = Film && FParse::Param(FCommandLine::Get(), TEXT("FlightReview"));
            const bool DiveReview = Film && FParse::Param(FCommandLine::Get(), TEXT("DiveReview"));
            const bool Plasma = Film && FParse::Param(FCommandLine::Get(), TEXT("PlasmaReview"));
            const bool Nova = Film && FParse::Param(FCommandLine::Get(), TEXT("NovaReview"));
            const bool Cryo = Film && FParse::Param(FCommandLine::Get(), TEXT("CryoReview"));
            const bool Circuit = Film && FParse::Param(FCommandLine::Get(), TEXT("CircuitReview"));
            if (Circuit && Frame == -2)
                Index = int(ETechnique::FrozenCircuit);
            if (Cryo && Frame == -2)
                Index = int(ETechnique::CryoDischarge);
            if (Nova && Frame == -2)
                Index = int(ETechnique::Supernova);
            if (Plasma && Frame == -2)
                Index = int(ETechnique::PlasmaLance);
            if (DiveReview && Frame == -2)
                Index = int(ETechnique::ThunderDive);
            if (FlightReview && Frame == -2)
                Index = int(ETechnique::Stormflight);
            if (Chain && Frame == -2)
                Index = int(ETechnique::ChainDischarge);
            const bool Frost = Film && FParse::Param(FCommandLine::Get(), TEXT("FrostAttacks"));
            const bool SteamReview = Film && FParse::Param(FCommandLine::Get(), TEXT("SteamReview"));
            if (SteamReview && Frame == -2)
                Index = int(ETechnique::SteamVeil);
            const bool PrisonReview = Film && FParse::Param(FCommandLine::Get(), TEXT("PrisonReview"));
            if (PrisonReview && Frame == -2)
                Index = int(ETechnique::GlacialPrison);
            const bool Arsenal = Film && FParse::Param(FCommandLine::Get(), TEXT("OrbitReview"));
            if (Arsenal && Frame == -2)
                Index = int(ETechnique::OrbitArsenal);
            const bool Rush = Film && FParse::Param(FCommandLine::Get(), TEXT("RushReview"));
            if (Rush && Frame == -2)
                Index = int(ETechnique::CometRush);
            const bool Meteor = Film && FParse::Param(FCommandLine::Get(), TEXT("MeteorReview"));
            if (Meteor && Frame == -2)
                Index = int(ETechnique::MeteorForge);
            if (Frost && Frame == -2)
                Index = int(ETechnique::IceLance);
            const bool Movement = !Frost && Film && FParse::Param(FCommandLine::Get(), TEXT("MovementReview"));
            if (Film && Frame >= 0)
            {
                if (Route || DuelShot)
                {
                    auto* Sender = Index==int(ETechnique::GlacialPrison) || Index==int(ETechnique::IceLance)
                        ? W->Other() : W;
                    const FName Tag = Route ? TEXT("IceCurrent") : TEXT("ArcIntercept");
                    PeakLinks = FMath::Max(PeakLinks,Sender->Mage()->GetComponentsByTag(UNiagaraComponent::StaticClass(),Tag).Num());
                    if (Route && Index==int(ETechnique::ChainDischarge) && Shot==21)
                    {
                        W->Command(EWeaveCommand::Confirm);
                        Wait = W->Until+1.82f;
                    }
                    if (Route && Index==int(ETechnique::GlacialPrison) && Shot==41)
                    {
                        Sender->Locked = true;
                        Sender->Current = ETechnique::ArcBolt;
                        Sender->Enter(EWeavePhase::Ready,2);
                        Sender->Command(EWeaveCommand::Confirm);
                        Wait = W->Now()+1.45f;
                    }
                }
                if (Clash)
                {
                    if (Index==int(ETechnique::Repulse))
                    {
                        for (TActorIterator<AWeaveForm> It(World); It; ++It)
                        {
                            if (It->Kind!=EFormKind::Bolt || It->Id!=ETechnique::Fireball) continue;
                            if (W->Phase==EWeavePhase::Ready && It->GetDistanceTo(M)<900)
                            {
                                W->Command(EWeaveCommand::Confirm);
                                Wait = W->Until+2.f;
                            }
                            Returned |= It->Reflected && It->Source==W &&
                                FVector::DotProduct(It->Velocity,W->Rival->GetActorLocation()-M->GetActorLocation())>0;
                        }
                    }
                    else if (!Vapor)
                        for (TObjectIterator<UNiagaraComponent> It; It; ++It)
                            if (It->GetWorld()==World && It->ComponentHasTag(TEXT("ProjectileSteam")))
                            {
                                Vapor = true;
                                break;
                            }
                }
                if (Breach && Cage.IsValid())
                {
                    if (Shot == 27)
                    {
                        W->Command(EWeaveCommand::Confirm);
                        TestTrue(TEXT("Breach cast started"), W->Phase == EWeavePhase::Casting);
                        Wait = W->Until+2.12f;
                    }
                    if (Cage->BrokenIce && Shot>45)
                    {
                        const int32 I = FMath::CountTrailingZeros(Cage->BrokenIce);
                        const FVector Exit = FRotator(0,360.f*I/Cage->IceHP.Num(),0).Vector();
                        if (FVector::Dist2D(M->GetActorLocation(),Cage->GetActorLocation()) < Cage->Radius+145)
                            M->AddMovementInput(Exit);
                    }
                    auto* Arm = M->FindComponentByClass<USpringArmComponent>();
                    Arm->TargetOffset = (Cage->GetActorLocation()+FVector(0,0,98)-M->GetActorLocation())*.58;
                }
                if (Review)
                {
                    const FVector Shift = W->Rival->GetActorLocation() - StartAt;
                    Travel = FMath::Max(Travel, Shift.Size2D());
                    Rise = FMath::Max(Rise, Shift.Z);
                    if (auto* Arm = M->FindComponentByClass<USpringArmComponent>(); Arm && Index != 10)
                    {
                        const FVector Gap = W->Rival->GetActorLocation() - M->GetActorLocation();
                        Arm->TargetOffset = FVector(Gap.X * .53, Gap.Y * .53, 55);
                    }
                }
                if (Index == int(ETechnique::MeteorForge) && RainLayers != 31)
                {
                    for (TObjectIterator<UNiagaraComponent> It; It; ++It)
                    {
                        if (It->GetWorld() != World || It->GetAsset() != W->Def(ETechnique::MeteorForge).Travel.Get())
                            continue;
                        auto Controller = It->GetSystemInstanceController();
                        if (!Controller)
                            continue;
                        Controller->WaitForConcurrentTickAndFinalize(false);
                        if (auto *Sim = Controller->GetSystemInstance_Unsafe())
                        {
                            int Layer = 0;
                            for (auto &Emitter : Sim->GetEmitters())
                            {
                                if (Layer < 5 && Emitter->GetNumParticles() > 0 && !(RainLayers & (1 << Layer)))
                                {
                                    RainLayers |= 1 << Layer;
                                    UE_LOG(LogTemp, Display, TEXT("Rain layer %d spawned %d"), Layer, Emitter->GetNumParticles());
                                }
                                ++Layer;
                            }
                        }
                    }
                }
                if (Chain)
                {
                    const auto Parts = M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("ChainRibbon"));
                    SawChannel |= !Parts.IsEmpty();
                    for (const auto* Part : Parts)
                        SawJump |= Part->ComponentHasTag(TEXT("ChainJump"));
                }
                auto *Viewport = World->GetGameViewport()->Viewport;
                TArray<FColor> Pixels;
                const auto Size = Viewport->GetSizeXY();
                const auto Path = FPaths::ProjectSavedDir() /
                    (SteamReview ? TEXT("SteamReview") : PrisonReview ? TEXT("PrisonReview") : Arsenal ? TEXT("OrbitReview") : Rush ? TEXT("RushReview") : Meteor ? TEXT("ForgeReview") : Circuit ? TEXT("CircuitReview") : Cryo ? TEXT("CryoReview") : Nova ? TEXT("NovaReview") : Plasma ? TEXT("PlasmaReview") : DiveReview ? TEXT("DiveReview") : FlightReview ? TEXT("FlightReview") : Chain ? TEXT("ChainReview") : Movement ? TEXT("MotionReview") : TEXT("Reels")) /
                    FString::Printf(TEXT("%02d_%04d.bgra"), Chain && ChainHop ? 3 : Index+1, Shot++);
                if (!Viewport->ReadPixels(Pixels) || Pixels.Num() != Size.X * Size.Y ||
                    !FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()),
                                                  Pixels.Num()*sizeof(FColor)), *Path))
                {
                    AddError(TEXT("Viewport capture failed"));
                    return true;
                }
                if (Shot == 1)
                    UE_LOG(LogTemp, Display, TEXT("Film %d %dx%d"), Index+1, Size.X, Size.Y);
                if (Rush)
                {
                    SawBody |= W->PlasmaHeat.IsValid() && W->PlasmaCurrent.IsValid();
                    SawChannel |= W->CometWake.IsValid() && W->CometWake->IsActive();
                }
                if (Meteor)
                {
                    SawBody |= W->PlasmaHeat.IsValid() && W->PlasmaCurrent.IsValid();
                    for (TActorIterator<AWeaveForm> It(World); It; ++It)
                        if (It->Id == ETechnique::MeteorForge)
                            SawSky |= It->GetComponentsByTag(UStaticMeshComponent::StaticClass(),TEXT("ForgeFragment")).Num() > 1;
                }
                if (Circuit)
                {
                    SawBody |= W->PlasmaCurrent.IsValid() && W->AuraMask == 8 && W->ChargeOverlay != nullptr;
                    for (TActorIterator<AWeaveForm> It(World); It; ++It)
                        if (It->Id == ETechnique::FrozenCircuit)
                        {
                            SawSky |= !It->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("CircuitPulse")).IsEmpty();
                            if (!SawJump && SawSky)
                            {
                                SawJump = true;
                                const FVector From = It->GetActorLocation()+FVector::UpVector*95.;
                                FCollisionQueryParams Q(NAME_None,false,M);
                                Q.AddIgnoredActor(W->Rival.Get());
                                for (int j=0; j<40; ++j)
                                {
                                    FHitResult Hit;
                                    World->SweepSingleByChannel(Hit,From,From+FRotator(0,9*j,0).Vector()*It->Radius*1.3,
                                        FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(35.f,86.f),Q);
                                    SawJump &= Hit.GetActor()==*It;
                                }
                            }
                            SawChannel |= !It->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("CircuitIce")).IsEmpty()
                                && !It->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("CircuitIdle")).IsEmpty();
                        }
                }
                if (Cryo)
                {
                    SawBody |= W->PlasmaCurrent.IsValid() && W->AuraMask == 8 && W->ChargeOverlay != nullptr;
                    SawSky |= !M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("CryoCurrent")).IsEmpty();
                    SawChannel |= !M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("CryoIce")).IsEmpty();
                }
                if (Nova)
                {
                    SawBody |= W->PlasmaHeat.IsValid() && W->PlasmaHeat->GetAsset() == W->FlameBody && W->PlasmaCurrent.IsValid()
                        && W->ChargeOverlay && W->AuraMask == 4;
                    SawSky |= !M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("NovaStrike")).IsEmpty();
                    SawChannel |= !M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("NovaBranch")).IsEmpty();
                }
                if (Plasma)
                {
                    SawBody |= W->PlasmaHeat.IsValid() && W->PlasmaCurrent.IsValid();
                    SawSky |= !M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("PlasmaHit")).IsEmpty();
                    for (TActorIterator<AWeaveForm> It(World); It; ++It)
                        if (It->Id == ETechnique::PlasmaLance)
                            SawChannel |= It->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("PlasmaRail")).Num() == 4;
                }
                if (DiveReview)
                {
                    SawBody |= W->DiveBody.IsValid() && W->DiveBody->IsActive();
                    SawSky |= !M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("DiveColumn")).IsEmpty();
                    SawChannel |= !M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("DiveFork")).IsEmpty();
                }
                if (FlightReview)
                {
                    SawBody |= W->StormBody.IsValid() && W->StormBody->IsActive();
                    SawSky |= !M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("StormSky")).IsEmpty();
                    if (Shot > 40 && Shot < 193)
                    {
                        M->AddMovementInput(M->GetActorRightVector(), Shot < 85 || Shot > 156 ? .85f : -.85f);
                        M->AddMovementInput(M->GetActorForwardVector(), .34f);
                    }
                }
                else if (Index == 16 && Shot >= 36 && Shot < 68)
                    M->AddMovementInput(M->GetActorRightVector(), Shot < 52 ? .64f : -.64f);
                if (SteamReview)
                {
                    bool Active = false;
                    for (TActorIterator<AWeaveForm> It(World); It; ++It)
                        if (It->Id == ETechnique::SteamVeil)
                        {
                            Active = true;
                            auto Lit = [&](FName Tag) {
                                for (auto* FX : It->GetComponentsByTag(UNiagaraComponent::StaticClass(),Tag))
                                    if (FX->IsActive())
                                        return true;
                                return false;
                            };
                            SawBody |= Lit(TEXT("VeilIce")) && !Lit(TEXT("VeilFire"));
                            SawSky |= SawBody && Lit(TEXT("VeilFire")) && Lit(TEXT("VeilIce"));
                            SawChannel |= SawSky && Lit(TEXT("VeilCloud")) && !Lit(TEXT("VeilIce"));
                        }
                    if (W->Now() >= Wait)
                    {
                        TestTrue(TEXT("Ice, ignition and sustained steam in sequence"),SawBody && SawSky && SawChannel);
                        TestTrue(TEXT("Veil expires"),!Active);
                        UE_LOG(LogTemp, Display, TEXT("Steam frames %d"),Shot);
                        return true;
                    }
                }
                if (PrisonReview)
                {
                    bool Active = false;
                    SawBody |= W->ArsenalWind.IsValid();
                    for (TActorIterator<AWeaveForm> It(World); It; ++It)
                        if (It->Id == ETechnique::GlacialPrison)
                        {
                            Active = true;
                            SawSky |= !It->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("PrisonSnow")).IsEmpty();
                            SawChannel |= It->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("PrisonIce")).Num() >= 8;
                            if (!SawJump && SawSky)
                            {
                                SawJump = true;
                                const FVector From = It->GetActorLocation()+FVector::UpVector*95.;
                                FCollisionQueryParams Q(NAME_None,false,M);
                                Q.AddIgnoredActor(W->Rival.Get());
                                for (int j=0; j<40; ++j)
                                {
                                    FHitResult Hit;
                                    World->SweepSingleByChannel(Hit,From,From+FRotator(0,9*j,0).Vector()*It->Radius*1.3,
                                        FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(35.f,86.f),Q);
                                    SawJump &= Hit.GetActor()==*It;
                                }
                            }
                        }
                    if (W->Now() >= Wait)
                    {
                        TestTrue(TEXT("Blizzard charge, snow and walls"),SawBody && SawSky && SawChannel);
                        TestTrue(TEXT("Prison blocks and expires"),SawJump && !Active);
                        UE_LOG(LogTemp, Display, TEXT("Prison frames %d"),Shot);
                        return true;
                    }
                }
                if (Arsenal)
                {
                    SawBody |= W->ArsenalWind.IsValid() && W->ArsenalGusts.Num()==3 && W->Shards == W->Rules.OrbitCount;
                    for (TActorIterator<AWeaveForm> It(World); It; ++It)
                        if (It->Id == ETechnique::OrbitArsenal)
                            SawChannel |= !It->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("ArsenalLance")).IsEmpty();
                    SawSky |= !M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("ArsenalFracture")).IsEmpty();
                    if (Shot > 48 && Shot < 93)
                        M->AddMovementInput(M->GetActorRightVector(), Shot < 70 ? .58f : -.58f);
                    if (Shot == 132 || Shot == 181 || Shot == 225)
                        W->Command(EWeaveCommand::Shard);
                    if (W->Now() >= Wait)
                    {
                        TestTrue(TEXT("Arsenal wind and full set"),SawBody);
                        TestTrue(TEXT("Arsenal lance and ice contact"),SawChannel && SawSky);
                        TestTrue(TEXT("Arsenal spent and wind released"),W->Shards==0 && !W->ArsenalWind.IsValid() && W->ArsenalGusts.IsEmpty());
                        UE_LOG(LogTemp, Display, TEXT("Orbit frames %d"), Shot);
                        return true;
                    }
                }
                else if (Index == 24 && Shot == 33)
                    W->Command(EWeaveCommand::Shard);
                if (W->Now() < Wait)
                    return false;
                if (Cryo)
                {
                    TestTrue(TEXT("Frost body with current"), SawBody);
                    TestTrue(TEXT("Ice and discharge present"), SawSky && SawChannel);
                    TestTrue(TEXT("Cryo current released"), !W->PlasmaCurrent.IsValid() &&
                        M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("CryoCurrent")).IsEmpty());
                    UE_LOG(LogTemp, Display, TEXT("Cryo frames %d"), Shot);
                    return true;
                }
                if (Rush)
                {
                    TestTrue(TEXT("Comet fire and wind with wake"), SawBody && SawChannel);
                    TestTrue(TEXT("Comet contact and cleanup"), W->HitDash && !W->CometWake.IsValid());
                    UE_LOG(LogTemp, Display, TEXT("Rush frames %d"), Shot);
                    return true;
                }
                if (Circuit)
                {
                    TestTrue(TEXT("Circuit pawn barrier covers rim"), SawJump);
                    TestTrue(TEXT("Frozen charge, ice conductors, idle and discharge"), SawBody && SawChannel && SawSky);
                    for (TActorIterator<AWeaveForm> It(World); It; ++It)
                        TestTrue(TEXT("Circuit expired"), It->Id != ETechnique::FrozenCircuit);
                    UE_LOG(LogTemp, Display, TEXT("Circuit frames %d"), Shot);
                    return true;
                }
                if (Nova)
                {
                    TestTrue(TEXT("Supernova body, sky and branches"), SawBody && SawSky && SawChannel);
                    TestTrue(TEXT("Nova cleared"), !W->PlasmaHeat.IsValid() && !W->PlasmaCurrent.IsValid() &&
                        M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("NovaStrike")).IsEmpty() &&
                        M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("NovaBranch")).IsEmpty());
                    UE_LOG(LogTemp, Display, TEXT("Nova frames %d"), Shot);
                    return true;
                }
                if (Plasma)
                {
                    TestTrue(TEXT("Fire and lightning charge"), SawBody);
                    TestTrue(TEXT("Both converging lightning channels"), SawChannel);
                    TestTrue(TEXT("Plasma discharge"), SawSky);
                    TestTrue(TEXT("Charge and impact finished"), !W->PlasmaHeat.IsValid() && !W->PlasmaCurrent.IsValid() &&
                        M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("PlasmaHit")).IsEmpty());
                    UE_LOG(LogTemp, Display, TEXT("Plasma frames %d"), Shot);
                    return true;
                }
                if (DiveReview)
                {
                    TestTrue(TEXT("Charged dive, column and ground discharge"), SawBody && SawSky && SawChannel);
                    TestTrue(TEXT("Dive lightning released"), !W->DiveBody.IsValid() &&
                        M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("DiveColumn")).IsEmpty() &&
                        M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("DiveFork")).IsEmpty());
                    UE_LOG(LogTemp, Display, TEXT("Dive frames %d"), Shot);
                    return true;
                }
                if (FlightReview)
                {
                    TestTrue(TEXT("Body lightning and sky strikes visible"), SawBody && SawSky);
                    TestTrue(TEXT("Stormflight aura ended"), !W->StormVisible && !W->StormBody.IsValid());
                    UE_LOG(LogTemp, Display, TEXT("Storm frames %d"), Shot);
                    return true;
                }
                if (Index == int(ETechnique::MeteorForge))
                    TestEqual(TEXT("Flame, wake, smoke, embers and air produced particles"), RainLayers, 31);
                if (Meteor)
                {
                    TestTrue(TEXT("Forge fire, wind and secondary rocks"), SawBody && SawSky);
                    UE_LOG(LogTemp, Display, TEXT("Forge frames %d"), Shot);
                }
                if (Index != 28 && !TestTrue(TEXT("Cast released"), W->Ends[Index] > W->Now()))
                    return true;
                if (Chain)
                {
                    TestTrue(TEXT("Visible Chain Discharge ribbon components"), SawChannel);
                    TestEqual(TEXT("Relay only after hitting a conductor"), SawJump, ChainHop);
                    UE_LOG(LogTemp, Display, TEXT("Chain take %d frames %d jump %d"), ChainHop ? 3 : 2, Shot, SawJump);
                    if (ChainHop)
                        return true;
                    ChainHop = true;
                    SawChannel = false;
                    Shot = 0;
                    Frame = -1;
                    Wait = W->Now() + .36f;
                    return false;
                }
                if (Review)
                {
                    UE_LOG(LogTemp, Display, TEXT("Contact %d opponent HP %.0f response %d travel %.1f rise %.1f"),
                        Index+1, W->Other()->Health(), int(W->Other()->LastImpactSpell), Travel, Rise);
                    const auto& Profile = W->Impacts->Responses.FindChecked(ETechnique(Index));
                    const auto& Technique = W->Def(ETechnique(Index));
                    if (Technique.Damage > 0)
                    {
                        TestTrue(*FString::Printf(TEXT("%s hit the target"), *Technique.Label),
                            W->Other()->LastImpactSpell == Technique.Id);
                        if ((Technique.Force + Profile.Push) * Profile.ForceScale * Profile.PushSeconds > 15)
                            TestTrue(*FString::Printf(TEXT("%s moved the target"), *Technique.Label), Travel > 1);
                        if (Profile.Lift >= 150)
                            TestTrue(*FString::Printf(TEXT("%s launched the target"), *Technique.Label), Rise > 1);
                    }
                    SawJump = false;
                }
                if (Route || DuelShot)
                {
                    UE_LOG(LogTemp,Display,TEXT("Tempest review %d links %d HP %.0f %.0f"),Index+1,PeakLinks,W->Health(),W->Other()->Health());
                    TestTrue(TEXT("Linked lightning channels visible"),PeakLinks>=3);
                    if (DuelShot)
                        TestTrue(TEXT("Interception prevented both direct hits"),W->Health()==InitialHP.X && W->Other()->Health()==InitialHP.Y);
                }
                if (Clash || Route || DuelShot)
                {
                    if (Clash && Index==int(ETechnique::Repulse))
                        TestTrue(TEXT("Fireball returned and hit its caster"),Returned &&
                            W->Other()->LastImpactSpell==ETechnique::Fireball && W->Health()==InitialHP.X && W->Other()->Health()<InitialHP.Y);
                    else if (Clash)
                        TestTrue(TEXT("Steam intercept leaves both fighters unharmed"),Vapor &&
                            W->Health()==InitialHP.X && W->Other()->Health()==InitialHP.Y);
                    auto* Arm = M->FindComponentByClass<USpringArmComponent>();
                    Arm->TargetOffset = FVector::ZeroVector;
                    Arm->SetAbsolute(false,false,false);
                    Arm->bUsePawnControlRotation = Arm->bDoCollisionTest = true;
                    Arm->TargetArmLength = 469;
                }
                if (Breach)
                {
                    TestTrue(TEXT("Walked through breach while other pillars remain"), Cage.IsValid() &&
                        FMath::CountBits(Cage->BrokenIce)==1 &&
                        FVector::Dist2D(M->GetActorLocation(),Cage->GetActorLocation())>Cage->Radius+42);
                    auto* Arm = M->FindComponentByClass<USpringArmComponent>();
                    Arm->TargetOffset = FVector::ZeroVector;
                    Arm->SetAbsolute(false,false,false);
                    Arm->bUsePawnControlRotation = Arm->bDoCollisionTest = true;
                    Arm->TargetArmLength = 469;
                }
                UE_LOG(LogTemp, Display, TEXT("End film %d frames %d"), Index+1, Shot);
                Shot = 0;
                Frame = -1;
                ++Index;
                if (FParse::Param(FCommandLine::Get(), TEXT("ArcReview")))
                    return true;
                if (Index >= (Meteor ? int(ETechnique::MeteorForge) + 1 : Frost ? int(ETechnique::Shatter) + 1 : Movement ? 29 : 28))
                    return true;
                Wait = W->Now() + .48f;
                return false;
            }
            if (W->Now() < Wait)
                return false;
            using P = EWeavePhase;
            if (Frame == -2)
            {
                if (Frost || Meteor || (Film && FParse::Param(FCommandLine::Get(), TEXT("CatalogueHD"))))
                    if (auto* View = World->GetGameViewport()->GetGameViewport())
                        View->SetFixedViewportSize(1280, 720);
                W->Command(EWeaveCommand::Bot);
                if (!TestNotNull(TEXT("Practice rival"), W->Other()))
                    return true;
                W->Other()->Bot = false;
                // Temporary silhouette on the existing practice target for side-by-side readability checks.
                auto *RivalBody = W->Other()->Mage()->GetMesh();
                if (M->GetMesh()->GetSkeletalMeshAsset() && !RivalBody->GetSkeletalMeshAsset())
                {
                    RivalBody->SetSkeletalMeshAsset(M->GetMesh()->GetSkeletalMeshAsset());
                    RivalBody->SetRelativeTransform(M->GetMesh()->GetRelativeTransform());
                    RivalBody->SetAnimInstanceClass(M->GetMesh()->GetAnimClass());
                    for (int Slot = 0; Slot < M->GetMesh()->GetNumMaterials(); ++Slot)
                        RivalBody->SetMaterial(Slot, M->GetMesh()->GetMaterial(Slot));
                    RivalBody->SetOverlayMaterial(M->GetMesh()->GetOverlayMaterial());
                    if (auto *Proxy = W->Other()->Mage()->FindComponentByClass<UStaticMeshComponent>())
                        Proxy->SetVisibility(false);
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("GalleryAngle")))
                {
                    auto *Arm = M->FindComponentByClass<USpringArmComponent>();
                    Arm->TargetArmLength = SteamReview ? 1060 : PrisonReview ? 980 : Arsenal ? 1050 : Rush ? 870 : Meteor ? 2650 : Circuit ? 1480 : Cryo ? 1020 : Nova ? 1290 : Plasma ? 965 : DiveReview ? 745 : 469;
                    Arm->bEnableCameraLag = false;
                    Arm->bUsePawnControlRotation = false;
                    Arm->SetAbsolute(false, true, false);
                    auto View = (W->Rival->GetActorLocation() - M->GetActorLocation()).Rotation();
                    if (PrisonReview || SteamReview)
                    {
                        Arm->bDoCollisionTest = false;
                        Arm->TargetOffset = W->Rival->GetActorLocation() - M->GetActorLocation();
                    }
                    View.Yaw += SteamReview ? 56 : PrisonReview ? 67 : Arsenal ? 68 : Rush ? 75 : Meteor ? 73 : Circuit ? 61 : Cryo ? 77 : Nova ? 72 : Plasma ? 83 : DiveReview ? 70 : 36;
                    View.Pitch = SteamReview ? -14 : PrisonReview ? -31 : Arsenal ? -12 : Rush ? -8 : Meteor ? 12 : Circuit ? -26 : DiveReview ? -18 : -12;
                    Arm->SetWorldRotation(View);
                    if (Meteor)
                        Arm->TargetOffset.Z = 930.f;
                    Arm->SocketOffset.Y = (SteamReview || PrisonReview) ? 0 : Arsenal ? -587 : Rush ? -176 : Meteor ? -688 : Circuit ? -933 : Cryo ? -704 : Nova ? -820 : Plasma ? -585 : -185;
                }
                Frame = -1;
            }
            if (Frame == -1)
            {
                if (Movement)
                {
                    while (Index < 28 && Index != 3 && Index != 6 && Index != 7 &&
                           Index != 16 && Index != 17 && Index != 23)
                        ++Index;
                }
                if ((!Rush && !Review) || !SawJump)
                {
                    W->ResetRound(true);
                    W->Other()->ResetRound(true);
                    W->Other()->Enter(P::Neutral);
                    W->Enter(P::Neutral);
                    W->Locked = true;
                    if (Rush || Review)
                        SawJump = true;
                }
                if (Review)
                {
                    const FVector Gap = W->Rival->GetActorLocation() - M->GetActorLocation();
                    const float Range = Index == 3 || Index == 4 || Index == 13 ? 310.f :
                        Index == 7 || Index == 23 ? 640.f : Index == 24 ? 1300.f : 830.f;
                    if (Gap.Size2D() > Range)
                    {
                        M->AddMovementInput(Gap.GetSafeNormal2D());
                        return false;
                    }
                    StartAt = W->Rival->GetActorLocation();
                    Travel = Rise = 0.;
                    M->GetCharacterMovement()->StopMovementImmediately();
                    if (auto* Arm = M->FindComponentByClass<USpringArmComponent>())
                    {
                        Arm->bUsePawnControlRotation = false;
                        Arm->bEnableCameraLag = Arm->bDoCollisionTest = false;
                        Arm->SetAbsolute(false, true, false);
                        FRotator View = Gap.Rotation();
                        View.Yaw += Index == 10 ? 0 : 69;
                        View.Pitch = Index == 10 ? -5 : -11;
                        Arm->SetWorldRotation(View);
                        Arm->TargetArmLength = Range * .62f + 350.f;
                        Arm->TargetOffset = Gap * .54 + FVector(0,0,55);
                        if (Index == 10) Arm->TargetOffset = FVector::ZeroVector;
                    }
                }
                if (Rush && M->GetDistanceTo(W->Rival.Get()) > 1000)
                {
                    M->AddMovementInput((W->Rival->GetActorLocation()-M->GetActorLocation()).GetSafeNormal2D());
                    return false;
                }
                if (Movement && Index == 28)
                {
                    W->Command(EWeaveCommand::Dodge);
                    if (!TestTrue(TEXT("Dodge started"), W->Phase == P::Dodging))
                        return true;
                    Frame = 0;
                    Wait = W->Now() + 1.15f;
                    return false;
                }
                const auto Id = static_cast<ETechnique>(Index);
                const auto *Art = W->Art(Id);
                if (!TestTrue(TEXT("Editable impact profile loaded"), W->Impacts && W->Impacts->Responses.Contains(Id)))
                    return true;
                if (!TestNotNull(TEXT("Artwork"), Art))
                    return true;
                if ((W->Def(Id).Schools & 4) != 0)
                    TestTrue(TEXT("Pyre spell settings loaded"), W->PyreStyles != nullptr);
                if (Id == ETechnique::SteamVeil)
                    TestTrue(TEXT("Steam style loaded"), W->VeilStyle != nullptr);
                if (Id == ETechnique::GlacialPrison)
                    TestTrue(TEXT("Prison style loaded"), W->BlizzardStyle != nullptr);
                if (Id == ETechnique::OrbitArsenal)
                    TestTrue(TEXT("Arsenal style loaded"), W->ArsenalStyle != nullptr);
                if (Id == ETechnique::CometRush)
                    TestTrue(TEXT("Comet Niagara only"), W->RushStyle && Art->Travel && Art->Strokes.IsEmpty());
                if (Id == ETechnique::FrozenCircuit)
                    TestTrue(TEXT("Circuit uses Niagara without mesh strokes"), W->CircuitStyle && Art->Strokes.IsEmpty()
                             && Art->ShowTravel && Art->ShowBurst);
                if (Id == ETechnique::CryoDischarge)
                    TestTrue(TEXT("Cryo without mesh strokes"), W->CryoStyle && Art->Look &&
                             Art->Strokes.IsEmpty() && !Art->Look->FlightMesh && Art->ShowTravel && Art->ShowBurst);
                if (Id == ETechnique::Supernova)
                    TestTrue(TEXT("Supernova uses Niagara without mesh strokes"), W->NovaStyle && Art->Look &&
                             Art->Strokes.IsEmpty() && !Art->Look->FlightMesh && Art->ShowTravel && Art->ShowBurst);
                if (Id == ETechnique::PlasmaLance)
                    TestTrue(TEXT("Plasma has Niagara art without mesh strokes"), W->PlasmaStyle && Art->Look &&
                             Art->Strokes.IsEmpty() && !Art->Look->FlightMesh && Art->ShowTravel && Art->ShowBurst);
                if (Id == ETechnique::ThunderDive)
                    TestTrue(TEXT("Dive settings and separate wake"), W->DiveStyle && Art->Look &&
                        Art->Look->Flight.System && Art->Look->Flight.System != W->Art(ETechnique::Stormflight)->Look->Flight.System);
                if (Id == ETechnique::Stormflight)
                    TestTrue(TEXT("Stormflight uses the original Niagara pair"), W->StormStyle && Art->Strokes.IsEmpty()
                        && Art->Travel == W->BodyLightning && Art->Burst == W->GroundLightning && !Art->ShowBurst);
                if (Id == ETechnique::ArcBolt)
                {
                    TestTrue(TEXT("Arc Bolt is Niagara only"), Art->Strokes.IsEmpty() && Art->Look && !Art->Look->FlightMesh);
                    TestTrue(TEXT("Arc Bolt head and lightning channel"), Art->Travel && Art->Look && Art->Look->Flight.System &&
                             Art->Look->Flight.System != Art->Travel && Art->Look->Flight.System->GetEmitterHandles().Num() >= 2);
                }
                TestTrue(TEXT("Active art"), Art->Travel || Art->Burst);
                TestTrue(TEXT("Layered impact"), Art->Burst && Art->Burst->GetEmitterHandles().Num() >= 2);
                if (Index == int(ETechnique::IceLance) || Index == int(ETechnique::GlacialPrison) ||
                    Index == int(ETechnique::OrbitArsenal) || Index == int(ETechnique::Eruption))
                    TestTrue(TEXT("Physical spell geometry"), !Art->Strokes.IsEmpty());
                if (auto *FX = Art->Travel ? Art->Travel.Get() : Art->Burst.Get())
                {
                    FX->WaitForCompilationComplete(false, false);
                    TestTrue(*FX->GetName(), FX->IsValid() && FX->IsReadyToRun());
                }
                for (auto &S : Art->Strokes)
                    TestTrue(*S.Label, S.Mesh && S.Surface);
                if (Id == ETechnique::ChainDischarge)
                {
                    TestTrue(TEXT("Chain uses a Niagara channel without mesh strokes"),
                             Art->Strokes.IsEmpty() && Art->Look && Art->Look->Release.System &&
                             Art->Look->Release.System->GetEmitterHandles().Num() >= 2);
                    TestTrue(TEXT("Chain tuning asset loaded"), W->ChainPresentation != nullptr);
                    if (ChainHop)
                    {
                        // Temporary spell cast in PIE. The ordinary sweep must hit its wall to relay.
                        const FVector Axis = (W->Rival->GetActorLocation() - M->GetActorLocation()).GetSafeNormal2D();
                        const FVector Base = W->Rival->GetActorLocation() - Axis * 418 - FVector(0,0,88);
                        auto* Prison = World->SpawnActor<AWeaveForm>();
                        Prison->Init(W->Other(), ETechnique::GlacialPrison, EFormKind::Prison, Base, 3.f);
                        auto* Arm = M->FindComponentByClass<USpringArmComponent>();
                        Arm->TargetArmLength = 1010;
                        Arm->bEnableCameraLag = false;
                        Arm->bUsePawnControlRotation = false;
                        Arm->SetAbsolute(false, true, false);
                        auto View = Axis.Rotation();
                        View.Yaw += 87;
                        View.Pitch = -21;
                        Arm->SetWorldRotation(View);
                        Arm->SocketOffset.Y = -610;
                    }
                }
                // Optional paired casts, confined to this PIE review session.
                if (Film && FParse::Param(FCommandLine::Get(), TEXT("CounterReview")))
                {
                    using T = ETechnique;
                    auto *Opponent = W->Other();
                    const FVector Feet(0, 0, 85);
                    const FVector Here = M->GetActorLocation() - Feet;
                    const FVector There = W->Rival->GetActorLocation() - Feet;
                    const FVector Axis = (There - Here).GetSafeNormal2D();
                    auto Setup = [&](UArcaneWeaving *Caster, T SetupSpell, FVector Site) {
                        auto *Field = World->SpawnActor<AWeaveForm>();
                        Field->Init(Caster, SetupSpell, EFormKind::Field, Site, 2.f);
                        return Field;
                    };
                    if (Id == T::Repulse || Id == T::FrostNova)
                    {
                        // Start between damage pulses. A hit during windup correctly interrupts a counter.
                        auto *Hazard = Setup(Opponent, Id == T::Repulse ? T::SteamVeil : T::InfernoField, Here + Axis * 346);
                        Hazard->Next = W->Now() + W->Def(Hazard->Id).PulsePeriod;
                    }
                    if (Id == T::Grasp)
                        Setup(W, T::InfernoField, There - Axis * 281);
                    if (Id == T::ChainDischarge)
                        Setup(W, T::FrozenCircuit, There)->Next = W->Now() + 1.4f;
                    if (Id == T::Shatter || Id == T::ThermalShock)
                        W->Strike(W->Def(T::IceLance), W->Rival->GetActorLocation(), 1.f, true);
                    if (FParse::Param(FCommandLine::Get(), TEXT("SurfaceReview")))
                    {
                        if (Id == T::Repulse)
                            Opponent->Shoot(T::Fireball,Here + Feet + Axis*820,-Axis,1.f);
                        if (Id == T::Shatter || Id == T::ThermalShock)
                        {
                            auto* Wall = World->SpawnActor<AWeaveForm>();
                            Wall->Init(Opponent,T::GlacialPrison,EFormKind::Prison,There,3.f);
                        }
                        if (Id == T::Fireball)
                            Setup(Opponent,T::Encroach,There);
                        if (Id == T::MeteorForge)
                        {
                            auto* Wall = World->SpawnActor<AWeaveForm>();
                            Wall->Init(Opponent,T::GlacialPrison,EFormKind::Prison,There,3.f);
                        }
                    }
                    if (Id == T::IceLance)
                        Opponent->Shoot(T::Fireball, There + Feet, -Axis, 1.f);
                }
                W->Current = Id;
                W->Enter(P::Ready, 2);
                PeakLinks = 0;
                if (Route)
                {
                    const bool Network = Id==ETechnique::ChainDischarge;
                    const FVector Gap = W->Rival->GetActorLocation()-M->GetActorLocation();
                    auto* Arm = M->FindComponentByClass<USpringArmComponent>();
                    Arm->bUsePawnControlRotation = Arm->bDoCollisionTest = false;
                    Arm->SetAbsolute(false,true,false);
                    FRotator View = Gap.Rotation();
                    View.Yaw += 57;
                    View.Pitch = -33;
                    Arm->SetWorldRotation(View);
                    Arm->TargetArmLength = Network ? 1140 : 1080;
                    Arm->TargetOffset = Gap*.93;
                    if (Network)
                    {
                        Cage = World->SpawnActor<AWeaveForm>();
                        Cage->Init(W,ETechnique::FrozenCircuit,EFormKind::Field,W->Rival->GetActorLocation()-FVector(0,0,88),4.f);
                        Cage->Next = W->Now()+3.f;
                        Wait = W->Now()+3.4f;
                        Frame = 0;
                        return false;
                    }
                }
                if (Clash || DuelShot)
                {
                    auto* Opp = W->Other();
                    InitialHP = FVector2D(W->Health(),Opp->Health());
                    Opp->Locked = true;
                    Opp->Current = DuelShot && Id==ETechnique::IceLance ? ETechnique::ArcBolt : ETechnique::Fireball;
                    Opp->Enter(P::Ready,2);
                    Opp->Command(EWeaveCommand::Confirm);
                    const FVector Gap = W->Rival->GetActorLocation()-M->GetActorLocation();
                    auto* Arm = M->FindComponentByClass<USpringArmComponent>();
                    Arm->bUsePawnControlRotation = Arm->bDoCollisionTest = false;
                    Arm->SetAbsolute(false,true,false);
                    FRotator View = Gap.Rotation();
                    View.Yaw += 72;
                    View.Pitch = -8;
                    Arm->SetWorldRotation(View);
                    Arm->TargetArmLength = Gap.Size()*.62f+330;
                    Arm->TargetOffset = Gap*.5;
                    if (Id==ETechnique::Repulse)
                    {
                        Wait = W->Now()+2.8f;
                        Frame = 0;
                        return false;
                    }
                }
                if (Breach)
                {
                    const bool Prison = Id==ETechnique::Shatter;
                    Cage = World->SpawnActor<AWeaveForm>();
                    Cage->Init(W->Other(),Prison ? ETechnique::GlacialPrison : ETechnique::FrozenCircuit,
                        Prison ? EFormKind::Prison : EFormKind::Field,M->GetActorLocation()-FVector(0,0,88),5.f);
                    Cage->Next = W->Now()+4.f;
                    auto* Arm = M->FindComponentByClass<USpringArmComponent>();
                    Arm->TargetArmLength = Prison ? 870 : 1150;
                    Arm->bUsePawnControlRotation = Arm->bDoCollisionTest = false;
                    Arm->SetAbsolute(false,true,false);
                    FRotator View = (W->Rival->GetActorLocation()-M->GetActorLocation()).Rotation();
                    View.Yaw += 144;
                    View.Pitch = -49;
                    Arm->SetWorldRotation(View);
                    Wait = W->Now()+4.f;
                    Frame = 0;
                    return false;
                }
                W->Command(EWeaveCommand::Confirm);
                if (!TestTrue(TEXT("Startup"), W->Phase == P::Casting))
                    return true;
                Wait = W->Until;
                if (Film)
                    Wait += SteamReview ? 5.14f : PrisonReview ? 4.65f : Arsenal ? 5.08f : Rush ? 2.02f : Meteor ? 3.26f : Circuit ? 4.56f : Cryo ? 2.5f : Nova ? 2.65f : FlightReview ? 4.85f : Frost ? (Index == int(ETechnique::Encroach) ? 3.7f : Index == int(ETechnique::IceLance) ? 1.75f : 2.5f) : Index == 16 ? (Movement ? 4.5f : 3.3f) : Movement && Index == 6 ? 2.1f : Index == 27 || Index == 14 ? 3.6f :
                            Index == 11 ? 4.38f : Index == 22 || Index == 17 || Index == 24 ? 2.25f : 1.45f;
                Frame = 0;
                return false;
            }
            if (Frame == 0)
            {
                if (W->Ends[Index] <= W->Now())
                    return false;
                Wait = W->Now() + .023f;
                Frame = 1;
                return false;
            }
            if (Frame <= 5)
            {
                AddInfo(FString::Printf(TEXT("%s frame %d active %d"), *W->Rules.Techniques[Index].Label, Frame,
                                        W->Playing.Num()));
                FScreenshotRequest::RequestScreenshot(
                    FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() /
                                                      FString::Printf(TEXT("Plates/%02d_%d.png"), Index + 1, Frame)),
                    false, false);
                Wait = W->Now() + (Frame == 1   ? .053f
                                   : Frame == 2 ? .091f
                                   : Frame == 3 ? .172f
                                   : Frame == 4 ? .31f
                                                : 1.18f);
                if (Index == 22 && Frame < 5)
                    Wait = W->Now() + (Frame == 1 ? .53f : Frame == 2 ? .17f : Frame == 3 ? .18f : .23f);
                if (Index == 27 && Frame < 5)
                    Wait = W->Now() + .57f;
                if (Index == 14 && Frame < 5)
                    Wait = W->Now() + .48f;
                if (Index == 24 && Frame == 4)
                    W->Command(EWeaveCommand::Shard);
                ++Frame;
                return false;
            }
            ++Index;
            Frame = -1;
            return Index >= 28;
        }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif

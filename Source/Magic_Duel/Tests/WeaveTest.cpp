#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "../ArcaneWeaving.h"
#include "../SpellWorld.h"
#include "Components/BoxComponent.h"
#include "../MageCharacter.h"
#include "../MageCombatAttributes.h"
#include "../MageCombatEffect.h"
#include "../MageSandbox.h"
#include "AbilitySystemComponent.h"
#include "Editor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "../InkRendererTools.h"
#include "../MageSpellVfx.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraRibbonRendererProperties.h"
#include "NiagaraComponent.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaveTest, "MagicDuel.Inscription.Duel",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWeaveTest::RunTest(const FString &Parameters)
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
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Step = -34, AirStart = FVector::ZeroVector, Sample = 1,
                                                          Wait = 0.f,
                                                          Deadline = FPlatformTime::Seconds() + 180]() mutable {
        using C = EWeaveCommand;
        using P = EWeavePhase;
        if (FPlatformTime::Seconds() > Deadline)
        {
            AddError(TEXT("PIE timeout"));
            return true;
        }
        UWorld *World = GEditor->PlayWorld;
        auto *PC = World ? World->GetFirstPlayerController() : nullptr;
        auto *M = PC ? Cast<AMageCharacter>(PC->GetPawn()) : nullptr;
        if (!M || !M->GetAbilitySystemComponent() || World->GetTimeSeconds() < 1)
            return false;
        auto *W = M->Weaving.Get();
        if (W->Now() < Wait || FScreenshotRequest::IsScreenshotRequested())
            return false;
        auto Input = [PC](FKey Key, EInputEvent Event) {
            PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), Key, Event,
                                            FPlatformTime::Cycles64()));
        };
        auto Draw = [W](int N) {
            const auto &T = W->Rules.Techniques[N];
            int Bit = T.Schools & -T.Schools;
            W->BeginInk(W->Ink.Serial + 1);
            W->FinishInk(W->Ink.Serial, Inscription::Example(Bit, T.Schools ^ Bit, T.Finish));
        };
        if (Step == -34)
        {
            if (!TestNotNull(TEXT("Art collection assigned"), W->Artwork.Get()))
                return true;
            TestEqual(TEXT("All auras"), W->Artwork->Auras.Num(), 10);
            TestEqual(TEXT("All spells"), W->Artwork->Spells.Num(), 28);
            TSet<UNiagaraSystem *> Seen;
            auto Check = [&](UNiagaraSystem *Sys) {
                if (!TestNotNull(TEXT("Selected effect"), Sys) || Seen.Contains(Sys))
                    return;
                Seen.Add(Sys);
                auto Mats = UInkRendererTools::InkSlots(Sys, {});
                TestTrue(*Sys->GetName(), Mats.Num() > 0);
                for (auto *Mat : Mats)
                    if (TestNotNull(TEXT("Renderer material"), Mat))
                        TestTrue(*Mat->GetName(), Mat->GetPathName().StartsWith(
                            Sys->GetPathName().StartsWith(TEXT("/Game/MyVFX/")) ? TEXT("/Game/MyVFX/") : TEXT("/Game/VFX/Chosen/")));
            };
            for (auto &T : W->Rules.Techniques)
            {
                const auto *A = W->Art(T.Id);
                if (!TestNotNull(*T.Label, A))
                    continue;
                const FString Root = TEXT("/Game/MyVFX/Spells/Elemental/");
                auto SpellLayer = [&](UNiagaraSystem *System) {
                    Check(System);
                    if (System)
                        TestTrue(*T.Label, System->GetPathName().StartsWith(Root));
                };
                SpellLayer(A->Charge);
                if (T.Id == ETechnique::Stormflight || T.Id == ETechnique::ThunderDive)
                {
                    TestTrue(TEXT("No selected sound"), !T.Sound);
                    // Keep the authored Tempest materials, including Niagara's fallback sprite slot.
                    TestEqual(TEXT("Sky strike binding"), T.Burst.Get(), W->GroundLightning.Get());
                    TestEqual(TEXT("Skeletal lightning binding"), T.Travel.Get(), W->BodyLightning.Get());
                    for (auto* System : {T.Burst.Get(), T.Travel.Get()})
                    {
                        if (!TestNotNull(TEXT("Original lightning system"), System))
                            continue;
                        TestTrue(TEXT("Authored Tempest folder"), System->GetPathName().StartsWith(TEXT("/Game/MyVFX/Tempest/")));
                        auto Slots = UInkRendererTools::InkSlots(System, {});
                        bool HasLightning = false;
                        for (auto* Mat : Slots)
                            if (TestNotNull(TEXT("Storm material"), Mat))
                            {
                                HasLightning |= Mat->GetPathName() == TEXT("/Game/MyVFX/Materials/M_Lightning.M_Lightning");
                                TestTrue(*Mat->GetPathName(), Mat->GetPathName().StartsWith(TEXT("/Game/MyVFX/")) ||
                                    (System == W->GroundLightning.Get() && Mat->GetPathName() ==
                                     TEXT("/Niagara/DefaultAssets/DefaultSpriteMaterial.DefaultSpriteMaterial")));
                            }
                        TestTrue(TEXT("Original lightning material"), HasLightning);
                    }
                    if (TestNotNull(TEXT("Flight style"), T.Look.Get()))
                    {
                        TestEqual(TEXT("Flight impact binding"), T.Look->Impact.System.Get(), T.Burst.Get());
                        TestTrue(TEXT("No generic flash or rotating mesh"), !T.Look->Cast.System && !T.Look->FlightMesh &&
                                 A->Strokes.IsEmpty() && !A->ShowBurst);
                        auto* Wake = T.Look->Flight.System.Get();
                        SpellLayer(Wake);
                        int32 LocalBeams = 0;
                        if (Wake)
                            for (const auto& Handle : Wake->GetEmitterHandles())
                                if (auto* Data = Handle.GetEmitterData(); Data && Data->bLocalSpace && Handle.GetIsEnabled())
                                    for (auto* Renderer : Data->GetRenderers())
                                        if (auto* Ribbon = Cast<UNiagaraRibbonRendererProperties>(Renderer);
                                            Ribbon && Ribbon->GetIsEnabled() && Ribbon->Material)
                                            ++LocalBeams;
                        TestTrue(TEXT("Two local wake ribbons"), LocalBeams >= 2);
                    }
                    continue;
                }
                SpellLayer(T.Burst);
                if (T.Travel)
                    SpellLayer(T.Travel);
                if (TestNotNull(TEXT("Spell style"), T.Look.Get()))
                {
                    SpellLayer(T.Look->Cast.System);
                    TestEqual(TEXT("Impact binding"), T.Look->Impact.System.Get(), T.Burst.Get());
                    if (T.Id == ETechnique::ArcBolt)
                    {
                        // Arc Bolt moves a separate head and fits a lightning channel behind it.
                        TestNotNull(TEXT("Arc Bolt projectile head"), T.Travel.Get());
                        TestEqual(TEXT("Arc Bolt head binding"), T.Travel.Get(), A->Travel.Get());
                        TestEqual(TEXT("Arc Bolt channel style"), T.Look.Get(), A->Look.Get());
                        auto *Channel = T.Look->Flight.System.Get();
                        if (TestNotNull(TEXT("Lightning channel"), Channel))
                        {
                            TestTrue(TEXT("Independent lightning"), Channel != T.Travel.Get() && Channel->GetPathName().StartsWith(Root));
                            int32 Ribbons = 0;
                            for (const auto &Handle : Channel->GetEmitterHandles())
                            {
                                auto *Data = Handle.GetEmitterData();
                                if (!Handle.GetIsEnabled() || !Data)
                                    continue;
                                for (auto *Renderer : Data->GetRenderers())
                                    if (auto *Ribbon = Cast<UNiagaraRibbonRendererProperties>(Renderer);
                                        Ribbon && Ribbon->GetIsEnabled() && Ribbon->Material &&
                                        Ribbon->Material->GetPathName().StartsWith(TEXT("/Game/MyVFX/")))
                                    {
                                        ++Ribbons;
                                        break;
                                    }
                            }
                            TestTrue(TEXT("Two enabled lightning emitters with authored ribbon materials"), Ribbons >= 2);
                        }
                    }
                    else
                        TestEqual(TEXT("Travel binding"), T.Look->Flight.System.Get(), T.Travel.Get());
                }
                if (T.Id == ETechnique::MeteorForge && TestNotNull(TEXT("Meteor wake"), T.Travel.Get()))
                {
                    TestEqual(TEXT("Five active wake layers"), T.Travel->GetEmitterHandles().Num(), 5);
                    TSet<FString> Slots;
                    for (auto *Mat : UInkRendererTools::InkSlots(T.Travel.Get(), {}))
                        if (Mat)
                            Slots.Add(Mat->GetName());
                    for (const TCHAR *Name : {TEXT("MI_ForgeFlame"), TEXT("MI_Smoke"), TEXT("MI_Flame"), TEXT("MI_Gale")})
                        TestTrue(Name, Slots.Contains(Name));
                }
                if (T.Id == ETechnique::IceLance || T.Id == ETechnique::FrostNova ||
                    T.Id == ETechnique::Encroach || T.Id == ETechnique::Shatter)
                {
                    TSet<FString> Slots;
                    for (auto *Mat : UInkRendererTools::InkSlots(T.Burst.Get(), {}))
                        if (Mat)
                            Slots.Add(Mat->GetName());
                    TestTrue(TEXT("Ice spike material"), Slots.Contains(TEXT("MI_Ice")));
                    TestTrue(TEXT("Ground fractures"), Slots.Contains(TEXT("M_Frost_Fissure")));
                }
                TestTrue(TEXT("No selected sound"), !T.Sound);
            }
            for (const auto &Pair : W->Artwork->Auras)
            {
                Check(Pair.Value.First);
                if (Pair.Key & (Pair.Key - 1))
                    Check(Pair.Value.Second);
            }
            AddInfo(FString::Printf(TEXT("Verified %d live styled systems"), Seen.Num()));
        }
        if (Step == 103)
        {
            FScreenshotRequest::RequestScreenshot(
                FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("StormRise.png")), false, false);
            W->Enter(P::Drawing, 3);
            TestTrue(TEXT("Automatic storm lift"), M->GetActorLocation().Z > AirStart.Z + 150);
            AirStart = M->GetActorLocation();
            Input(W->Rules.JumpKey, IE_Pressed);
            Input(EKeys::D, IE_Pressed);
            Step = 101;
            Wait = W->Now() + .26f;
            return false;
        }
        if (Step == 104 || Step == 105)
        {
            AWeaveForm *Meteor = nullptr;
            for (TActorIterator<AWeaveForm> It(World); It; ++It)
                if (It->Kind == EFormKind::Meteor)
                    Meteor = *It;
            if (Step == 105)
            {
                TestNull(TEXT("Impact consumes meteor"), Meteor);
                Step = 46;
                return false;
            }
            if (!TestNotNull(TEXT("Descending meteor"), Meteor))
                return true;
            TestTrue(TEXT("Rock descends"), Meteor->GetActorLocation().Z < AirStart.Z - 120);
            FScreenshotRequest::RequestScreenshot(
                FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("ForgeFall.png")), false, false);
            Step = 105;
            Wait = Meteor->Expires + .12f;
            return false;
        }
        if (Step == 101)
        {
            TestTrue(TEXT("Stormflight climbs"), M->GetActorLocation().Z > AirStart.Z + 12);
            TestTrue(TEXT("Stormflight strafes during weaving"), FVector::Dist2D(M->GetActorLocation(), AirStart) > 12);
            Input(EKeys::D, IE_Released);
            Input(W->Rules.JumpKey, IE_Released);
            Input(W->Rules.DescendKey, IE_Pressed);
            Step++;
            Wait = W->Now() + .55f;
            return false;
        }
        if (Step == 102)
        {
            TestTrue(TEXT("Stormflight descends"), M->GetVelocity().Z < 0);
            Input(W->Rules.DescendKey, IE_Released);
            W->Flight = 0;
            W->SetMovement();
            TestFalse(TEXT("Expired flight restores movement"), M->GetCharacterMovement()->IsFlying());
            Step = 34;
            return false;
        }
        if (Step < -13)
        {
            const int N = Step < -32 ? 4 : Step < -30 ? 0 : 16 + ((Step + 30) / 2) * 2;
            if (Step % 2 == 0)
            {
                W->Enter(P::Neutral);
                Draw(N);
                Wait = W->Now() + 1.5f;
                Step++;
                return false;
            }
            if (W->Phase == P::Constructing)
                return false;
            TestTrue(TEXT("Ready prompt allowed"), W->CanFire());
            int Count = 0;
            for (auto *C : M->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("InscriptionSeal")))
                if (CastChecked<UStaticMeshComponent>(C)->IsVisible())
                    Count++;
            for (auto* C : M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("InscriptionSeal")))
                if (C->IsActive() && CastChecked<UNiagaraComponent>(C)->IsVisible())
                    ++Count;
            TestEqual(TEXT("One visible seal"), Count, 1);
            FScreenshotRequest::RequestScreenshot(
                FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Fusion%d.png"), N)),
                false, false);
            Step = Step == -19 ? -13 : Step + 1;
            return false;
        }
        if (Step == -13)
        {
            W->Enter(P::Neutral);
            W->Ink = {};
            // Isolate game-thread brush work from the cost of editor frames and GPU scheduling.
            W->Enter(P::Drawing, 6.f);
            W->Ink.Facing = M->GetControlRotation();
            for (int Pass = 0; Pass <= 5; Pass++)
            {
                W->Ink.Points.Reset();
                const double Start = FPlatformTime::Seconds();
                for (int k = 0; k < 120; k++)
                {
                    W->Ink.Points.Add({k, FMath::RoundToInt(42 * FMath::Sin(k * .044f))});
                    W->PaintInk();
                }
                AddInfo(FString::Printf(TEXT("Quill 120 samples pass %d %.3f ms"), Pass,
                                        (FPlatformTime::Seconds() - Start) * 1000.));
            }
            // A long straight motion must keep advancing beyond DrawSpan without moving old marks.
            W->Ink.Points = {{0, 0}, {180, 0}};
            W->PaintInk();
            auto *Pen = M->FindComponentByClass<UInstancedStaticMeshComponent>();
            if (TestNotNull(TEXT("Instanced quill"), Pen))
            {
                FTransform A, B, C;
                Pen->GetInstanceTransform(0, A);
                W->Ink.Points.Add({240, 0});
                W->PaintInk();
                Pen->GetInstanceTransform(0, B);
                Pen->GetInstanceTransform(1, C);
                TestTrue(TEXT("Old marks stay fixed"), A.Equals(B));
                TestTrue(TEXT("Tip advances past old limit"), C.GetLocation().X > W->Rules.PlaneSize * .78);
            }
            TestFalse(TEXT("No ready prompt during drawing"), W->CanFire());
            W->Enter(P::Neutral);
            for (const auto &T : W->Rules.Techniques)
            {
                for (int Bit : {1, 2, 4, 8})
                    if (Bit & T.Schools)
                    {
                        auto Lift = [W](const TArray<FIntPoint> &Path) {
                            W->BeginInk(W->Ink.Serial + 1);
                            W->FinishInk(W->Ink.Serial, Path);
                        };
                        Lift(Inscription::Example(Bit, 0, EFinish::None));
                        TestTrue(TEXT("First seal"), W->Ink.Sustained && W->Ink.Schools == Bit);
                        if (T.Schools != Bit)
                            Lift(Inscription::Example(T.Schools ^ Bit, 0, EFinish::None));
                        TestTrue(TEXT("Held mask"), W->Ink.Sustained && W->Ink.Schools == T.Schools);
                        Lift(Inscription::Example(0, 0, T.Finish));
                        TestTrue(*T.Label, W->Choosing() && W->Current == T.Id && !W->Ink.Sustained);
                        W->Enter(P::Neutral);
                    }
            }
            W->BeginInk(W->Ink.Serial + 1);
            W->FinishInk(W->Ink.Serial, Inscription::Example(8, 0, EFinish::None));
            Wait = W->Now() + .55f;
            Step++;
            return false;
        }
        if (Step == -12)
        {
            FScreenshotRequest::RequestScreenshot(
                FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("FrostSeal.png")), false, false);
            Step++;
            return false;
        }
        if (Step == -11)
        {
            TestTrue(TEXT("Still held"), W->Ink.Sustained);
            Input(EKeys::RightMouseButton, IE_Pressed);
            Step++;
            return false;
        }
        if (Step == -10)
        {
            if (W->Ink.Sustained)
                return false;
            PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), EKeys::MouseX, 42.f,
                                            .016f, 1, FPlatformTime::Cycles64()));
            Input(EKeys::RightMouseButton, IE_Released);
            Step = 100;
            Wait = W->Now() + .3f;
            return false;
        }
        if (Step == 100)
        {
            TestTrue(TEXT("Mouse resume Frost Nova"), W->Current == ETechnique::FrostNova && W->Phase == P::Ready);
            W->Command(C::Cancel);
            Wait = W->Now() + .4f;
            Step = -9;
            return false;
        }
        if (Step == -9)
        {
            Input(EKeys::RightMouseButton, IE_Pressed);
            Step++;
            return false;
        }
        if (Step == -8)
        {
            auto Path = Inscription::Example(4, 0, EFinish::Up);
            if (Sample < Path.Num())
            {
                FIntPoint Delta = Path[Sample] - Path[Sample - 1];
                ++Sample;
                auto Axis = [PC](FKey Key, float Amount) {
                    PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), Key, Amount,
                                                    .016f, 1, FPlatformTime::Cycles64()));
                };
                Axis(EKeys::MouseX, Delta.X);
                Axis(EKeys::MouseY, Delta.Y);
                // Latent commands may run twice per game frame. Preserve separate device samples.
                Wait = W->Now() + .02f;
                return false;
            }
            Input(EKeys::RightMouseButton, IE_Released);
            Wait = W->Now() + .6f;
            Step++;
            return false;
        }
        if (Step == -7)
        {
            if (W->Current != ETechnique::Fireball || W->Phase != P::Ready)
                for (auto P : W->Ink.Points)
                    AddInfo(P.ToString());
            TestTrue(TEXT("Mouse drawn Fireball"), W->Current == ETechnique::Fireball && W->Phase == P::Ready);
            W->Command(C::Cancel);
            Wait = W->Now() + .5f;
            Step++;
            return false;
        }
        if (Step == -6)
        {
            Input(EKeys::RightMouseButton, IE_Pressed);
            Wait = W->Now() + .12f;
            Step++;
            return false;
        }
        if (Step == -5)
        {
            TestTrue(TEXT("RMB drawing"), W->Phase == P::Drawing);
            Input(EKeys::RightMouseButton, IE_Released);
            Wait = W->Now() + .45f;
            Step++;
            return false;
        }
        if (Step == -4)
        {
            TestTrue(TEXT("Empty cancelled"), W->Phase == P::Neutral);
            auto Lift = [W](const TArray<FIntPoint> &Path) {
                W->BeginInk(W->Ink.Serial + 1);
                W->FinishInk(W->Ink.Serial, Path);
            };
            Lift(Inscription::Example(1, 0, EFinish::None));
            const float OriginalExpiry = W->Until;
            Lift({{0, 0}, {3, 1}, {1, 0}});
            TestTrue(TEXT("Bad continuation keeps seal without resetting time"),
                     W->Ink.Sustained && W->Until == OriginalExpiry);
            Lift(Inscription::Example(2, 0, EFinish::None));
            Lift({{0, 0}, {-9, 8}, {-17, 10}, {-30, 6}, {-51, 0}, {-69, -4}});
            TestTrue(TEXT("Curved flick selects Stormflight"),
                     W->Current == ETechnique::Stormflight && !W->Ink.Sustained);
            Wait = W->Now() + .23f;
            Step++;
            return false;
        }
        if (Step == -3)
        {
            FScreenshotRequest::RequestScreenshot(
                FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Inscription.png")), false, false);
            Step++;
            return false;
        }
        if (Step == -2)
        {
            if (W->Phase == P::Constructing)
                return false;
            TestTrue(TEXT("Fusion recognized"), W->Current == ETechnique::Stormflight && W->Phase == P::Ready);
            W->Command(C::Dodge);
            TestTrue(TEXT("Dodge cancels free"), W->Phase == P::Dodging && W->Mana() == 100 && W->Ends[16] == 0);
            W->Command(C::Bot);
            if (!TestNotNull(TEXT("Bot"), W->Other()))
                return true;
            {
                using T = ETechnique;
                const FVector Site = M->GetActorLocation() + FVector(0,0,400);
                auto Spawn = [&](UArcaneWeaving *Owner, T Id, EFormKind Kind, FVector Pos) {
                    auto *F = World->SpawnActor<AWeaveForm>();
                    F->Init(Owner, Id, Kind, Pos, 3.f);
                    return F;
                };
                auto *Fog = Spawn(W->Other(), T::SteamVeil, EFormKind::Field, Site);
                auto *Heat = Spawn(W->Other(), T::InfernoField, EFormKind::Field, Site);
                auto *Own = Spawn(W, T::InfernoField, EFormKind::Field, Site);
                auto *Net = Spawn(W, T::FrozenCircuit, EFormKind::Field, Site + FVector(200,0,0));
                TestNull(TEXT("Pressure is range limited"), W->FieldAt(Site + FVector(1200,0,0), T::Repulse));
                TestTrue(TEXT("Chain can prime own circuit"), W->FieldAt(Site, T::ChainDischarge) == Net);
                TestNull(TEXT("Cannot prime enemy circuit"), W->Other()->FieldAt(Site, T::ChainDischarge));
                TestTrue(TEXT("Snare selects nearest owned hazard"), W->FieldAt(Site, T::Grasp) == Own);
                W->Dispel(T::Repulse, Site);
                TestTrue(TEXT("Wind clears fog only"), !IsValid(Fog) && IsValid(Heat));
                W->Dispel(T::FrostNova, Site);
                TestTrue(TEXT("Nova quenches enemy fire only"), !IsValid(Heat) && IsValid(Own));
                Net->Destroy();
                Own->Destroy();
                auto *Ice = Spawn(W, T::IceLance, EFormKind::Bolt, Site);
                auto *Fire = Spawn(W->Other(), T::Fireball, EFormKind::Bolt, Site + FVector(155,0,0));
                auto *Friend = Spawn(W, T::Fireball, EFormKind::Bolt, Site + FVector(75,0,0));
                Ice->Velocity = FVector(2800,0,0);
                Ice->Simulate(.1f);
                TestTrue(TEXT("Opposing bolts cancel across a long frame"), !IsValid(Ice) && !IsValid(Fire) && IsValid(Friend));
                Friend->Destroy();
                // Perpendicular paths cross between frames, with neither endpoint near the other path.
                for (const bool Miss : {true,false})
                {
                    auto* Lance = Spawn(W,T::IceLance,EFormKind::Bolt,Site-FVector(160,0,0));
                    auto* Ball = Spawn(W->Other(),T::Fireball,EFormKind::Bolt,Site-FVector(0,160,Miss ? 200:0));
                    Lance->Velocity = FVector(3200,0,0);
                    Ball->Velocity = FVector(0,3200,0);
                    Lance->Simulate(.1f);
                    TestTrue(TEXT("Relative sweep distinguishes a crossing from a near miss"),
                        IsValid(Lance)==Miss && IsValid(Ball)==Miss);
                    if (IsValid(Lance)) Lance->Destroy();
                    if (IsValid(Ball)) Ball->Destroy();
                }
                for (const auto Counter : {T::IceLance,T::Fireball,T::ArcBolt})
                {
                    auto* Spark = Spawn(W,T::ArcBolt,EFormKind::Bolt,Site-FVector(160,0,0));
                    auto* IncomingSpell = Spawn(W->Other(),Counter,EFormKind::Bolt,Site+FVector(160,0,0));
                    Spark->Velocity = FVector(3100,0,0);
                    IncomingSpell->Velocity = FVector(-1800,0,0);
                    Spark->Simulate(.1f);
                    TestTrue(TEXT("Arc intercept consumes opposing projectiles"),!IsValid(Spark) && !IsValid(IncomingSpell));
                }
                // A thin wall between two fast shots must win over a predicted clash.
                auto* CoverRing = Spawn(W,T::GlacialPrison,EFormKind::Prison,Site);
                const FVector Rim = Site+FVector(CoverRing->Radius,0,100);
                auto* Inner = Spawn(W,T::IceLance,EFormKind::Bolt,Rim-FVector(112,0,0));
                auto* Outer = Spawn(W->Other(),T::Fireball,EFormKind::Bolt,Rim+FVector(112,0,0));
                Inner->Velocity = FVector(1800,0,0);
                Outer->Velocity = -Inner->Velocity;
                FSpellWorld::CheckFlights(*Inner,.1f);
                TestTrue(TEXT("Ice wall separates opposing shots"),IsValid(Inner) && IsValid(Outer));
                Inner->Destroy();
                Outer->Destroy();
                CoverRing->Destroy();
                TestNotNull(TEXT("Editable world rules"), W->WorldRules.Get());
                auto *Incoming = Spawn(W->Other(), T::Fireball, EFormKind::Bolt, Site+FVector(100,0,0));
                Incoming->Velocity = FVector(-1000,0,0);
                FSpellWorld::Resolve(*W,T::Repulse,Site);
                TestTrue(TEXT("Pressure redirects enemy bolt once"), Incoming->Reflected &&
                    Incoming->Source == W && FMath::IsNearlyEqual(Incoming->Velocity.Size(),1000.,.1));
                FSpellWorld::Resolve(*W->Other(),T::Repulse,Site);
                TestTrue(TEXT("Cannot ping pong the same shot"), Incoming->Source==W && Incoming->Velocity.X>0);
                Incoming->Destroy();
                auto* Network = Spawn(W,T::FrozenCircuit,EFormKind::Field,Site);
                Network->Next = W->Now()+2;
                Network->SuppressedUntil = W->Now()+1;
                FSpellWorld::Relay(*W,T::ChainDischarge,Network->CircuitTips[0],Network);
                TestTrue(TEXT("Suppression blocks relay"), Network->Next>W->Now());
                Network->SuppressedUntil = 0;
                FSpellWorld::Relay(*W,T::ChainDischarge,Network->CircuitTips[0],Network);
                TestTrue(TEXT("Live node primes pulse"),Network->Next<=W->Now());
                FSpellWorld::Resolve(*W,T::Shatter,Network->CircuitTips[0],Network);
                Network->Next = W->Now()+2;
                FSpellWorld::Relay(*W,T::ChainDischarge,Network->CircuitTips[0],Network);
                TestTrue(TEXT("Broken node cannot relay"),Network->Next>W->Now());
                Network->Destroy();
                // Isolate the prison debris assertion from earlier midair impacts.
                for (TActorIterator<AWeaveForm> It(World); It; ++It)
                    if (It->Kind==EFormKind::Fragment) It->Destroy();
                auto *Barrier = Spawn(W->Other(), T::GlacialPrison, EFormKind::Prison, Site);
                FSpellWorld::Resolve(*W,T::ThermalShock,Site);
                TestTrue(TEXT("Thermal Shock opens a local breach"), IsValid(Barrier) &&
                    Barrier->BrokenIce && FMath::CountBits(Barrier->BrokenIce) <= 3);
                Barrier->Destroy();
                for (bool Prison : {true,false})
                {
                    auto* Ring = Spawn(W->Other(),Prison ? T::GlacialPrison : T::FrozenCircuit,
                                       Prison ? EFormKind::Prison : EFormKind::Field,Site);
                    const FVector From = Site+FVector(0,0,88);
                    auto Blocked = [&](int32 I) {
                        const FVector To = From+FRotator(0,360.f*I/Ring->IceHP.Num(),0).Vector()*Ring->Radius*1.4;
                        FHitResult Hit;
                        return World->SweepSingleByChannel(Hit,From,To,FQuat::Identity,ECC_Pawn,
                            FCollisionShape::MakeCapsule(42.f,86.f),FCollisionQueryParams(NAME_None,false,M)) &&
                            Hit.GetActor()==Ring;
                    };
                    TestTrue(TEXT("Closed before hit"), Blocked(0) && Blocked(1));
                    const FVector Contact = Prison ? From+FVector(Ring->Radius,0,0) : Ring->CircuitTips[0];
                    const float OtherHP = Ring->IceHP[1];
                    FSpellWorld::Resolve(*W,T::Shatter,Contact,Ring);
                    TestTrue(TEXT("Only the targeted section breaks"), IsValid(Ring) && Ring->BrokenIce==1 &&
                        Ring->IceHP[1]==OtherHP && !Blocked(0) && Blocked(1));
                    if (!Prison)
                        TestTrue(TEXT("Only that core and its feed disconnect"), !Ring->IceCores[0].IsValid() &&
                            Ring->IceCores[1].IsValid() && !Ring->Powered(Contact) && Ring->Powered(Site-FVector(310,0,0)));
                    FSpellWorld::Resolve(*W,T::Shatter,Contact,Ring);
                    TestTrue(TEXT("No retarget through gap"), Ring->BrokenIce==1);
                    Ring->Destroy();
                }
                int32 Chips = 0;
                for (TActorIterator<AWeaveForm> It(World); It; ++It)
                    if (It->Kind == EFormKind::Fragment)
                    {
                        ++Chips;
                        It->Destroy();
                    }
                TestTrue(TEXT("Break produced bounded fragments"), Chips > 0 && Chips <= 24);
                auto *Patch = Spawn(W->Other(),T::CryoDischarge,EFormKind::Surface,Site);
                Patch->bIce = true;
                FSpellWorld::Resolve(*W,T::Fireball,Site);
                TestFalse(TEXT("Fire melts frost patch"),IsValid(Patch));
                auto* Prop = World->SpawnActor<AMageReactiveProp>();
                Prop->SetActorLocation(Site);
                Prop->Durability = 180;
                Prop->React(*W,T::IceLance,30);
                TestTrue(TEXT("Chilled prop uses artist frost"), Prop->Coating && Prop->Coating == W->FrostOverlay);
                Prop->React(*W,T::Shatter,100);
                TestTrue(TEXT("Brittle prop fractures"),Prop->Broken);
                Prop->ResetProp();
                TestTrue(TEXT("Prop restored on reset"),!Prop->Broken && !Prop->Coating);
                Prop->Destroy();
                const float Dry = M->GetCharacterMovement()->GroundFriction;
                W->Enter(P::Neutral);
                W->SlipUntil = W->Now()+.2f;
                FSpellWorld::Movement(*W);
                TestTrue(TEXT("Ice reduces grip"),M->GetCharacterMovement()->GroundFriction < Dry);
                W->SlipUntil = 0;
                FSpellWorld::Movement(*W);
                TestEqual(TEXT("Grip restored on dry ground"),M->GetCharacterMovement()->GroundFriction,Dry);
                for (TActorIterator<AWeaveForm> It(World); It; ++It)
                    if (It->Kind == EFormKind::Fragment) It->Destroy();
            }
            W->Other()->NextThink = W->Now() + 200;
            W->Other()->Bot = false;
            W->Other()->Enter(P::Neutral);
            W->Enter(P::Neutral);
            Draw(16);
            MageCombat::ApplyDelta(*W->Other()->ASC(), *W->ASC(), UMageHealthDelta::StaticClass(), -3);
            TestTrue(TEXT("Damage cancels construction"), W->Phase == P::Stagger);
            W->ResetRound(true);
            W->Enter(P::Neutral);
            Draw(16);
            W->Until = W->Now();
            Step++;
            return false;
        }
        if (Step == -1)
        {
            TestTrue(TEXT("Ready"), W->Phase == P::Ready);
            TestTrue(TEXT("Prepare is free"), W->Mana() == 100);
            Step++;
            return false;
        }
        int I = Step / 2;
        if (Step == 56)
        {
            W->ResetRound(true);
            W->Other()->ResetRound(true);
            W->Enter(P::Neutral);
            W->Other()->Enter(P::Neutral);
            W->Locked = true;
            Draw(0);
            Wait = W->Now() + .45f;
            Step++;
            return false;
        }
        if (Step == 57)
        {
            if (W->Phase != P::Ready)
                return false;
            W->Command(C::Confirm);
            Wait = W->Now() + 1.3f;
            Step++;
            return false;
        }
        if (Step == 58)
        {
            TestTrue(TEXT("Live lock-on Arc Bolt actually damaged the rival"), W->Other()->Health() < 1000);
            W->Other()->Enter(P::Neutral);
            W->Other()->Command(C::Dodge);
            TestTrue(TEXT("Arc Bolt delivered a contact response"), W->Other()->LastImpactSpell == ETechnique::ArcBolt);
            const float PriorImpact = W->Other()->LastImpactAt;
            float HP = W->Other()->Health();
            W->Strike(W->Def(ETechnique::IceLance), W->Rival->GetActorLocation(), 1, true);
            TestEqual(TEXT("Evasion prevents damage"), W->Other()->Health(), HP);
            TestEqual(TEXT("Evasion prevents impact"), W->Other()->LastImpactAt, PriorImpact);
            W->Other()->ResetRound(true);
            W->Other()->Enter(P::Neutral);
            W->Strike(W->Def(ETechnique::IceLance), W->Rival->GetActorLocation(), 1, true);
            TestTrue(TEXT("Centered hit has directional recoil"), !W->Other()->ReactionAxis.IsNearlyZero());
            TestTrue(TEXT("Ice Lance chills"), W->Other()->Chill > W->Now());
            W->Strike(W->Def(ETechnique::ThermalShock), W->Rival->GetActorLocation(), 1, true);
            TestTrue(TEXT("Thermal conversion consumes chill"), W->Other()->Chill == 0 && W->Other()->Health() == 720);
            W->ResetRound(true);
            W->Other()->ResetRound(true);
            W->Enter(P::Neutral);
            W->Other()->Enter(P::Neutral);
            W->Other()->Bot = true;
            W->Other()->NextThink = 0;
            Wait = W->Now() + 2.3f;
            Step++;
            return false;
        }
        if (Step == 59)
        {
            // Mana can regenerate to full after an inexpensive cast between latent frames.
            TestTrue(TEXT("Bot committed a release and started cooldown"),
                     W->Other()->LastSpend >= Wait - 2.31f &&
                         W->Other()->Ends.ContainsByPredicate([](float End) { return End > 0.f; }));

            W->ResetRound(true);
            W->Other()->ResetRound(true);
            for (int Round = 1; Round <= 2; Round++)
            {
                W->Enter(P::Neutral);
                W->Other()->Enter(P::Neutral);
                MageCombat::ApplyDelta(*W->ASC(), *W->Other()->ASC(), UMageHealthDelta::StaticClass(), -1000);
                W->UpdateRound();
                TestEqual(TEXT("Round win"), W->Wins, Round);
            }
            TestTrue(TEXT("Best of three"), W->Phase == P::Finished);
            W->Command(C::Rematch);
            TestTrue(TEXT("Rematch"), W->Wins == 0 && W->Other()->Health() == 1000);
            return true;
        }
        if (Step % 2 == 0)
        {
            W->ResetRound(false);
            W->Other()->ResetRound(false);
            W->Enter(P::Neutral);
            W->Other()->Enter(P::Neutral);
            if (I == 20)
                W->Locked = true;
            Draw(I);
            TestTrue(TEXT("Valid pattern"), int(W->Current) == I && W->Choosing());
            W->Enter(P::Ready, 1);
            W->Command(C::Confirm);
            W->Command(C::Confirm);
            TestTrue(TEXT("Startup"), W->Phase == P::Casting);
            W->Command(C::Dodge);
            TestTrue(TEXT("Committed"), W->Phase == P::Casting);
            // Exercise real windup, ground marks and release timing on the two presentation captures.
            if (I == 16 || I == 22)
            {
                Wait = W->Until + .10f;
                ++Step;
                return false;
            }
            W->Until = W->Now();
            const bool Delayed = I == 7 || I == 17 || I == 19 || I == 20 || I == 26;
            Wait = W->Now() + (Delayed ? .99f : .1f);
        }
        else
        {
            auto &T = W->Rules.Techniques[I];
            TestTrue(*T.Label, W->Ends[I] > 0 && W->Mana() < 100);
            AddInfo(FString::Printf(TEXT("Released %s mana %.1f CD %.2f"), *T.Label, W->Mana(), W->Ends[I] - W->Now()));
            W->Enter(P::Neutral);
            Draw(I);
            TestTrue(TEXT("Cooldown shared"), !W->Choosing());
            if (I == 6 || I == 16)
            {
                TestTrue(TEXT("Full flight enabled"), M->GetCharacterMovement()->IsFlying());
                if (I == 16)
                {
                    AirStart = M->GetActorLocation();
                    Wait = W->Now() + .30f;
                    Step = 103;
                    return false;
                }
            }
            if (I == 21)
                Wait = W->Now() + 2.f; // Let the previous burst clear before the meteor capture.
            if (I == 22)
            {
                for (TActorIterator<AWeaveForm> It(World); It; ++It)
                    if (It->Kind == EFormKind::Meteor)
                    {
                        TestEqual(TEXT("Meteor has solid body"),
                                  It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ForgeRock")).Num(),
                                  1);
                        AirStart = It->GetActorLocation();
                        Wait = It->Birth + .73f;
                        Step = 104;
                        return false;
                    }
                AddError(TEXT("Missing meteor"));
            }
            if (I == 24)
            {
                W->Enter(P::Neutral);
                W->Command(C::Shard);
                TestEqual(TEXT("One shard spent"), W->Shards, 2);
            }
            if (I == 25)
            {

                FScreenshotRequest::RequestScreenshot(
                    FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("InscribedPrison.png")), false,
                    false);
            }
        }
        Step++;
        return false;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif

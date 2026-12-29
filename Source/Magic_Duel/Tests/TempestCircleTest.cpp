#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "../ArcaneWeaving.h"
#include "../MageCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Editor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraSystemInstanceController.h"
#include "NiagaraEmitterInstance.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PlayInEditorDataTypes.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTempestCircleTest, "MagicDuel.Art.TempestCircle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTempestCircleTest::RunTest(const FString &)
{
    auto *Settings = DuplicateObject(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
    Settings->SetPlayNetMode(PIE_Standalone);
    Settings->SetPlayNumberOfClients(1);
    FRequestPlaySessionParams Request;
    Request.EditorPlaySettings = Settings;
    Request.GlobalMapOverride = TEXT("/Game/Tests/L_MageSandbox");
    Request.bAllowOnlineSubsystem = false;
    GEditor->RequestPlaySession(Request);
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand(
        [this, Start = -1.f, Step = 0, Frame = 0, School = 1, CheckedTrails = false, Original = TWeakObjectPtr<UMaterialInterface>(),
         ReviewIndex = 0, FirstSerial = -1, MoveStep = 0, Deadline = 0.f, Origin = FVector::ZeroVector, Sites = TArray<FVector>(), Limit = FPlatformTime::Seconds()+100]() mutable
        {
            if (FPlatformTime::Seconds() > Limit)
            {
                AddError(TEXT("Tempest test timed out"));
                return true;
            }
            UWorld *World = GEditor->PlayWorld;
            auto *PC = World ? World->GetFirstPlayerController() : nullptr;
            auto *M = PC ? Cast<AMageCharacter>(PC->GetPawn()) : nullptr;
            if (!M || !M->GetAbilitySystemComponent() || World->GetTimeSeconds() < 1)
                return false;
            auto *W = M->Weaving.Get();
            const bool Seals = FParse::Param(FCommandLine::Get(), TEXT("ReviewSeals"));
            constexpr int SealKeys[] = {1,2,4,8,3,5,9,6,10,12};
            if (Seals)
                School = ReviewIndex < 4 ? SealKeys[ReviewIndex] : 1;
            const bool ArcReview = FParse::Param(FCommandLine::Get(), TEXT("ReviewArc"));
            constexpr int ArcPairs[] = {12, 5, 9, 3};
            const bool WindReview = FParse::Param(FCommandLine::Get(), TEXT("ReviewWind"));
            constexpr int WindPairs[] = {0, 3, 6, 10};
            if (WindReview)
                School = ReviewIndex == 0 ? 2 : 1;
            const bool FrostOnly = FParse::Param(FCommandLine::Get(), TEXT("FilmFrost"));
            if (FrostOnly)
                School = 8;
            const bool All = FParse::Param(FCommandLine::Get(), TEXT("FilmCharges"));
            const bool Air = School == 2 || (FParse::Param(FCommandLine::Get(), TEXT("FilmAir")) &&
                             !(School == 1 && Frame > 0 && FParse::Param(FCommandLine::Get(), TEXT("FilmBoth"))));
            const bool Elements = Seals || ArcReview || WindReview || FParse::Param(FCommandLine::Get(), TEXT("FusionReview")) || FrostOnly || Air || (All && (Frame == 0 || School != 1)) || FParse::Param(FCommandLine::Get(), TEXT("FilmElements"));
            if (!Seals && !WindReview && !ArcReview && Elements && School == 1 && !FParse::Param(FCommandLine::Get(), TEXT("FusionReview")))
                School = Air ? 2 : 4;
            auto *Body = Air ? W->AirBody.Get() : School == 4 ? W->FlameBody.Get() : School == 8 ? W->FrostBody.Get() : W->BodyLightning.Get();
            auto *Overlay = School == 1 ? W->LightningOverlay.Get() : Air ? W->AirOverlay.Get()
                                       : School == 4 ? W->FlameOverlay.Get() : W->FrostOverlay.Get();
            int Pair = 0;
            FParse::Value(FCommandLine::Get(), TEXT("FilmFusion="), Pair);
            constexpr int Pairs[] = {12, 3, 5, 9, 6, 10};
            const bool Cycle = FParse::Param(FCommandLine::Get(), TEXT("CycleFusion"));
            if (Cycle)
                Pair = Pairs[ReviewIndex];
            if (WindReview)
                Pair = WindPairs[ReviewIndex];
            if (ArcReview)
                Pair = ArcPairs[ReviewIndex];
            if (Seals && ReviewIndex >= 4)
                Pair = SealKeys[ReviewIndex];
            const auto* Look = W->FusionLooks.Find(Pair);
            if (Pair && !TestNotNull(TEXT("Fusion preset"), Look))
                return true;
            if (Look)
            {
                Body = Look->First.System.Get();
                Overlay = Look->Skin.Get();
            }
            const int First = Pair & -Pair;
            auto Circle = Inscription::Example(Look ? First : School, Pair ^ First, EFinish::None);
            if (!Step)
            {
                Original = M->GetMesh()->GetOverlayMaterial();
                if (!TestNotNull(TEXT("Body effect"), Body) || (Elements && !TestNotNull(TEXT("Overlay"), Overlay)) ||
                    !TestNotNull(TEXT("Strike effect"), W->GroundLightning.Get()))
                    return true;
                Body->WaitForCompilationComplete(false, false);
                W->GroundLightning->WaitForCompilationComplete(false, false);
                W->Enter(EWeavePhase::Neutral);
                W->BeginInk(W->Ink.Serial + 1);
                Start = W->Now();
                FirstSerial = W->Ink.Serial;
                Step = 1;
            }
            if (Seals && Look)
            {
                // Exercise the actual lift-and-resume path for pairs.
                if (Step == 1 && !W->Ink.Sustained && W->Ink.Schools != Pair &&
                    W->Ink.Serial == FirstSerial)
                {
                    auto Base = Inscription::Example(First, 0, EFinish::None);
                    const float Elapsed = W->Now() - Start;
                    if (Elapsed < .58f)
                    {
                        Base.SetNum(FMath::Min(Base.Num(), 2 + int(Elapsed * 42)));
                        W->PreviewInk(W->Ink.Serial, Base);
                    }
                    else
                    {
                        W->FinishInk(W->Ink.Serial, Base);
                        TestTrue(TEXT("First seal held"), W->Ink.Sustained && W->Ink.Schools == First);
                    }
                }
                if (W->Ink.Serial == FirstSerial && W->Now() - Start >= 1.22f)
                {
                    W->BeginInk(W->Ink.Serial + 1);
                    Start = W->Now();
                }
                Circle = Inscription::Example(Pair ^ First, 0, EFinish::None);
            }
            const bool HoldingFirst = Seals && Look && W->Ink.Serial == FirstSerial;
            const float Age = W->Now() - Start;
            const bool Moving = FParse::Param(FCommandLine::Get(), TEXT("MoveCharge"));
            const float CancelAt = Moving ? 3.95f : Elements ? 2.65f : 4.2f;
            if ((Look || FrostOnly || Air) && FParse::Param(FCommandLine::Get(), TEXT("IceClose")))
            {
                if (auto *Arm = M->FindComponentByClass<USpringArmComponent>())
                {
                    Arm->bUsePawnControlRotation = false;
                    Arm->TargetArmLength = 221.f;
                    Arm->SocketOffset = FVector::ZeroVector;
                    Arm->TargetOffset = FVector(0,0,6);
                    Arm->SetRelativeRotation(FRotator(-9,Look ? 165.f : -106.f,0));
                }
            }
            if (!HoldingFirst && Step == 1 && Age < .65f)
            {
                Circle.SetNum(FMath::Clamp(2 + int(Age*35), 2, FMath::Min(23, Circle.Num())));
                W->PreviewInk(W->Ink.Serial, Circle);
            }
            else if (!HoldingFirst && Step == 1)
            {
                W->PreviewInk(W->Ink.Serial, Circle);
                if (W->Ink.Schools == (Look ? Pair : School))
                    Step = 2;
            }
            else if (Step == 2 && Age >= 1.15f)
            {
                W->FinishInk(W->Ink.Serial, Circle);
                TestTrue(TEXT("Sustained circle"), W->Ink.Sustained);
                Step = 3;
            }
            else if (Step == 3 && Moving && MoveStep == 0 && Age > 1.52f)
            {
                Origin = M->GetActorLocation();
                Deadline = W->Until;
                W->Command(EWeaveCommand::Jump);
                ++MoveStep;
            }
            else if (Step == 3 && Moving && MoveStep == 1 && Age > 1.8f)
            {
                TestTrue(TEXT("Jump with held seal"), M->GetActorLocation().Z > Origin.Z + 10);
                ++MoveStep;
            }
            else if (Step == 3 && Moving && MoveStep == 2 && Age > 2.66f)
            {
                W->Command(EWeaveCommand::Dodge);
                TestTrue(TEXT("Dodge with held seal"), W->Phase == EWeavePhase::Dodging);
                ++MoveStep;
            }
            else if (Step == 3 && Age >= CancelAt)
            {
                if (Moving)
                {
                    TestTrue(TEXT("Dodge moved"), FVector::Dist2D(Origin,M->GetActorLocation()) > 35);
                    TestTrue(TEXT("Seal resumed"), W->Phase == EWeavePhase::Drawing && W->Ink.Sustained);
                    TestEqual(TEXT("Expiry unchanged"), W->Until, Deadline);
                }
                if (!Elements || (Pair & 1))
                    TestTrue(TEXT("Distinct strikes while sustained"), Sites.Num() >= 2);
                else if (Pair)
                    TestTrue(TEXT("No Tempest in this fusion"), Sites.IsEmpty());
                W->Command(EWeaveCommand::Cancel);
                Step = 4;
            }
            int Scatter = 0, Other = 0, Contact = 0, Overflow = 0, Bodies = 0, Bolts = 0, Trails = 0;
            TInlineComponentArray<UNiagaraComponent*> FX(M);
            for (auto *C : FX)
            {
                if ((FrostOnly || Air) && C->GetAsset() && C->GetAsset() == (Air ? W->AirRibbons.Get() : W->FrostRibbons.Get()) &&
                    C->GetAttachParent() == M->GetMesh() && C->IsActive())
                {
                    ++Trails;
                    if (Step == 3 && Age >= 1.8f && !CheckedTrails)
                    {
                        CheckedTrails = true;
                        auto Controller = C->GetSystemInstanceController();
                        if (Controller)
                            Controller->WaitForConcurrentTickAndFinalize(false);
                        auto *Instance = Controller ? Controller->GetSystemInstance_Unsafe() : nullptr;
                        bool HasPoints = false;
                        if (Instance)
                        {
                            for (auto &Emitter : Instance->GetEmitters())
                            {
                                const auto Width = FNiagaraDataSetAccessor<float>::CreateReader(
                                    Emitter->GetParticleData(), TEXT("RibbonWidth"));
                                if (Emitter->GetNumParticles() > 1 && Width.GetSafe(0, 0.f) > 0.f)
                                {
                                    UE_LOG(LogTemp, Display, TEXT("Charge ribbon points %d width %.1f"),
                                           Emitter->GetNumParticles(), Width.GetSafe(0, 0.f));
                                    HasPoints = true;
                                }
                            }
                        }
                        TestTrue(TEXT("Charge ribbon points with width"), HasPoints);
                    }
                }
                if ((Air || (Pair & 2)) && C->IsActive() && C->GetAsset() == W->WindScatter.Get())
                    ++Scatter;
                if (Look && C->IsActive() && C->GetAttachParent() == M->GetMesh())
                {
                    Other += C->GetAsset() == Look->Second.System.Get();
                    Contact += C->GetAsset() == Look->Contact.System.Get();
                }
                if (School == 4 && W->PyreOverflow.Get() && C->GetAsset() == W->PyreOverflow.Get() &&
                    C->GetAttachParent() == M->GetMesh() && C->IsActive())
                    ++Overflow;
                if (C->GetAsset() == Body && C->GetAttachParent() == M->GetMesh() && C->IsActive())
                    ++Bodies;
                if (C->GetAsset() == W->GroundLightning && C->IsActive())
                {
                    ++Bolts;
                    if (!Pair || Step == 3)
                        Sites.AddUnique(C->GetComponentLocation());
                }
            }
            if (Step == 2 && Age > .92f && Age < 1.1f)
            {
                TestEqual(TEXT("Body before releasing RMB"), Bodies, 1);
                if (FrostOnly || Air)
                    TestEqual(TEXT("Charge trails attached"), Trails, 1);
                if (!Elements)
                    TestTrue(TEXT("Bolt before releasing RMB"), !Sites.IsEmpty());
            }
            if (Step == 3 && Age > 1.25f)
                TestEqual(TEXT("One body charge during sustain"), Bodies, 1);
            if ((Step == 2 || Step == 3) && Age > .92f)
            {
                auto *MID = Cast<UMaterialInstanceDynamic>(M->GetMesh()->GetOverlayMaterial());
                TestTrue(TEXT("Charge overlay"), MID && MID->Parent == Overlay);
            }
            if (Step == 3 && Moving)
            {
                TestEqual(TEXT("Moving body"), Bodies, 1);
                if ((Air || (Pair & 2)) && !W->WindScatter.IsNull())
                    TestEqual(TEXT("Leaves and sparkles"), Scatter, 1);
                if (Look)
                {
                    TestEqual(TEXT("Second element"), Other, 1);
                    TestEqual(TEXT("Boundary layer"), Contact, 1);
                }
                if (FrostOnly || Air)
                    TestEqual(TEXT("Moving ribbons"), Trails, 1);
                if (School == 4 && !W->PyreOverflow.IsNull())
                    TestEqual(TEXT("Rising flames"), Overflow, 1);
                TestTrue(TEXT("Moving overlay"), M->GetMesh()->GetOverlayMaterial() != Original.Get());
            }
            if (Step == 4 && Age > CancelAt + .045f && Age < CancelAt + W->AuraReleaseSeconds * .8f)
                TestTrue(TEXT("Skin persists during release"), M->GetMesh()->GetOverlayMaterial() != Original.Get());
            if (Step == 4 && Age > CancelAt + W->AuraReleaseSeconds + .05f)
            {
                TestEqual(TEXT("Clear effects on cancel"), Bodies + Bolts + Trails + Overflow + Contact + Other + Scatter, 0);
                TestTrue(TEXT("Restore outline"), M->GetMesh()->GetOverlayMaterial() == Original.Get());
            }
            TestTrue(TEXT("Bounded strikes"), Bolts <= 4);
            if (All || Elements || FParse::Param(FCommandLine::Get(), TEXT("FilmTempest")))
            {
                auto *View = World->GetGameViewport()->Viewport;
                TArray<FColor> Pixels;
                FString Folder = FrostOnly ? TEXT("FrostLook") : All ? TEXT("ChargeReview") :
                                 Air ? TEXT("WindLook") : Elements ? TEXT("ElementReview") : TEXT("TempestReview");
                if (Moving && !All)
                    Folder = FString(TEXT("Surge")) / (Air ? TEXT("Air") : FrostOnly ? TEXT("Frost") :
                                                       Elements ? TEXT("Pyre") : TEXT("Tempest"));
                if (Look)
                    Folder = FString::Printf(TEXT("Fusions/F%d"), Pair);
                if (Air && Moving && !All)
                    Folder = TEXT("Zephyr/Air");
                if (WindReview)
                    Folder = Pair ? FString::Printf(TEXT("Crosswind/F%d"), Pair) : TEXT("Crosswind/Air");
                if (ArcReview)
                    Folder = FString::Printf(TEXT("ArcFlash/F%d"), Pair);
                if (Seals)
                {
                    Folder = FString::Printf(TEXT("Sigil/F%d"), SealKeys[ReviewIndex]);
                    if (Step == 3 && Age > 1.3f && Age < 1.65f)
                    {
                        auto* Target = W->Rules.Styles.FindChecked(SealKeys[ReviewIndex]).SealSystem.Get();
                        int Visible = 0;
                        for (auto* C : FX)
                            if (C->ComponentHasTag(TEXT("InscriptionSeal")) && C->IsActive() && C->GetAsset() == Target)
                            {
                                ++Visible;
                                auto Ctrl = C->GetSystemInstanceController();
                                if (Ctrl)
                                    Ctrl->WaitForConcurrentTickAndFinalize(false);
                                auto* Sim = Ctrl ? Ctrl->GetSystemInstance_Unsafe() : nullptr;
                                int Live = 0;
                                if (Sim)
                                    for (auto& E : Sim->GetEmitters())
                                        Live += E->GetNumParticles() > 0;
                                TestEqual(TEXT("Circle, Ring and Fountain emitting"), Live, 3);
                            }
                        TestEqual(TEXT("One active casting system"), Visible, 1);
                        auto* Mat = W->Rules.Styles.FindChecked(SealKeys[ReviewIndex]).SealMaterial.Get();
                        TestTrue(TEXT("Loaded authored seal"), Mat && Mat->GetPathName().StartsWith(TEXT("/Game/MyVFX/Magic_Circles/")));
                    }
                }
                const auto Path = FPaths::ProjectSavedDir() / Folder / FString::Printf(TEXT("%04d.bgra"), Frame++);
                if (Frame == 1)
                    UE_LOG(LogTemp,Display,TEXT("Tempest video %dx%d"),View->GetSizeXY().X,View->GetSizeXY().Y);
                if (!View->ReadPixels(Pixels) || !FFileHelper::SaveArrayToFile(
                    TArrayView<const uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()),Pixels.Num()*sizeof(FColor)),*Path))
                {
                    AddError(TEXT("Failed to capture Tempest"));
                    return true;
                }
            }
            if (Age < CancelAt + .45f)
                return false;
            if (FrostOnly || Air)
                TestTrue(TEXT("Checked ribbon simulation"), CheckedTrails);
            TestEqual(TEXT("Recognized and cancelled"), Step, 4);
            if (School == 8 && All)
            {
                School = 2;
                Step = 0;
                return false;
            }
            if (School == 2 && (All || FParse::Param(FCommandLine::Get(), TEXT("FilmBoth"))))
            {
                School = 1;
                Step = 0;
                return false;
            }
            if (!Seals && School == 4 && (!Moving || All))
            {
                School = 8;
                Step = 0;
                return false;
            }
            UE_LOG(LogTemp,Display,TEXT("Tempest sites %d frames %d"),Sites.Num(),Frame);
            const int ReviewCount = Seals ? UE_ARRAY_COUNT(SealKeys) : ArcReview ? UE_ARRAY_COUNT(ArcPairs) : WindReview ? UE_ARRAY_COUNT(WindPairs) :
                                    Cycle ? UE_ARRAY_COUNT(Pairs) : 0;
            if (++ReviewIndex < ReviewCount)
            {
                CheckedTrails = false;
                Sites.Reset();
                Step = Frame = MoveStep = 0;
                Limit = FPlatformTime::Seconds() + 100;
                return false;
            }
            return true;
        }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif

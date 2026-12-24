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
        [this, Index = 0, Frame = -2, Shot = 0, Wait = 0.f, Deadline = FPlatformTime::Seconds() + 600]() mutable {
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
            const bool Movement = Film && FParse::Param(FCommandLine::Get(), TEXT("MovementReview"));
            if (Film && Frame >= 0)
            {
                auto *Viewport = World->GetGameViewport()->Viewport;
                TArray<FColor> Pixels;
                const auto Size = Viewport->GetSizeXY();
                const auto Path = FPaths::ProjectSavedDir() / (Movement ? TEXT("MotionReview") : TEXT("Reels")) / FString::Printf(TEXT("%02d_%04d.bgra"), Index+1, Shot++);
                if (!Viewport->ReadPixels(Pixels) || Pixels.Num() != Size.X * Size.Y ||
                    !FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()),
                                                  Pixels.Num()*sizeof(FColor)), *Path))
                {
                    AddError(TEXT("Viewport capture failed"));
                    return true;
                }
                if (Shot == 1)
                    UE_LOG(LogTemp, Display, TEXT("Film %d %dx%d"), Index+1, Size.X, Size.Y);
                if (Index == 16 && Shot >= 36 && Shot < 68)
                    M->AddMovementInput(M->GetActorRightVector(), Shot < 52 ? .64f : -.64f);
                if (Index == 24 && Shot == 33)
                    W->Command(EWeaveCommand::Shard);
                if (W->Now() < Wait)
                    return false;
                if (Index != 28 && !TestTrue(TEXT("Cast released"), W->Ends[Index] > W->Now()))
                    return true;
                UE_LOG(LogTemp, Display, TEXT("End film %d frames %d"), Index+1, Shot);
                Shot = 0;
                Frame = -1;
                ++Index;
                if (Index >= (Movement ? 29 : 28))
                    return true;
                Wait = W->Now() + .48f;
                return false;
            }
            if (W->Now() < Wait)
                return false;
            using P = EWeavePhase;
            if (Frame == -2)
            {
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
                    Arm->TargetArmLength = 469;
                    Arm->bEnableCameraLag = false;
                    Arm->bUsePawnControlRotation = false;
                    Arm->SetAbsolute(false, true, false);
                    auto View = (W->Rival->GetActorLocation() - M->GetActorLocation()).Rotation();
                    View.Yaw += 36;
                    View.Pitch = -12;
                    Arm->SetWorldRotation(View);
                    Arm->SocketOffset.Y = -185;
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
                W->ResetRound(true);
                W->Other()->ResetRound(true);
                W->Other()->Enter(P::Neutral);
                W->Enter(P::Neutral);
                W->Locked = true;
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
                if (!TestNotNull(TEXT("Artwork"), Art))
                    return true;
                TestTrue(TEXT("Active art"), Art->Travel || Art->Burst);
                TestTrue(TEXT("Mesh layers"), !Art->Strokes.IsEmpty());
                if (auto *FX = Art->Travel ? Art->Travel.Get() : Art->Burst.Get())
                {
                    FX->WaitForCompilationComplete(false, false);
                    TestTrue(*FX->GetName(), FX->IsValid() && FX->IsReadyToRun());
                }
                for (auto &S : Art->Strokes)
                    TestTrue(*S.Label, S.Mesh && S.Surface);
                W->Current = Id;
                W->Enter(P::Ready, 2);
                W->Command(EWeaveCommand::Confirm);
                if (!TestTrue(TEXT("Startup"), W->Phase == P::Casting))
                    return true;
                Wait = W->Until;
                if (Film)
                    Wait += Index == 16 ? (Movement ? 4.5f : 3.3f) : Movement && Index == 6 ? 2.1f : Index == 27 || Index == 14 ? 3.6f :
                            Index == 22 || Index == 17 || Index == 24 || Index == 11 ? 2.25f : 1.45f;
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

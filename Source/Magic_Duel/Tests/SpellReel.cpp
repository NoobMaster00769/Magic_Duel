#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "../ArcaneWeaving.h"
#include "../MageCharacter.h"
#include "../MageCombatAttributes.h"
#include "../MageCombatEffect.h"
#include "../MageSandbox.h"
#include "AbilitySystemComponent.h"
#include "Editor.h"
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
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Index = 0, Frame = -2, Wait = 0.f,
                                                          Deadline = FPlatformTime::Seconds() + 300]() mutable {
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
        if (W->Now() < Wait)
            return false;
        using P = EWeavePhase;
        if (Frame == -2)
        {
            W->Command(EWeaveCommand::Bot);
            if (!TestNotNull(TEXT("Practice rival"), W->Other()))
                return true;
            W->Other()->Bot = false;
            auto *Arm = M->FindComponentByClass<USpringArmComponent>();
            Arm->TargetArmLength = 650;
            Arm->bEnableCameraLag = false;
            Arm->bUsePawnControlRotation = false;
            Arm->SetAbsolute(false, true, false);
            auto View = (W->Rival->GetActorLocation() - M->GetActorLocation()).Rotation();
            View.Yaw += 26;
            View.Pitch = -13;
            Arm->SetWorldRotation(View);
            Arm->SocketOffset.Y = -190;
            Frame = -1;
        }
        if (Frame == -1)
        {
            W->ResetRound(true);
            W->Other()->ResetRound(true);
            W->Other()->Enter(P::Neutral);
            W->Enter(P::Neutral);
            W->Locked = true;
            const auto Id = static_cast<ETechnique>(Index);
            const auto *Art = W->Art(Id);
            if (!TestNotNull(TEXT("Artwork"), Art))
                return true;
            TestTrue(TEXT("Authored layers"), !Art->Strokes.IsEmpty());
            for (auto &S : Art->Strokes)
                TestTrue(*S.Label, S.Mesh && S.Surface);
            W->Current = Id;
            W->Enter(P::Ready, 2);
            W->Command(EWeaveCommand::Confirm);
            if (!TestTrue(TEXT("Startup"), W->Phase == P::Casting))
                return true;
            Wait = W->Until;
            Frame = 0;
            return false;
        }
        if (Frame == 0)
        {
            if (W->Ends[Index] <= W->Now())
                return false;
            Wait = W->Now() + .065f;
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
            Wait = W->Now() + (Frame == 1 ? .085f : Frame == 2 ? .125f : Frame == 3 ? .20f : Frame == 4 ? .29f : .68f);
            ++Frame;
            return false;
        }
        ++Index;
        if (Index == 22)
            ++Index;
        Frame = -1;
        return Index >= 28;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif

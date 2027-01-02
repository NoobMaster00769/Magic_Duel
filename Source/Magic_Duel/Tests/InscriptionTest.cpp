#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "../ArcaneWeaving.h"
#include "../MageCharacter.h"
#include "../SpellWorld.h"
#include "Components/BoxComponent.h"
#include "Editor.h"
#include "NiagaraComponent.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Misc/AutomationTest.h"
#include "PlayInEditorDataTypes.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInscriptionShapes, "MagicDuel.Inscription.Shapes",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInscriptionShapes::RunTest(const FString &)
{
    FWeaveRules Rules;
    int Cases = 0;
    for (int Bit : {2, 8})
        for (float Width : {.45f, .73f, 1.f, 1.6f})
            for (int Gap : {0, 2, 3})
            {
                FInscriptionTrace Path;
                Path.Points = Inscription::Example(Bit, 0, EFinish::None);
                Path.Points.SetNum(Path.Points.Num() - Gap);
                for (int j = 1; j < Path.Points.Num(); ++j)
                {
                    auto &Q = Path.Points[j];
                    Q.X = FMath::RoundToInt(Width * Q.X + Q.Y * .06) + j % 3 - 1;
                    Q.Y += j % 4 - 2;
                }
                Inscription::Parse(Path, Rules);
                TestTrue(*FString::Printf(TEXT("Imperfect %d width %.2f gap %d got %d"), Bit, Width, Gap, Path.Schools),
                         Path.Schools == Bit);
            }
    for (const auto &T : Rules.Techniques)
    {
        for (int Bit : {1, 2, 4, 8})
            if (Bit & T.Schools)
            {
                for (float Scale : {.5f, 1.f, 2.f})
                {
                    FInscriptionTrace Trace;
                    Trace.Points = Inscription::Example(Bit, T.Schools ^ Bit, T.Finish);
                    for (int k = 1; k < Trace.Points.Num(); ++k)
                    {
                        auto &P = Trace.Points[k];
                        P.X = FMath::RoundToInt(Scale * P.X * .9f) + (k % 3 - 1);
                        P.Y = FMath::RoundToInt(Scale * P.Y * 1.07f) + (k % 2);
                    }
                    Inscription::Parse(Trace, Rules);
                    TestTrue(
                        *FString::Printf(TEXT("%s first %d scale %.1f mask %d"), *T.Label, Bit, Scale, Trace.Schools),
                        Inscription::Resolve(Trace, Rules) == T.Id);
                    ++Cases;
                }
            }
    }
    TestEqual(TEXT("Mapping coverage"), Cases, 120);
    for (auto Input : {Inscription::Example(1, 1, EFinish::Left), Inscription::Example(8, 0, EFinish::None),
                       Inscription::Example(1, 4, EFinish::Up), TArray<FIntPoint>{{0, 0}, {30, 0}, {4, 2}},
                       TArray<FIntPoint>{{0, 0}, {1, 1}, {3, 2}}})
    {
        FInscriptionTrace Trace;
        Trace.Points = Input;
        Inscription::Parse(Trace, Rules);
        TestTrue(TEXT("Rejected invalid input"), Inscription::Resolve(Trace, Rules) == ETechnique::Count);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInscriptionNet, "MagicDuel.Inscription.Visibility",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInscriptionNet::RunTest(const FString &)
{
    auto *Settings = DuplicateObject(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
    Settings->SetPlayNetMode(PIE_ListenServer);
    Settings->SetRunUnderOneProcess(true);
    Settings->SetPlayNumberOfClients(2);
    FRequestPlaySessionParams Request;
    Request.EditorPlaySettings = Settings;
    Request.GlobalMapOverride = TEXT("/Engine/Maps/Templates/Template_Default");
    Request.bAllowOnlineSubsystem = false;
    GEditor->RequestPlaySession(Request);
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Step = 0, Before = 0,
                                                          Deadline = FPlatformTime::Seconds() + 70.]() mutable {
        if (FPlatformTime::Seconds() > Deadline)
        {
            AddError(FString::Printf(TEXT("Network step %d timed out"), Step));
            return true;
        }
        UWorld *Host = nullptr;
        UWorld *Remote = nullptr;
        for (const auto &Context : GEngine->GetWorldContexts())
            if (Context.WorldType == EWorldType::PIE && Context.World())
            {
                if (Context.World()->GetNetMode() == NM_ListenServer)
                    Host = Context.World();
                if (Context.World()->GetNetMode() == NM_Client)
                    Remote = Context.World();
            }
        if (!Host || !Remote || !Remote->GetFirstPlayerController())
            return false;
        auto *Client = Cast<AMageCharacter>(Remote->GetFirstPlayerController()->GetPawn());
        if (!Client || !Client->GetPlayerState())
            return false;
        AMageCharacter *Authority = nullptr;
        for (TActorIterator<AMageCharacter> It(Host); It; ++It)
            if (It->GetPlayerState() && It->GetPlayerState()->GetPlayerId() == Client->GetPlayerState()->GetPlayerId())
                Authority = *It;
        if (!Authority || !Authority->Weaving->Other())
            return false;
        auto *W = Client->Weaving.Get();
        auto *S = Authority->Weaving.Get();
        auto *Opp = S->Other();
        auto VisibleSeals = [](AMageCharacter *M) {
            int Count = 0;
            for (auto C : M->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("InscriptionSeal")))
            {
                auto *Plate = CastChecked<UStaticMeshComponent>(C);
                if (Plate->IsVisible() && Cast<UMaterialInstanceDynamic>(Plate->GetMaterial(0)))
                    ++Count;
            }
            for (auto* C : M->GetComponentsByTag(UNiagaraComponent::StaticClass(), TEXT("InscriptionSeal")))
                if (C->IsActive() && CastChecked<UNiagaraComponent>(C)->IsVisible())
                    ++Count;
            return Count;
        };
        auto Points = Inscription::Example(8, 2, EFinish::Right);
        if (Step == 0 && S->Phase == EWeavePhase::Neutral && W->Phase == EWeavePhase::Neutral &&
            Host->GetTimeSeconds() > 4)
        {
            W->BeginInk(1);
            Step++;
            return false;
        }
        if (Step == 1 && W->Phase == EWeavePhase::Drawing)
        {
            Points.SetNum(25);
            W->PreviewInk(1, Points);
            Step++;
            return false;
        }
        if (Step == 2 && S->Ink.Schools == 8 && W->Ink.Schools == 8)
        {
            W->FinishInk(1, Inscription::Example(8, 0, EFinish::None));
            Step = 20;
            return false;
        }
        if (Step == 20 && W->Ink.Sustained)
        {
            TestTrue(TEXT("Frost held"), S->Ink.Sustained && S->Ink.Schools == 8);
            W->BeginInk(2);
            W->FinishInk(2, Inscription::Example(2, 0, EFinish::None));
            Step = 21;
            return false;
        }
        if (Step == 21 && W->Ink.Serial == 2 && W->Ink.Sustained)
        {
            TestTrue(TEXT("Fusion held"), S->Ink.Schools == 10);
            W->BeginInk(3);
            W->FinishInk(3, {{0, 0}, {43, 0}});
            Step = 3;
            return false;
        }
        if (Step == 3 && W->Phase == EWeavePhase::Ready && W->Ink.Points == S->Ink.Points)
        {
            TestTrue(TEXT("Authoritative Glacial Prison"),
                     S->Current == ETechnique::GlacialPrison && S->Ink.Schools == 10);
            TestTrue(TEXT("Matching orientation"), S->Ink.Facing.Equals(W->Ink.Facing, .1f));
            TestEqual(TEXT("Local single merged seal"), VisibleSeals(Authority), 1);
            W->Command(EWeaveCommand::Cancel);
            Step++;
            return false;
        }
        if (Step == 4 && S->Phase == EWeavePhase::Neutral)
        {
            Opp->BeginInk(1);
            Opp->FinishInk(1, Points);
            Step++;
            return false;
        }
        if (Step == 5 && W->Other() && W->Other()->Phase == EWeavePhase::Ready)
        {
            TestTrue(TEXT("Remote observer sees matching path"),
                     W->Other()->Ink.Points == Points && W->Other()->Ink.Schools == 10);
            if (VisibleSeals(W->Other()->Mage()) != 1)
                return false;
            TestEqual(TEXT("Remote single merged seal"), VisibleSeals(W->Other()->Mage()), 1);
            auto* Ring = Host->SpawnActor<AWeaveForm>();
            Ring->Init(Opp,ETechnique::GlacialPrison,EFormKind::Prison,
                Authority->GetActorLocation()-FVector(0,0,88),10.f);
            Before = Ring->GetComponentsByTag(UBoxComponent::StaticClass(),TEXT("PrisonWall")).Num();
            Step = 6;
            return false;
        }
        if (Step == 6 || Step == 7)
        {
            for (TActorIterator<AWeaveForm> It(Remote); It; ++It)
            {
                if (It->Kind != EFormKind::Prison) continue;
                const auto Walls = It->GetComponentsByTag(UBoxComponent::StaticClass(),TEXT("PrisonWall"));
                const auto Ice = It->GetComponentsByTag(UNiagaraComponent::StaticClass(),TEXT("PrisonIce"));
                if (Step==6 && Walls.Num()==Before && Ice.Num()==Before)
                {
                    for (TActorIterator<AWeaveForm> ServerRing(Host); ServerRing; ++ServerRing)
                        if (ServerRing->Kind == EFormKind::Prison)
                            FSpellWorld::Resolve(*S,ETechnique::Shatter,
                                ServerRing->GetActorLocation()+FVector(ServerRing->Radius,0,88),*ServerRing);
                    Step = 7;
                    return false;
                }
                if (Step==7 && Walls.Num()==Before-1 && Ice.Num()==Before-1)
                {
                    for (auto* Wall : Walls)
                        TestFalse(TEXT("Remote opening matches server direction"),
                            CastChecked<UBoxComponent>(Wall)->GetRelativeLocation().GetSafeNormal2D().X > .999);
                    return true;
                }
            }
        }
        return false;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif

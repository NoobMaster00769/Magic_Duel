#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "../ArcaneWeaving.h"
#include "../MageCharacter.h"
#include "../MageCombatAttributes.h"
#include "AbilitySystemComponent.h"
#include "Editor.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "PlayInEditorDataTypes.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMageCatalogueTest, "MagicDuel.Sandbox.FullSpellCatalogue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMageCatalogueTest::RunTest(const FString& Parameters)
{
	if (GEditor->PlayWorld) { AddError(TEXT("Stop PIE first.")); return false; }
	auto* Settings = DuplicateObject(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
	Settings->SetPlayNetMode(PIE_Standalone);
	Settings->SetRunUnderOneProcess(true);
	Settings->SetPlayNumberOfClients(1);
	FRequestPlaySessionParams Request;
	Request.EditorPlaySettings = Settings;
	Request.GlobalMapOverride = TEXT("/Game/Tests/L_MageSandbox");
	Request.bAllowOnlineSubsystem = false;
	GEditor->RequestPlaySession(Request);

	enum class EStep { Setup, Inscribe, Confirm, Release, Recover };
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Step = EStep::Setup, Index = 0,
		Deadline = FPlatformTime::Seconds() + 30., Debits = MakeShared<TArray<float>>(), Handle = FDelegateHandle()]() mutable
	{
		using P = EWeavePhase;
		if (FPlatformTime::Seconds() > Deadline)
		{
			AddError(FString::Printf(TEXT("Technique %d timed out at step %d"), Index, int(Step)));
			return true;
		}
		UWorld* World = GEditor->PlayWorld;
		auto* PC = World ? World->GetFirstPlayerController() : nullptr;
		auto* Pawn = PC ? PC->GetPawn<AMageCharacter>() : nullptr;
		auto* W = Pawn ? Pawn->Weaving.Get() : nullptr;
		if (!W || !W->ASC() || World->GetTimeSeconds() < 1.f) { return false; }
		if (Step == EStep::Setup)
		{
			if (!TestEqual(TEXT("Technique count"), W->Rules.Techniques.Num(), int(ETechnique::Count)) ||
				!TestEqual(TEXT("Cooldown slots"), W->Ends.Num(), W->Rules.Techniques.Num())) { return true; }
			W->Command(EWeaveCommand::Bot);
			if (!TestNotNull(TEXT("Duel opponent"), W->Other())) { return true; }
			W->Other()->Bot = false;
			Step = EStep::Inscribe;
			return false;
		}
		auto* Enemy = W->Other();
		if (!Enemy || !Enemy->ASC()) { return false; }
		const auto& T = W->Rules.Techniques[Index];
		auto& Changes = W->ASC()->GetGameplayAttributeValueChangeDelegate(UMageCombatAttributes::GetManaAttribute());
		switch (Step)
		{
		case EStep::Inscribe:
		{
			// Isolate techniques without advancing the actual construction, cast or recovery clocks.
			W->ResetRound(true);
			Enemy->ResetRound(true);
			W->Enter(P::Neutral);
			Enemy->Enter(P::Neutral);
			W->Locked = true;
			const auto* Art = W->Art(T.Id);
			if (!TestTrue(*T.Label, int(T.Id) == Index && Art && (Art->Travel || Art->Burst))) { return true; }
			const int First = T.Schools & -T.Schools;
			const int Serial = W->Ink.Serial + 1;
			W->BeginInk(Serial);
			W->FinishInk(Serial, Inscription::Example(First, T.Schools ^ First, T.Finish));
			if (!TestTrue(*T.Label, W->Choosing() && W->Current == T.Id)) { return true; }
			Deadline = FPlatformTime::Seconds() + 20.;
			Step = EStep::Confirm;
			break;
		}
		case EStep::Confirm:
			if (!W->CanFire()) { return false; }
			// Read the discrete GAS cost before regeneration or flight drain alters the balance.
			Debits->Reset();
			Handle = Changes.AddLambda([Debits](const FOnAttributeChangeData& Change)
			{
				if (Change.NewValue < Change.OldValue) { Debits->Add(Change.OldValue - Change.NewValue); }
			});
			W->Command(EWeaveCommand::Confirm);
			TestTrue(T.Label + TEXT(" startup"), W->Phase == P::Casting && Debits->IsEmpty());
			Step = EStep::Release;
			break;
		case EStep::Release:
			if (W->Phase == P::Casting) { return false; }
			Changes.Remove(Handle);
			TestTrue(T.Label + TEXT(" recovery"), W->Phase == P::Recovery);
			TestTrue(T.Label + TEXT(" mana cost"), T.Cost == 0.f ? Debits->IsEmpty() :
				!Debits->IsEmpty() && FMath::IsNearlyEqual((*Debits)[0], T.Cost, .001f));
			TestTrue(T.Label + TEXT(" release cooldown"), FMath::IsNearlyEqual(W->Ends[Index] - W->Started, T.Cooldown, .001f));
			Step = EStep::Recover;
			break;
		case EStep::Recover:
			if (W->Phase != P::Neutral) { return false; }
			AddInfo(FString::Printf(TEXT("Released and recovered %s"), *T.Label));
			if (++Index == W->Rules.Techniques.Num()) { return true; }
			Step = EStep::Inscribe;
			break;
		default: break;
		}
		return false;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif

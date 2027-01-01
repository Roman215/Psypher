#include "Games/RefinedSceneResource.h"
#include "Games/GameFiles.h"
#include "Presentation/SceneDialoguePage.h"
#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomRack.h"
#include "Sound/RefinedSound.h"
#include "Sound/SoundManager.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/VendorConversation.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	class FSwitchPages final : public ISceneSwitchPages
	{
	public:
		FSwitchPages(const FSceneScript& Script, EReleaseId Release, FRefinedSound& Sound)
			: Script(Script), Release(Release), Sound(Sound) {}

		FVendorStage Stage;
		FSceneBalloonTasks Balloons;
		std::optional<FSceneDialoguePage> Page;
		std::vector<bool> KeptSpeech;

		bool Playing() const override { return Active; }
		void StartPage(uint16 Index, bool PositionActors) override
		{
			const FSceneDialogueText Text{false, {}, {}, Release, {}, EBalloonOffsets::ExtendedMarkers,
				Simulation::EMultiplyAdd::Rounded};
			const auto Previous = Page ? Page->Continuation() : FSceneDialogueContinuation{};
			Page.emplace(Script.Pages[Index], Text, Stage, Balloons, Sound, Random,
				FScenePageEntry{6, Index, EScenePageKind::Switch, -1, 0, PositionActors, false}, Previous);
			Active = true;
		}
		void EndPage(bool KeepSpeech) override
		{
			if (!Active) { return; }
			Page->End(KeepSpeech);
			KeptSpeech.push_back(KeepSpeech);
			Active = false;
		}
		void RewindPage() override { Page->RewindWaitingPage(); }

	private:
		const FSceneScript& Script;
		EReleaseId Release;
		FRefinedSound& Sound;
		Simulation::FMersenneTwister Random;
		bool Active = false;
	};

	FSceneKey TalkKey(ESceneKeyKind Kind, uint16 Tick)
	{
		FSceneKey Key;
		Key.Kind = Kind;
		Key.Start = Tick;
		Key.Length = 10;
		Key.Message = 0;
		Key.Command = "TALK_START";
		return Key;
	}

	FSceneScript SkippableSwitch()
	{
		using enum ESceneKeyKind;
		FSceneScript Script;
		Script.Pages.resize(2);
		for (auto& Page : Script.Pages)
		{
			Page.Length = 28;
			Page.Tracks.resize(2);
		}
		auto& Active = Script.Pages[0].Tracks;
		Active[0].Actor = "vendor_pooka02";
		Active[0].Keys = {TalkKey(Command, 2), TalkKey(Balloon, 8)};
		Active[1].Actor = "player";
		Active[1].Keys = {TalkKey(Command, 3), TalkKey(Command, 8)};
		auto& Waiting = Script.Pages[1].Tracks;
		Waiting[0].Actor = "player";
		Waiting[0].Keys = {TalkKey(Balloon, 7)};
		Waiting[1].Actor = "vendor_pooka02";
		Waiting[1].Keys = {TalkKey(Command, 7)};
		return Script;
	}
}

TEST_CASE("Refined stage switches loop the waiting page and hand back the cast", "[Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	const auto Acf = Files->Read("Sound/os_sound.acf");
	REQUIRE(Acf);
	const auto Config = Cri::FSoundConfiguration::Parse(*Acf);
	REQUIRE(Config);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	enum { Complete, Cancel, Interrupt, Replace, OnePage, Skip };
	constexpr std::array Digests{"b2a088abc02c1583", "3156555b31a5e7ec", "3156555b31a5e7ec",
		"58f3ebebd5667fdb", "90b71fcd98719a42", "9827e31f91751e58"};
	for (int Case = Complete; Case <= Skip; ++Case)
	{
		CAPTURE(Case);
		const auto Resource = LoadRefinedScene(*Files, "EventTxt/TEST1.ODB", Case == OnePage);
		REQUIRE(Resource);
		Cri::FAtomRack Rack(Cri::AtomSpeakers, 48000, 8);
		Cri::FAtomExLibrary Library(Rack, *Config, "FX_NONE");
		FSoundManager Manager(Library);
		FRefinedSound Sound(Manager, 0);
		FSwitchPages Pages(Resource->Script, Release, Sound);
		FSceneSwitchCycle Cycle(6);
		auto& Shared = Pages.Stage.Interaction;
		Shared.InteractionActive = Shared.PlayerExitRequested = true;
		Cycle.Request(Pages, Resource->Script, Shared);
		FOutcome Out;
		for (int Tick = 0; Tick < (Case == Complete ? 373 : 18); ++Tick)
		{
			if (Tick == 3 || (Case == OnePage && Tick == 9)) { Cycle.Request(Pages, Resource->Script, Shared); }
			if (Tick == 7 && Case == Interrupt) { Shared.ConversationStarted = true; }
			if (Tick == 7 && Case == Replace) { Shared.CurrentSwitch = 19; }
			if (Pages.Playing() && Tick != 3)
			{
				Pages.Page->Step(false, Tick == 7 && Case == Skip);
				const auto Reason = Pages.Page->StopReason();
				if (Reason == EScenePageStop::Skipped) { Pages.EndPage(false); }
				Cycle.FinishPass(Pages, Resource->Script, Shared, Reason == EScenePageStop::Exhausted,
					Tick == 7 && Case == Cancel);
			}
			Out.U32(Pages.Page ? Pages.Page->Clock() : 0);
			Out.U32((Pages.Playing() ? 1u : 0u) | (Cycle.AdvancePending() ? 4u : 0u));
			Out.U32(Cycle.InConversation());
			Out.U8(Shared.CurrentSwitch == 6);
			Out.U8(Shared.ConversationStarted);
			Out.U8((Shared.InteractionActive ? 1u : 0u) | (Shared.PlayerExitRequested ? 2u : 0u));
		}
		CHECK(Out.Digest() == Digests[Case]);
		if (Case == Complete || Case == Interrupt || Case == Replace) { CHECK(Pages.KeptSpeech == std::vector<bool>{false,true}); }
		if (Case == Cancel || Case == Skip) { CHECK(Pages.KeptSpeech == std::vector<bool>{false,false}); }
		Cycle.Release(Shared);
		CHECK(Shared.CurrentSwitch == (Case == Replace ? std::optional<uint32>(19) : std::nullopt));
	}
}

TEST_CASE("A scheduled switch follows page changes inside a multi-track skip", "[Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	const auto Acf = Files->Read("Sound/os_sound.acf");
	REQUIRE(Acf);
	const auto Config = Cri::FSoundConfiguration::Parse(*Acf);
	REQUIRE(Config);
	const FRefinedSceneResource Resource{"", SkippableSwitch(), true};
	enum { Request, Cancel, Replace, Interrupt };
	// Tick records from the original task manager, including each actor's action requests.
	constexpr std::array Expected{"c78a4761ac078466", "c193d7fd01681521", "b2e4197cc34461b5", "c193d7fd01681521"};
	for (int Case = Request; Case <= Interrupt; ++Case)
	{
		CAPTURE(Case);
		Cri::FAtomRack Rack(Cri::AtomSpeakers, 48000, 8);
		Cri::FAtomExLibrary Library(Rack, *Config, "FX_NONE");
		FSoundManager Manager(Library);
		FRefinedSound Sound(Manager, 0);
		FVendorStage Stage;
		FSceneBalloonTasks Balloons;
		Simulation::FMersenneTwister Random;
		const FSceneDialogueText Text{false, {}, {}, Release, {}, EBalloonOffsets::ExtendedMarkers,
			Simulation::EMultiplyAdd::Rounded};
		auto& Shared = Stage.Interaction;
		Shared.InteractionActive = Shared.PlayerExitRequested = true;
		FOutcome Out;
		{
			FSceneDialoguePage Scene(Resource, Text, Stage, Balloons, Sound, Random,
				{6, 0, EScenePageKind::Switch, -1, 0, true, false});
			for (int Tick = 0; Tick < 18; ++Tick)
			{
				if (Tick == 3) { Scene.RequestSwitch(); }
				if (Tick == 7 && Case == Replace) { Shared.CurrentSwitch = 19; }
				if (Tick == 7 && Case == Interrupt) { Shared.ConversationStarted = true; }
				const bool Skip = Tick == (Case == Request ? 4 : 7) || Tick == 12;
				Scene.UpdateTask(Tick == 3, Skip, ESceneCueTiming::Authored, Tick == 7 && Case == Cancel);
				Out.U16(Scene.TaskSequence().Steps()[0]);
				Out.U8(Scene.Continuation().RestartVoice);
				for (unsigned I = 0; I < 2; ++I)
				{
					auto& Actions = Stage.Cast[I].Actions;
					Out.U8(static_cast<uint32>(Actions.size()));
					for (const auto Action : Actions) { Out.U8(Action); }
					Actions.clear();
				}
				Out.U32(Scene.Clock());
				Out.U32((Scene.Playing() ? 1u : 0u) | (Scene.SwitchCycle().AdvancePending() ? 4u : 0u));
				Out.U32(Scene.SwitchCycle().InConversation());
				Out.U8(Shared.CurrentSwitch == 6);
				Out.U8(Shared.ConversationStarted);
				Out.U8((Shared.InteractionActive ? 1u : 0u) | (Shared.PlayerExitRequested ? 2u : 0u));
			}
		}
		CHECK(Out.Digest() == Expected[Case]);
		CHECK(Shared.CurrentSwitch == (Case == Replace ? std::optional<uint32>(19) : std::nullopt));
	}
}

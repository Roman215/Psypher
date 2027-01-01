#include "Games/GameFiles.h"
#include "Simulation/ScenePagePlayback.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <algorithm>

using namespace Psypher;

namespace
{
	class FActors final : public IScenePageActors
	{
	public:
		uint8 Action = 0, Event = 0;
		bool VoicePreparing = false;
		bool PageVoicePreparing() const override { return VoicePreparing; }
		void ResumePageVoice() override {}
		void SetDeferredAnimation(uint32, int16 Animation, bool) override { Animations.push_back(Animation); }
		void CloseBalloonsAndStopVoice() override { Events.insert(Events.end(), {4,5}); }
		std::optional<uint32> FindActor(std::string_view Name) override
		{
			return Name == "missing" ? std::nullopt : std::optional<uint32>(1);
		}
		void StepTrack(uint32, uint16 Index, const FSceneTrack& Data, FSceneTrackPlayback& Playback,
			const FSceneTrackTick& Tick) override
		{
			if (!Tick.Key) { return; }
			const auto& Key = Data.Keys[*Tick.Key];
			if (Key.Kind == ESceneKeyKind::Balloon)
			{
				Event = Tick.RestartVoice ? 3 : 2;
				Events.push_back(Event);
			}
			if (Key.Kind == ESceneKeyKind::Command)
			{
				const auto Result = DispatchRefinedSceneCommand(Key, {0,Index,*Tick.Key},
					ESceneCommandTable::Player, {}, Playback);
				if (Result.Action) { Action = Result.Action->Action; }
			}
		}
		std::vector<int16> Animations;
		std::vector<uint8> Events;
	};
}

TEST_CASE("The Refined page clock restores the warrior's out-of-order dialogue cue", "[Simulation][Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Bytes = Files->Read("EventTxt/US_A2_1_5.ODB");
	REQUIRE(Bytes);
	const auto Script = ReadSceneScript(*Bytes);
	REQUIRE(Script);
	FScenePage Page;
	Page.Length = Script->Pages.front().Length;
	for (const auto& Track : Script->Pages.front().Tracks)
	{
		if (Track.Actor == "warriorA") { Page.Tracks.push_back(Track); }
	}
	REQUIRE(Page.Tracks.size() == 1);
	for (const auto Timing : {ESceneCueTiming::Authored, ESceneCueTiming::CorrectOutOfOrder})
	{
		FScenePagePlayback Player(Page);
		Player.Clock = 648;
		auto& State = Player.TrackStates().front();
		State.NextKey = 6;
		State.Layer = 37;
		FActors Actors;
		Tests::FOutcome Out;
		for (int N = 0; N < 269; ++N)
		{
			Actors.Action = Actors.Event = 0;
			const bool Running = Player.Step(Actors, {N == 2, N == 1 || N == 6, false, Timing});
			Out.U32(Player.Clock);
			Out.U16(State.NextKey);
			Out.U16(static_cast<uint16>(State.KeyTicks));
			Out.U8(Actors.Action);
			Out.U8(Running ? Actors.Event : 0xff);
			if (!Running) { break; }
		}
		const bool Stalled = Timing == ESceneCueTiming::Authored && Release == EReleaseId::PlayStation3America;
		CHECK(Out.Digest() == (Stalled ? "2674064a70afb519" : "e705b7b461e3e12b"));
		CHECK(State.NextKey == (Stalled ? 7 : 9));
	}
}

TEST_CASE("A scene expires pending animations in track order and stops on losing an actor", "[Simulation][Scene]")
{
	FScenePage Page;
	Page.Length = 4;
	Page.Tracks.resize(3);
	Page.Tracks[2].Actor = "missing";
	FScenePagePlayback Player(Page);
	FActors Actors;
	for (uint16 I = 0; I < 3; ++I)
	{
		auto& Track = Player.TrackStates()[I];
		Track.NextAnimation = I + 4;
		Track.NextAnimationTicks = 1;
	}
	CHECK_FALSE(Player.Step(Actors));
	CHECK(Actors.Animations == std::vector<int16>{4,5});
	CHECK(Player.Clock == 0);
	CHECK(Player.TrackStates()[2].NextAnimationTicks == 1);
	CHECK_FALSE(Player.Step(Actors));
}

TEST_CASE("Skipping a scene advances intermediate keys and cues the voice on the next balloon", "[Simulation][Scene]")
{
	using enum ESceneKeyKind;
	constexpr std::array Expected{"a84593db87ab44bc", "d7e6d0af0cce0e67", "360966f8cbaefa15",
		"08b794ce0a9d1fd4", "191ec0f0356bdacf"};
	const std::array<std::vector<int>, 5> Presses{{{1,2,4,6,8,10}, {1,2,4,6,8,10}, {6,7,14,15,20}, {}, {18,19,20}}};
	for (std::size_t I = 0; I < Expected.size(); ++I)
	{
		FScenePage Page;
		Page.Sound = I == 1 || I == 3 ? 138 : 137;
		Page.Length = 28;
		Page.Tracks.resize(2);
		Page.Tracks[0].Actor = "meril";
		Page.Tracks[1].Actor = "player";
		const auto Key = [](ESceneKeyKind Kind, uint16 Start) {
			FSceneKey K;
			K.Kind = Kind;
			K.Start = Start;
			K.Length = 10;
			K.Command = "TALK_START";
			return K;
		};
		Page.Tracks[0].Keys = {Key(Command, 7), Key(Command, 15), Key(Balloon, 21)};
		Page.Tracks[1].Keys = {Key(Balloon, 0), Key(Balloon, 7), Key(Command, 11), Key(Balloon, 19)};
		FScenePagePlayback Player(Page);
		FActors Actors;
		Tests::FOutcome Out;
		for (int N = 0; N < 32; ++N)
		{
			Actors.Action = 0;
			Actors.Events.clear();
			const bool Press = std::find(Presses[I].begin(), Presses[I].end(), N) != Presses[I].end();
			const bool Running = Player.Step(Actors, {false, false, Press});
			Out.U32(Player.Clock);
			Out.U32(static_cast<uint32>(Player.RemainingSkipStops()));
			for (const auto& Track : Player.TrackStates())
			{
				Out.U16(Track.NextKey);
				Out.U16(static_cast<uint16>(Track.KeyTicks));
			}
			Out.U8(Actors.Action);
			for (uint8 Event : Actors.Events) { Out.U8(Event); }
			if (!Running) { Out.U8(0xff); }
			Out.U8(0);
			if (!Running) { break; }
		}
		CAPTURE(I);
		CHECK(Out.Digest() == Expected[I]);
	}
}

TEST_CASE("Voice preparation preserves a skip in progress across updates", "[Simulation][Scene]")
{
	FScenePage Page;
	Page.Length = 12;
	Page.Tracks.resize(2);
	FSceneKey Key;
	Key.Kind = ESceneKeyKind::Balloon;
	Key.Start = 7;
	for (auto& Track : Page.Tracks) { Track.Keys.push_back(Key); }
	FScenePagePlayback Playback(Page);
	FActors Actors;
	Actors.VoicePreparing = true;
	REQUIRE(Playback.Step(Actors, {false, false, true}));
	CHECK(Playback.WaitingDuringSkip());
	CHECK(Playback.Clock == 1);
	CHECK(Actors.Events == std::vector<uint8>{4,5});
	REQUIRE(Playback.Step(Actors, {false, true, false}));
	CHECK(Playback.Clock == 1);
	Actors.VoicePreparing = false;
	REQUIRE(Playback.Step(Actors));
	CHECK_FALSE(Playback.WaitingDuringSkip());
	CHECK(Playback.Clock == 8);
	CHECK(Actors.Events == std::vector<uint8>{4,5,4,5,3,2});
}

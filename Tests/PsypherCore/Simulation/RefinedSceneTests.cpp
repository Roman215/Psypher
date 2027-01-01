#include "Presentation/DisplayList.h"
#include "Simulation/RefinedScene.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/StageCamera.h"
#include "Support/StageCameraDrive.h"

#include <bit>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	void RecordCommand(Tests::FOutcome& Out, const FSceneKey& Key, FSceneKeyIndex Index,
		ESceneCommandTable Table, unsigned I)
	{
		FSceneCommandContext Context;
		Context.OriginX = 91.25f;
		Context.Direction = I % 3 ? -1.f : 1.f;
		Context.ActorFacing = I % 4 ? -0.75f : 0.5f;
		Context.PlayerRelativeScene = (I / 4) % 2 != 0;
		Context.ActorIsPlayer = Table == ESceneCommandTable::Player;
		if (I % 7 || Context.ActorIsPlayer) { Context.PlayerLayer = 81; }
		FSceneTrackPlayback Track{37, 123, 8, 7, 1};
		const auto Result = DispatchRefinedSceneCommand(Key, Index, Table, Context, Track);
		CHECK(Result.Command.Source.Key == Index.Key);
		CHECK(Result.Command.Source.Track == Index.Track);
		CHECK(Result.Command.Source.Page == Index.Page);
		CHECK(Track.NextAnimation == -1);
		CHECK(Track.NextAnimationTicks == 0);
		CHECK(Track.MoveKey.has_value() == (Track.MovePhase != 0));
		if (Track.MoveKey) { CHECK(*Track.MoveKey == 7); }
		Out.U32(std::bit_cast<uint32>(Result.Command.LocalX));
		Out.U32(Result.Layer);
		Out.U8(Track.MovePhase);
		Out.U16(Result.Action ? Result.Action->Action : 0xffff);
		Out.U32(std::bit_cast<uint32>(Result.Action ? Result.Action->Facing : 0.f));
	}

	void CheckSceneFile(FGameFiles& Files, const char* Path, std::string_view Expected)
	{
		const auto Bytes = Files.Read(Path);
		REQUIRE(Bytes);
		const auto Script = ReadSceneScript(*Bytes);
		REQUIRE(Script);
		Tests::FOutcome Out;
		for (uint16 P = 0; P < Script->Pages.size(); ++P)
		{
			const auto& Tracks = Script->Pages[P].Tracks;
			for (uint16 T = 0; T < Tracks.size(); ++T)
			{
				const auto& Track = Tracks[T];
				// Supply named NPCs and the effects actor. The camera track has no actor in this cast.
				const std::array<FSceneActorBinding, 3> Cast{{{0, "player"}, {1, "dramaman"},
					{2, Track.Actor == "camera" ? std::nullopt : std::optional<std::string_view>(Track.Actor)}}};
				const auto Actor = FindRefinedSceneActor(Cast, Track.Actor, 0);
				const auto Table = Actor == 0 ? ESceneCommandTable::Player :
					Track.Actor == "meril" ? ESceneCommandTable::Meril : ESceneCommandTable::Npc;
				for (uint16 K = 0; K < Track.Keys.size(); ++K)
				{
					const auto& Key = Track.Keys[K];
					if (Key.Kind == ESceneKeyKind::Command) { RecordCommand(Out, Key, {P, T, K}, Table, K); }
				}
			}
		}
		CHECK(Out.Digest() == Expected);
	}

	void CheckSwitch(const FStageCameraLayout& Layout, bool Playing, int ReadyTick,
		std::string_view ExpectedState, std::string_view ExpectedPose)
	{
		FSceneSwitchFocus Switch;
		FStageCameraSequence Camera;
		FStageCameraInputs Inputs;
		Inputs.Player = {{1800,-650}, FStageCameraPose{540,-90,0.875f}, {}};
		Inputs.Subject = {1, Inputs.Player->Position, {}, 0};
		FDisplayList List;
		Simulation::FMersenneTwister Random;
		EnterStageCamera(List, Layout, Camera, &*Inputs.Player);
		Tests::FOutcome State, Pose;
		uint8 Starts = 0, Flags = Playing ? 1 : 0, Action = 0;
		for (int Tick = 0; Tick < 48; ++Tick)
		{
			const auto Request = Switch.Step(Camera, 1340.f + 2.f * Tick, 1, Inputs.Player->Position,
				Tick >= ReadyTick ? 0x5a : 7, Playing);
			if (Request == ESceneSwitchRequest::StartScene) { ++Starts; }
			if (Request == ESceneSwitchRequest::AdvanceScene) { Flags |= 4; }
			if (Request != ESceneSwitchRequest::Wait) { Action = 0x87; }
			State.U8(0); // Entry consumed on the first update.
			State.U8(Starts);
			State.U8(Flags);
			State.U8(Action);
			AdvanceStageCamera(List, Layout, Camera, Random, Inputs);
			State.U16(static_cast<uint16>(Camera.Mode()));
			State.U16(static_cast<uint16>(Camera.Phase()));
			for (float V : {Camera.Pose.X, Camera.Pose.Y, Camera.Pose.Zoom}) { Pose.U32(std::bit_cast<uint32>(V)); }
			for (const auto& Row : List.Settings[46].View.Rows)
			{
				for (float V : Row) { Pose.U32(std::bit_cast<uint32>(V)); }
			}
		}
		CHECK(State.Digest() == ExpectedState);
		CHECK(Pose.Digest() == ExpectedPose);
	}
}

TEST_CASE("Refined scene tracks find the first named actor and dispatch its commands", "[Simulation][Scene]")
{
	const std::array<FSceneActorBinding, 3> Actors{{{8, {}}, {12, "dramaman"}, {14, "dramaman"}}};
	CHECK(FindRefinedSceneActor(Actors, "dramaman", 5) == 12);
	CHECK(FindRefinedSceneActor(Actors, "DramaMan", 5) == 5);
	CHECK_FALSE(FindRefinedSceneActor(Actors, "camera", {}));
	constexpr std::array Names{"TALK_START", "COIN_ON", "SHAKE", "TALK_END"};
	Tests::FOutcome Out;
	for (uint16 I = 0; I < 128; ++I)
	{
		FSceneKey Key;
		Key.Kind = ESceneKeyKind::Command;
		Key.Command = Names[(I / 4) % 4];
		Key.Options = ((I / 16) % 4) * 16 + I % 2;
		Key.Fields = I < 64 ? 0x1000 : 0;
		Key.Values[0] = -8.125f;
		RecordCommand(Out, Key, {0, 0, I}, static_cast<ESceneCommandTable>(I % 4), I);
	}
	CHECK(Out.Digest() == "31bb17afda8647e2");
}

TEST_CASE("Authored scene commands and switch framing follow the original actors", "[Simulation][Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	CheckSceneFile(*Files, "EventTxt/A0_2_3.ODB", "c8a27b706d38330f");
	CheckSceneFile(*Files, "EventTxt/US_B5_1_1.ODB",
		Release == EReleaseId::PlayStation3America ? "5d6c9424004778d3" : "9906a46ae3df8504");
	CheckSceneFile(*Files, "EventTxt/A1_1_7.ODB", "6c5b83790be00714");
	constexpr std::array Paths{"Stage/Elrit/Area06_a_14.osb", "Stage/Valentine/Area54_18.osb",
		"Stage/Winterhorn/Area52_b_20.osb"};
	constexpr std::array States{"5e41cd23620f17ee", "671323330d8197a7", "e36b1044b6a0560e"};
	constexpr std::array Poses{"9679ae747ed9121d", "e4a1aa855d4db236", "b5ac4294e517bbe3"};
	for (std::size_t I = 0; I < Paths.size(); ++I)
	{
		CAPTURE(Paths[I]);
		CheckSwitch(Tests::ReadCameraLayout(*Files, ReleasePlatform(Release), Paths[I]),
			I != 0, I == 1 ? 43 : 0, States[I], Poses[I]);
	}
}

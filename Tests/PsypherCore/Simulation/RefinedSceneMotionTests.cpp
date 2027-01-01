#include "Simulation/RefinedSceneMotion.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <bit>

using namespace Psypher;

TEST_CASE("Refined scene moves retain velocity and obey intervening actor commands", "[Simulation][Scene]")
{
	using enum ESceneKeyKind;
	struct FCase
	{
		const char* Name;
		ESceneKeyKind Kind;
		const char* Expected;
	};
	constexpr FCase Cases[] = {
		{"move", Move, "caf56db4b0b3a0bf"}, {"continue", Move, "1cac61164ec60bcf"},
		{"vertical", Move, "ec810c019b8e2b38"}, {"still", Move, "78907c2ffdeaf585"},
		{"drift", Drift, "15ba94df0f901def"}, {"drift-zero", Drift, "9ed49d49563d90c9"},
		{"approach", Approach, "bfb4eb07f499f0a6"}, {"carried-x", Approach, "d2795cecc63ecaee"},
		{"loop", Approach, "1c697e13c44d6dcf"}, {"talk-keeps", Move, "caf56db4b0b3a0bf"},
		{"shake-cancels", Move, "b40f53a0c149661c"}
	};
	const auto Rule = GENERATE(Simulation::EMultiplyAdd::Rounded, Simulation::EMultiplyAdd::Fused);
	for (const auto& [Name, Kind, Expected] : Cases)
	{
		const std::string_view Case(Name);
		CAPTURE(Case);
		FSceneTrack Data;
		FSceneKey Key;
		Key.Kind = Kind;
		Key.Length = Case == "drift-zero" ? 0 : 9;
		Key.Options = 0x21;
		Key.Fields = 0x1000;
		Key.Values = {Case == "vertical" || Case == "still" ? 10.f : 83.5f,
			Case == "still" ? -16.f : 8.25f, -33.5f, 7.125f};
		Key.Integers = {Case == "drift-zero" ? 0 : 4, 3, 0, 0};
		Data.Keys.push_back(Key);
		Key.Kind = MoveOn;
		Key.Values[0] = -75.5f;
		Key.Values[1] = -20.75f;
		Data.Keys.push_back(Key);
		Key.Kind = Command;
		Key.Command = Case == "talk-keeps" ? "TALK_START" : "SHAKE";
		Data.Keys.push_back(Key);
		FSceneTrackPlayback Track;
		Track.Layer = 37;
		Track.Motion.WalkTarget[0] = Case == "carried-x" ? 39.f : 0.f;
		FSceneActorMotion Actor{{Case == "loop" ? 190.f : 10.f, -16}, {3,-1}};
		FSceneCommandContext Context;
		Context.ActorFacing = Context.Direction = -1;
		Context.PlayerLayer = 81;
		FRefinedView Stage{0, Case == "loop", 200, 100};
		const auto Entry = BeginRefinedSceneMove(Data, 0, Track, Actor, Context);
		REQUIRE(Entry);
		Tests::FOutcome Out;
		Out.U32(std::bit_cast<uint32>(Entry->Facing));
		Out.U8(Entry->EnterSceneAction ? 0x5a : 0);
		Out.U32(Entry->Layer);
		for (int Tick = 0; Tick < 80; ++Tick)
		{
			if (Tick == 5 && Case == "continue")
			{
				REQUIRE(BeginRefinedSceneMove(Data, 1, Track, Actor, Context));
			}
			if (Tick == 5 && (Case == "talk-keeps" || Case == "shake-cancels"))
			{
				DispatchRefinedSceneCommand(Data.Keys[2], {0,0,2}, ESceneCommandTable::Npc, Context, Track);
			}
			AdvanceRefinedSceneMove(Data, Track, Actor, Stage, Rule);
			Out.U8(Track.MoveKey.has_value());
			Out.U8(Track.MovePhase);
			Out.U8(Track.Motion.WalkPhase);
			for (float V : Actor.Position) { Out.U32(std::bit_cast<uint32>(V)); }
			for (float V : Actor.Velocity) { Out.U32(std::bit_cast<uint32>(V)); }
			if (Kind == Approach)
			{
				Actor.Position[0] += Actor.Velocity[0];
				Actor.Position[1] += Actor.Velocity[1];
			}
		}
		CHECK(Out.Digest() == Expected);
	}
}

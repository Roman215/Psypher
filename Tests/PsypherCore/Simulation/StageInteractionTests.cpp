#include "Presentation/StageInteraction.h"
#include "Presentation/NpcInteractionIndicator.h"
#include "Simulation/LibrarySort.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	struct FEvent { uint8 Kind; uint16 ActorOrMessage, Value; };

	class FHost final : public IStageInteractionHost
	{
	public:
		bool Ui = true, SkipOpening = false;
		int8 Slot = -9;
		std::vector<uint32> Indicators;
		std::vector<FEvent> Events;
		void ShowHint(uint16 Message, uint8 Priority) override
		{
			if (Ui) { Events.push_back({1,Message,Priority}); Events.push_back({2,0,0}); }
		}
		void HighlightNpc(uint32 Actor) override { Indicators.push_back(Actor); }
		void HighlightSwitchCast(uint32 Actor) override { Add(5,Actor); }
		void RequestNpcAction(uint32 Actor, uint16 Action) override { Add(4,Actor,Action); }
		void RequestSwitchPage(uint32 Actor) override { Add(6,Actor); }
		void BindSwitchPlayerSlot(uint32 Actor) override { Add(7,Actor); Slot = static_cast<int8>(1 + Actor%4); }
		void SetPlayerSkipOpening() override { SkipOpening = true; }
		void EnterPlayerConversation() override { Events.push_back({3,0,0}); Add(4,255,91); }
	private:
		void Add(uint8 Kind, uint32 Actor, uint16 Value = 0) { Events.push_back({Kind,static_cast<uint16>(Actor),Value}); }
	};

	FInteractionNpc Npc(int32 Kind, float X = 70, float Y = 0)
	{
		FInteractionNpc N;
		N.Target = {Kind,7,X,100};
		N.Y = Y; N.Facing = -1; N.NpcType = 4;
		if (Kind == 1) { N.Switch = {true,true,false,false}; }
		return N;
	}

	struct FCase
	{
		std::vector<FInteractionNpc> Npcs;
		FPlayerInteractionInput Player;
		FRefinedView View;
		uint8 Flags = 0;
		bool Ui = true;
		explicit FCase(std::vector<FInteractionNpc> Actors) : Npcs(std::move(Actors))
		{
			Player.SceneFlags = 4;
			View.StageWidth = 1000; View.StageReach = 500;
			for (uint32 I = 0; I < Npcs.size(); ++I) { Npcs[I].Actor = I; }
		}
	};

	class FCheck
	{
	public:
		explicit FCheck(Simulation::EMultiplyAdd Rule) : Rule(Rule)
		{
			Params.Values.resize(FRefinedParameters::Count);
			Params.Values[6598] = 40;
		}
		void Run(const FCase& C)
		{
			FSceneInteraction Shared;
			Shared.InteractionActive = (C.Flags & 1) != 0;
			Shared.PlayerExitRequested = (C.Flags & 2) != 0;
			FHost Host;
			Host.Ui = C.Ui;
			Out.U8(Interaction.Poll(C.Player,C.Npcs,C.View,Params,Shared,Host,Rule));
			Out.U32((Shared.InteractionActive ? 1u : 0u) | (Shared.PlayerExitRequested ? 2u : 0u) | (Shared.HasInteractionPrompt ? 4u : 0u));
			Out.U8(static_cast<uint8>(Host.Slot));
			Out.U32(Host.SkipOpening ? 32 : 0);
			Out.U8(static_cast<uint32>(Host.Indicators.size()));
			for (auto I : Host.Indicators) { Out.U8(I); }
			Out.U8(static_cast<uint32>(Host.Events.size()));
			for (const auto& E : Host.Events) { Out.U8(E.Kind); Out.U16(E.ActorOrMessage); Out.U16(E.Value); }
		}
		FOutcome Out;
	private:
		Simulation::EMultiplyAdd Rule;
		FRefinedParameters Params;
		FStageInteraction Interaction;
	};
}

TEST_CASE("Player interaction gates precede the prompt and both action requests", "[Scene]")
{
	FCheck Check(Simulation::EMultiplyAdd::Rounded);
	FCase Base({Npc(2)});
	Base.Player.Pressed = true; Base.Flags = 2;
	auto C = Base; C.Player.CanInteract = false; Check.Run(C);
	C = Base; C.Player.Character = EConversationPlayer::Oswald; C.Player.OswaldBlocked = true; Check.Run(C);
	C = Base; C.Player.Character = EConversationPlayer::Mercedes; C.Player.MercedesSelection = -1; Check.Run(C);
	C = Base; C.Player.TutorialBlocksInteraction = true; Check.Run(C);
	for (uint32 Flags : {0u,2u,8u,12u}) { C = Base; C.Player.SceneFlags = Flags; Check.Run(C); }
	C = Base; C.Player.OswaldBlocked = true; Check.Run(C);
	C = Base; C.Player.MercedesSelection = -1; Check.Run(C);
	C = Base; C.Ui = false; Check.Run(C);
	CHECK(Check.Out.Digest() == "e26fb5a8e4abae56");
}

TEST_CASE("Merchants, cooks, speakers and switches share the interaction input", "[Scene]")
{
	const auto A = Npc(2), Vendor = Npc(3), Cook = Npc(4), Switch = Npc(1);
	auto Auto = Switch; Auto.Switch->HasPlayerTrack = false;
	auto Special = A; Special.NpcType = 34;
	auto EndedCook = Cook; EndedCook.Target.Action = 1;
	auto Disabled = A; Disabled.TalkDisabled = true;
	auto Unavailable = A; Unavailable.Available = false;
	auto Parallel = A; Parallel.RequiresOppositeFacing = true; Parallel.Facing = 1;
	auto Half = Parallel; Half.Facing = 0.5f;
	auto EndedVendor = Vendor; EndedVendor.Target.Action = 1;
	auto Inactive = Switch; Inactive.Switch->Triggered = false;
	auto NoScene = Switch; NoScene.Switch.reset();
	auto Playing = Switch; Playing.Switch->Playing = Playing.Switch->InConversation = true;
	auto Waiting = Playing; Waiting.Switch->InConversation = false;
	auto InactiveAuto = Auto; InactiveAuto.Switch->Triggered = false;
	auto Distant = Auto; Distant.Target.X = -90000; Distant.Y = 200000;
	auto Ended = A; Ended.Target.Action = 1;
	auto NearDisabled = Disabled; NearDisabled.Target.X = 5;
	auto NearAuto = Auto; NearAuto.Target.X = 20;
	const std::vector<std::vector<FInteractionNpc>> Lists{{},{A},{Special},{Vendor},{Cook},{Switch},{Auto},
		{A,Cook,Vendor},{A,Cook},{A,Switch},{Switch,Auto},{EndedCook,A},{Disabled,Switch},{Unavailable,Cook},
		{Parallel},{Half},{EndedVendor},{Inactive},{NoScene},{Playing},{Waiting},{InactiveAuto},{Distant},
		{Ended},{Npc(6)},{Npc(3,200),A},{NearDisabled,Npc(2,99)},{Inactive,Auto},{Auto,NearAuto}};
	FCheck Check(Simulation::EMultiplyAdd::Rounded);
	for (const auto& List : Lists)
	{
		FCase C(List);
		C.Player.Character = EConversationPlayer::Cornelius;
		for (bool Pressed : {false,true})
		{
			C.Player.Pressed = Pressed;
			for (uint8 Flags : std::array<uint8,2>{0,3}) { C.Flags = Flags; Check.Run(C); }
		}
	}
	FCase C({Switch,Auto});
	C.Flags = 1;
	for (bool Pressed : {false,true})
	{
		C.Player.Pressed = Pressed;
		for (uint16 Action : std::array<uint16,3>{1,8,90}) { C.Player.Action = Action; Check.Run(C); }
	}
	CHECK(Check.Out.Digest() == "330dd186d79d0eaf");
}

TEST_CASE("Interaction uses strict reach limits and checks facing before wrapping", "[Scene]")
{
	FCheck Check(Simulation::EMultiplyAdd::Rounded);
	constexpr std::array<std::array<float,2>,7> Points{{{140,0},{139.999f,0},{145,0},{0,100},
		{0,99.999f},{0,100099},{0,100100}}};
	for (int Kind : {1,2,3,4})
	{
		for (auto [X,Y] : Points) { FCase C({Npc(Kind,X,Y)}); C.Player.Pressed = true; Check.Run(C); }
	}
	constexpr std::array<std::array<float,2>,5> Laps{{{0,0},{-5,0},{5,0},{990,5},{5,990}}};
	for (auto [X,Px] : Laps)
	{
		FCase C({Npc(2,X)}); C.Player.Position[0] = Px; C.Player.Pressed = true;
		for (float Facing : {-1.f,0.f,1.f})
		{
			C.Player.Facing = Facing;
			for (bool Loop : {false,true}) { C.View.bStageLoops = Loop; Check.Run(C); }
		}
	}
	CHECK(Check.Out.Digest() == "4ddc81465ab2ffc6");
}

TEST_CASE("Interaction priority retains the original ordering for equal distances and cooks", "[Scene]")
{
	for (auto Rule : {Simulation::EMultiplyAdd::Rounded,Simulation::EMultiplyAdd::Fused})
	{
		FCheck Check(Rule);
		for (int Kind : {1,2,3,4})
		{
			FCase Pair({Npc(Kind,20,60),Npc(Kind,40,0)}); Pair.Player.Pressed = true; Check.Run(Pair);
			for (int Count : {3,32,33,49,65})
			{
				std::vector<FInteractionNpc> Group;
				for (int I = 0; I < Count; ++I) { Group.push_back(Npc(Kind,float(10+(I*17+3)%5*5))); }
				FCase C(std::move(Group)); C.Player.Pressed = true; Check.Run(C);
			}
		}
		CHECK(Check.Out.Digest() == "db9b69d30ab00600");
	}
}

TEST_CASE("The interaction list reproduces equal-distance permutations at partition boundaries", "[Scene]")
{
	FOutcome Out;
	for (int Count : {0,1,2,31,32,33,40,41,42,47,48,49,65,80,96,127})
	{
		for (int Pattern = 0; Pattern < 4; ++Pattern)
		{
			struct FRow { int Id, Key; };
			std::vector<FRow> Rows;
			for (int I = 0; I < Count; ++I)
			{
				const int Keys[]{(I*17+3)%5, (Count-I)%31, std::abs(I-Count/2), (I*I*17+I*23)%101};
				Rows.push_back({I,Keys[Pattern]});
			}
			Simulation::SortAsLibrary(std::span(Rows), [](FRow A, FRow B) { return A.Key-B.Key; }, Simulation::ELibrarySort::Sequence);
			for (const auto& Row : Rows) { Out.U8(Row.Id); }
		}
	}
	CHECK(Out.Digest() == "31533efbcda42aa6");
}

TEST_CASE("An interaction distance tie follows the stage arithmetic", "[Scene]")
{
	FRefinedParameters Params;
	Params.Values.resize(FRefinedParameters::Count);
	Params.Values[6598] = 40;
	FCase C({Npc(2,12.619019508361816f),Npc(2,3.571700096130371f,12.102999687194824f)});
	FStageInteraction Interaction;
	for (auto Rule : {Simulation::EMultiplyAdd::Rounded,Simulation::EMultiplyAdd::Fused})
	{
		FSceneInteraction Shared;
		FHost Host;
		CHECK_FALSE(Interaction.Poll(C.Player,C.Npcs,C.View,Params,Shared,Host,Rule));
		REQUIRE(Host.Indicators.size() == 1);
		CHECK(Host.Indicators[0] == (Rule == Simulation::EMultiplyAdd::Fused ? 1u : 0u));
	}
}

TEST_CASE("NPC interaction indicators retain gated requests and fade at the posed actor", "[Scene]")
{
	FNpcInteractionIndicator Indicator;
	FRefinedParameters Params;
	Params.Values.resize(FRefinedParameters::Count);
	Params.Values[6602] = 5; Params.Values[6603] = 70;
	FOutcome Out;
	for (int Tick = 0; Tick < 46; ++Tick)
	{
		if (Tick < 11 || Tick == 17 || Tick == 21 || Tick == 22) { Indicator.Highlight(); }
		if (Tick == 22) { Indicator.Target = 128.75f; }
		const FNpcInteraction Definition{Tick == 2 ? 6 : 2,100,300};
		auto Frame = Indicator.Update(Tick != 1, Tick == 3 ? 1 : 7, {75.25f+Tick,105-Tick*0.5f}, Definition, Params);
		Out.U32(Simulation::FloatBits(Indicator.Opacity)); Out.U32(Simulation::FloatBits(Indicator.Target));
		Out.U8(Frame.has_value());
		if (Frame)
		{
			for (float V : Frame->SpritePosition) { Out.U32(Simulation::FloatBits(V)); }
			Out.U16(Frame->View);
			Out.U8(Frame->Alpha);
			for (float V : Frame->ButtonPosition) { Out.U32(Simulation::FloatBits(V)); }
			CHECK(Frame->ButtonLayer == 4);
		}
	}
	CHECK(Out.Digest() == "e9e45d56f428994c");
}

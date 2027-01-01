#include "Simulation/ArrangementEncounter.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

TEST_CASE("Post-placement battle activation honors round, map, groups and repeated requests", "[Simulation]")
{
	Tests::FOutcome Outcome;
	for (int N = 0; N < 576; ++N)
	{
		FArrangementEncounter Encounter;
		auto& S = Encounter.Scrolls.emplace_back();
		S.Remaining = N%5;
		S.Definition.Flags = N/5%3 == 1 ? 4 : 1;
		auto& W = Encounter.Waves.emplace_back();
		W.Character.MiddleBoss = N/7%2 != 0;
		W.Character.RoundClearBoss = N/11%2 != 0;
		W.RemainingAtEntry = N%5;
		Encounter.BossType = N%7 == 1 ? 40 : -1;
		FMapStageFields Map;
		Map.StageBattle = N%4;
		Map.PortalLock = N/4%2 != 0;
		FEncounterFrame Frame;
		Frame.Round = std::array{0,1,8,9,10,11}[N/3%6];
		Frame.RoundFlag0 = N/6%2 != 0;
		std::vector<uint8> Events;
		const auto Notify = [&](EEncounterEvent E) {
			switch (E)
			{
			case EEncounterEvent::StartBattle: Events.push_back(1); break;
			case EEncounterEvent::StartBattleDisplay: Events.push_back(2); break;
			case EEncounterEvent::RefreshMusic: Events.push_back(3); break;
			default: FAIL("Unexpected battle completion");
			}
		};
		for (int Pass = 0; Pass < 3; ++Pass)
		{
			if (Pass == 0) { Encounter.Begin(Frame,N%9 ? &Map : nullptr,N/6%4 >= 2,N/8%2 == 0,Notify); }
			else { Encounter.StartBattle(Frame,Notify); }
			for (uint32 V : {Encounter.Groups,Encounter.Bosses,Encounter.InitialBosses,Encounter.MiddleBosses,
				Encounter.InitialMiddleBosses,Encounter.Step}) { Outcome.U32(V); }
			Outcome.U32((Encounter.DelayEnabled ? 1 : 0) | (Encounter.BlockActivation ? 4 : 0));
			Outcome.U32(!S.Enabled);
			Outcome.U8(S.Counted);
			Outcome.U8(static_cast<uint32>(Events.size()));
			Outcome.U8(0);
			for (auto E : Events) { Outcome.U8(E); }
			Events.clear();
		}
	}
	CHECK(Outcome.Digest() == "f2aa383a7ced8420");
}

TEST_CASE("Scroll triggers combine enemy count, player crossing and the named wave's defeat", "[Simulation]")
{
	FRefinedParameters Parameters;
	Parameters.Values.resize(Parameters.Count);
	Parameters.Values[6639] = 120;
	constexpr std::array Positions{-120.f,-10.f,0.f,10.f,90.f,100.f,110.f};
	Tests::FOutcome Outcome;
	for (int N = 0; N < 3136; ++N)
	{
		FEncounterScroll Scroll, Previous;
		Scroll.Definition.Flags = N%8;
		Scroll.Definition.TriggerEnemyNum = 1;
		Scroll.Definition.TriggerPos[0] = Positions[(N/392 + N/8 + N/56)%7];
		Scroll.FirstChild = N%5 == 0;
		Scroll.DelayTicks = 119-N%3;
		Previous.Enemies = N%3;
		FArrangementWave Target;
		Target.Step = N%4;
		Target.Outstanding = N%5 == 1;
		const FEncounterCrossing Crossing{Positions[N/8%7],Positions[N/56%7],100,N/392%2 != 0};
		const bool Ready = Scroll.Ready(Crossing,Scroll.FirstChild || N%11 == 0 ? nullptr : &Previous,
			N/7%2 != 0,N%13 == 0 ? nullptr : &Target,Parameters);
		Outcome.U8(Ready);
		Outcome.U32(Scroll.DelayTicks);
	}
	CHECK(Outcome.Digest() == "1da3b43f5cedd24d");
}

TEST_CASE("Counting an actor defeat updates its scroll, boss completion and remembered waves in order", "[Simulation]")
{
	FRefinedParameters Parameters;
	Parameters.Values.resize(Parameters.Count);
	Parameters.Values[6672] = 3;
	Tests::FOutcome Outcome;
	for (int N = 0; N < 384; ++N)
	{
		FArrangementEncounter Encounter;
		auto& Scroll = Encounter.Scrolls.emplace_back();
		Scroll.Remaining = 4;
		Scroll.Enemies = 3;
		Encounter.Waves.resize(2);
		Encounter.WaveScroll = {0,0};
		for (int I = 0; I < 2; ++I)
		{
			auto& W = Encounter.Waves[I];
			W.Character.CreateNum = static_cast<uint8>(4+I);
			W.Character.CharaIndex = static_cast<uint16>(15+I);
			W.Character.ObjType = 60;
			W.Total = 2+N%6;
			W.Step = 2;
			W.StepAge = 15;
		}
		auto& W = Encounter.Waves[0];
		const int32 Kind = std::array{60,34,60,18}[N%4];
		W.Character.ObjType = Kind;
		W.Character.Npc = N%4 == 1;
		W.Character.StageChara = N%4 == 2;
		W.Character.MiddleBoss = N%5 < 2;
		W.Character.RoundClearBoss = N%5 == 1 || N%5 == 2;
		W.Replacement.ObjectType = N%3 == 0 ? 60 : -1;
		W.Outstanding = N%3;
		Encounter.Waves[1].Character.Npc = N%2 != 0;
		FStageProgress Progress;
		Progress.SetCharacterCount(15,254);
		Progress.SetCharacterCount(16,29);
		Encounter.Enemies = Encounter.Bosses = N%3;
		Encounter.InitialBosses = N%2;
		Encounter.MiddleBosses = N/3%3;
		Encounter.InitialMiddleBosses = N/2%2;
		Encounter.Step = 1;
		Encounter.StepAge = 13;
		Encounter.DelayEnabled = N/7%2 != 0;
		Encounter.BossType = N/11%2 ? 40 : 20;
		FEncounterFrame Frame;
		Frame.Round = N/5%2 ? 10 : 5;
		Frame.Crossing.Loop = N/13%2 != 0;
		bool Counted = false;
		for (int Visit = 0; Visit < 2; ++Visit)
		{
			std::vector<uint8> Events;
			Encounter.ActorDefeated(0,W.Character.Npc ? 1 : N%7 == 0 ? 7 : Kind,Counted,Frame,Progress,Parameters,
				[&](EEncounterEvent Event) {
					switch (Event)
					{
					case EEncounterEvent::FinishOverlay: Events.push_back(1); break;
					case EEncounterEvent::BossEffect: Events.insert(Events.end(),{2,3}); break;
					case EEncounterEvent::TallyRewards: Events.push_back(4); break;
					case EEncounterEvent::FinishScene: Events.push_back(5); break;
					default: FAIL("Unexpected battle start");
					}
				});
			for (uint32 Value : {Scroll.Remaining,Scroll.Enemies,Encounter.Enemies,Encounter.Bosses,Encounter.InitialBosses,
				Encounter.MiddleBosses,Encounter.InitialMiddleBosses,Encounter.Step,Encounter.StepAge,W.Outstanding})
			{
				Outcome.U32(Value);
			}
			Outcome.U32(4u | (Counted ? 8u : 0u));
			Outcome.U32(static_cast<uint32>(Events.size()));
			for (const auto& Wave : Encounter.Waves) { Outcome.U32(Wave.Step); Outcome.U32(Wave.StepAge); }
			Outcome.U8(Progress.CharacterCount(15));
			Outcome.U8(Progress.CharacterCount(16));
			for (auto Event : Events) { Outcome.U8(Event); }
		}
	}
	CHECK(Outcome.Digest() == "d65bfcb82d6035a0");
}

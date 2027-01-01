#include "Simulation/ArrangementEncounter.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

TEST_CASE("The encounter waits for results and hands off boss and shooting stages", "[Simulation]")
{
	FRefinedParameters P;
	FStageProgress Progress;
	Tests::FOutcome Outcome;
	for (int N = 0; N < 48; ++N)
	{
		FArrangementEncounter E;
		E.Step = N%6 == 0 ? 1 : 2;
		E.BattleTicks = 9;
		E.InitialBosses = N%2;
		E.BossType = N/2%2 ? 40 : 36;
		FEncounterFrame Frame;
		Frame.Round = N/3%2 ? 10 : 5;
		Frame.Timing.StageType = N/5%2;
		for (int Tick = 0; Tick < 366; ++Tick)
		{
			Frame.ReadResults = [&](EEncounterWait Wait) {
				return Wait == EEncounterWait::ResultsScreenOpen ? Tick < 190+N%9 : Tick > 200+N%9;
			};
			std::vector<uint8> Events;
			E.Advance(Frame,Progress,P,{},[&](EEncounterEvent Event) {
				switch (Event)
				{
				case EEncounterEvent::DeliverRewards: Events.push_back(1); break;
				case EEncounterEvent::RequestClearMusic: Events.push_back(2); break;
				case EEncounterEvent::OpenResults: Events.push_back(3); break;
				case EEncounterEvent::StartShootingResults: Events.push_back(4); break;
				case EEncounterEvent::EndBattleDisplay: Events.push_back(5); break;
				case EEncounterEvent::AdvanceRound: Events.push_back(6); break;
				default: FAIL("Unexpected result event");
				}
			});
			Outcome.U32(E.StepEntered);
			Outcome.U32(E.Step);
			Outcome.U32(E.StepAge);
			Outcome.U32(E.BattleTicks);
			Outcome.U32(E.ClearInProgress ? 32 : 0);
			Outcome.U8(static_cast<uint32>(Events.size()));
			for (auto Event : Events) { Outcome.U8(Event); }
		}
	}
	CHECK(Outcome.Digest() == "9405b125c08d5ad6");
}

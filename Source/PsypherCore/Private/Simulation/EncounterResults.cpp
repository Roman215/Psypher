#include "Simulation/ArrangementEncounter.h"

namespace Psypher
{
	void FArrangementEncounter::SetStep(uint32 Next)
	{
		Step = Next;
		StepAge = 0;
		StepEntered = false;
	}

	void FArrangementEncounter::AdvanceManager(const FEncounterFrame& Frame, const FEncounterNotify& Notify)
	{
		const auto Send = [&](EEncounterEvent E) { if (Notify) { Notify(E); } };
		uint32 Previous;
		do {
			Previous = Step;
			switch (Step)
			{
			case 1:
				++BattleTicks;
				break;
			case 2:
				if (!StepEntered)
				{
					StepEntered = true;
					ClearInProgress = true;
					if (HasRoundBoss(Frame.Round))
					{
						Send(EEncounterEvent::DeliverRewards);
						SetStep(4);
						break;
					}
				}
				if (StepAge >= 181) { SetStep(3); }
				break;
			case 3:
				if (!StepEntered)
				{
					StepEntered = true;
					Send(EEncounterEvent::RequestClearMusic);
					Send(EEncounterEvent::OpenResults);
					if (Frame.Timing.StageType == 1) { Send(EEncounterEvent::StartShootingResults); }
				}
				if (StepAge == 10) { Send(EEncounterEvent::EndBattleDisplay); }
				if (Frame.ReadResults && Frame.ReadResults(EEncounterWait::ResultsScreenOpen)) { break; }
				if (Frame.Timing.StageType == 1 && (!Frame.ReadResults || !Frame.ReadResults(EEncounterWait::ShootingResultsComplete))) { break; }
				ClearInProgress = false;
				Send(EEncounterEvent::DeliverRewards);
				SetStep(0);
				break;
			case 4:
				if (!StepEntered)
				{
					StepEntered = true;
					if (Frame.Round == 10) { Send(EEncounterEvent::RequestClearMusic); }
				}
				if (StepAge >= 361)
				{
					Send(EEncounterEvent::AdvanceRound);
					SetStep(5);
				}
				break;
			default: break;
			}
		} while (Previous != Step);
		++StepAge;
	}
}

#include "Simulation/Enemies/RefinedEnemy.h"

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	using namespace ObjectFlags;

	bool FRefinedEnemy::ReactiveGuardDue() const
	{
		// Its counter's wait out, it has guarded its difficulty's count of strikes in a row (a boss its own count).
		const int32 Count = CombatDifficulty::CounterGuardCount(Settings().Difficulty, Settings().GameMode,
			EncounterRank != EBossRank::None);
		return CounterWait < 1 && 0 < Count && Count <= GuardKnockbacksInRow;
	}

	void FRefinedEnemy::CounterAction()
	{
		// Its counter's look on it as it begins, and its difficulty's wait before it may counter again. Neither flinched
		// nor knocked down while its class's counter runs.
		if (Sequence.OnEntry(0, true))
		{
			constexpr int32 CounterLook = 0x1F2;
			if (FStageEffect* Look = RaiseCommonEffect(CounterLook, false))
			{
				Look->Layer = 4;
				Look->AttachAtCentre(*this, true, -1);
			}
			Flash(20, FlashColour::Countering);
			CounterWait = CombatDifficulty::CounterWait(Settings().Difficulty, Settings().GameMode);
		}
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		if (CounterStep(1))
		{
			EndAction(0);
		}
	}

	bool FRefinedEnemy::CounterStep(uint32 Level)
	{
		// Its counter's poses: the first until it ends or its track loops, the second likewise, the last played out;
		// a pose it lacks is passed over (the last ends it at once).
		AttackId = CounterAttack();
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				const int32 Pose = MapAnimation(10046);
				if (Pose < 0)
				{
					Sequence.NextStep(Level);
					return false;
				}
				SetAnimation(Pose);
			}
			break;
		case 1:
		{
			const int32 Pose = MapAnimation(10047);
			if (Pose < 0 || (9999 < Pose && MapAnimation(Pose) == -1))
			{
				Sequence.NextStep(Level);
				return false;
			}
			if (Sequence.OnEntry(Level + 1, true))
			{
				ChangeAnimation(Pose);
			}
			break;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				const int32 Pose = MapAnimation(10048);
				if (Pose < 0)
				{
					return true;
				}
				SetAnimation(Pose);
			}
			return AnimationEnded();
		default:
			return false;
		}
		if (AnimationEnded() || BodySprite.MainTrackTurnedBack())
		{
			Sequence.NextStep(Level);
		}
		return false;
	}
}

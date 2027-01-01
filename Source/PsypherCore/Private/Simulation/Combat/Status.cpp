#include "Simulation/Combat/Status.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** A status value as a percentage of the growth table's, never below zero. */
		float Scaled(int32 Rate, uint16 Value)
		{
			return std::max(0.0f, static_cast<float>(Rate) * 0.01f * static_cast<float>(Value));
		}
	}

	bool ComputeStatus(int32 Type, int32 Variant, int32 Level, const FStatusRules& Rules, EDifficulty Difficulty,
		FActorStatus& Status, int32& HitPoints)
	{
		const FCharacterCombat* Combat = FindCharacterCombat(Type, Variant);
		// Two characters (types 21 and 22) never take the alternate tables.
		const bool bAlternate = Rules.bAlternateGrowth && static_cast<uint32>(Type - 21) > 1;
		const FGrowth* Growth = FindGrowth(Type, Variant, Level, bAlternate);
		if (Combat == nullptr || Growth == nullptr)
		{
			return false;
		}
		// The table's hit points times the row's share (the share made a fraction first).
		const auto Share = [Combat](const FGrowth& Of)
		{
			return std::max(1, static_cast<int32>(static_cast<float>(Of.HitPoints)
				* (static_cast<float>(Combat->HitPointRate()) * 0.01f)));
		};
		const int32 OldMaximum = Share(*Growth);
		Status.MaxHitPoints = OldMaximum;
		Status.Attack = static_cast<float>(Growth->Values[0]);
		Status.Defence = static_cast<float>(Growth->Values[1]);
		Status.Endurance = Scaled(Combat->Int(0x10), Growth->Values[2]);
		Status.Luck = Scaled(Combat->Int(0x14), Growth->Values[3]);
		Status.Offence = Rules.bOffenceFromLevel ? Scaled(Combat->Int(0x18), Growth->Values[4])
			: static_cast<float>(FindGrowth(Type, Variant, 0, bAlternate)->Values[4]);
		Status.Resistance = Rules.bResistanceFromLevel ? Scaled(Combat->Int(0x1C), Growth->Values[5]) : 0.0f;
		// Only the later tables' levels (5 to 9, and their alternates) carry phozons; the row takes its share.
		constexpr int32 FirstTableWithPhozons = 5;
		Status.Phozons = Combat->GrowthTable() >= FirstTableWithPhozons ? Scaled(Combat->Int(0x20), Growth->Values[6])
			: 0.0f;
		Status.PhozonPointsMax = Rules.bPlayer ? 15.0f : 9.0f;

		// An enemy's maximum is the difficulty's share of its table's. The player's stays, except on the hardest
		// difficulty, where it is the first level's whatever the level, and is kept against that.
		int32 Maximum = OldMaximum, Base = OldMaximum;
		if (Rules.bEnemy)
		{
			Maximum = static_cast<int32>(CombatDifficulty::EnemyHitPointRate(Difficulty, Rules.bBoss)
				* static_cast<float>(OldMaximum));
		}
		else if (Rules.bPlayer && Difficulty == EDifficulty::Hardest)
		{
			const FGrowth* First = FindGrowth(Type, Variant, 0, bAlternate);
			Maximum = Base = Share(*First);
		}
		Maximum = std::max(Maximum, 1);
		const int32 Kept = HitPoints * Maximum / Base;
		if (Kept > 0)
		{
			HitPoints = Kept;
		}
		Status.MaxHitPoints = Maximum;
		return true;
	}
}

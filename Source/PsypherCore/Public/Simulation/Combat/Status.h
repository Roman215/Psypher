#pragma once

#include "Simulation/Combat/CombatTables.h"

namespace Psypher
{
	/**
	 * An object's status as its level sets it: its maximum hit points and the values the damage formula weighs (the
	 * attacker's attack and offence against the target's defence and resistance), and its luck.
	 */
	struct FActorStatus
	{
		int32 MaxHitPoints = 100;
		float Attack = 1, Defence = 1, Luck = 1, Offence = 1, Resistance = 1;
		/** The value the player's POW gauge comes back faster by. */
		float Endurance = 0;
		/** The phozons the body releases when it is defeated. */
		float Phozons = 0;
		/** The most phozon points it holds before bonuses: a playable character's 15, any other's 9. */
		float PhozonPointsMax = 9;
	};

	/** What a class contributes to its status. */
	struct FStatusRules
	{
		/** The player's (whose offence and resistance are its parameters' choice) or an enemy's. */
		bool bPlayer = false;
		/** An enemy's class, whose maximum hit points are the difficulty's share of its table's. */
		bool bEnemy = false;
		bool bOffenceFromLevel = true, bResistanceFromLevel = true;
		/** The factory's flag for the alternate growth tables (non-player actors outside the first round's flag). */
		bool bAlternateGrowth = false;
		/** A boss or a stage character, whose hit points take the boss column of the difficulty. */
		bool bBoss = false;
	};

	/**
	 * The status of a character's row at a level, and its current hit points kept in proportion to the new maximum
	 * (an enemy's maximum scaled by the difficulty). False for a row without a combat block.
	 */
	PSYPHERCORE_API bool ComputeStatus(int32 Type, int32 Variant, int32 Level, const FStatusRules& Rules,
		EDifficulty Difficulty, FActorStatus& Status, int32& HitPoints);
}

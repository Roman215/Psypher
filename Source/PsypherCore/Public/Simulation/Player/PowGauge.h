#pragma once

#include "Simulation/Player/Skills.h"

#include <array>
#include <vector>

namespace Psypher
{
	/** A skill of hers the gauge lists: one she has learned, at its learned level's record. */
	struct FLearnedSkill
	{
		int32 Skill = -1;
		const FSkillRecord* Record = nullptr;
	};

	/**
	 * The player's POW gauge (the game's "OH gauge"): the power her skills spend, which comes back by itself a while after
	 * the last use and as she guards, takes hits and eats; the skills she has learned and the shortcuts that use them.
	 * Its rules that read the player are the player's (PowGauge.cpp).
	 */
	struct FPowGauge
	{
		/** Its power, and the most it holds. */
		float Power = 0.0f, MaxPower = 0.0f;
		/** Frames before it begins to come back by itself (its timing after each use). */
		float Wait = 0.0f;
		/** Damage taken toward the next share it gives back. */
		int32 DamageTaken = 0;
		/** Frames its recovery runs faster after a phozon is taken. */
		int32 BoostFrames = 0;
		/** A dodge may pay its measure: armed by every request of an action, spent by the dodge it pays. */
		bool bDodgeArmed = false;
		/** What the learned skills' levels add (every level up to the learned one). */
		int32 Bonuses[2] = {};
		/** Her primary skills learned, in their numbers' order. */
		std::vector<FLearnedSkill> Learned;

		/** A shortcut whose skill she has learned, sorted by its input (the air's after the rest on one input). */
		struct FBinding
		{
			int32 Skill = -1;
			int32 Input = -1;
			bool bAirOnly = false;
		};
		std::vector<FBinding> Bindings;

		/** The learned skill of a number, or none. */
		const FLearnedSkill* Find(int32 Skill) const
		{
			for (const FLearnedSkill& Entry : Learned)
			{
				if (Entry.Skill == Skill)
				{
					return &Entry;
				}
			}
			return nullptr;
		}
	};
}

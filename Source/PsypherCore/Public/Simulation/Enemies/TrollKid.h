#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The troll kid's action above the common ones, by the game's own number. */
	namespace TrollKidAction
	{
		constexpr uint16 Roll = 100;
	}

	/**
	 * The troll kid (type 81): by the gap to its target and the height between them it turns, walks, jumps, or curls up
	 * and rolls at its target, bouncing along the ground (a guard turns the roll back on it). It keeps the common enemy's
	 * ranges and idle; a draw picks among each place's choices.
	 */
	class FTrollKid : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FTrollKid(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Trolls.mbs";
		static constexpr int32 Type = 81;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;

	private:
		/** The choice by the measure: a draw; -1 for none. */
		int32 Choose(const FTargetMeasure& Of);
		/**
		 * Its roll at a level of its action: curled up; a hop straight up until it lands; then rolling at its target,
		 * bouncing off the ground (turned back by walls) a number of times; then its end played. True once played.
		 */
		bool Roll(uint32 Level, int32 Bounces);
	};
}

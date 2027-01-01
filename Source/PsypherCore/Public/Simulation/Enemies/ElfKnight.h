#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The elf knight's actions above the common ones, by the game's own numbers. */
	namespace ElfKnightAction
	{
		constexpr uint16 GuardedStep = 100, QuickMove = 101, Slash = 102, SecondSlash = 103, Thrust = 104;
		constexpr uint16 RollingSlash = 105, Combination = 106, WaveSlash = 107, Shout = 108;
	}

	/**
	 * The elf knight (type 65), the first soldier of Gwendolyn's first book: by the gap to its target and the height
	 * between them it turns, steps back on guard, slashes, rolls in or closes in, each choice a draw of the generator
	 * (its still variants 2-5 by their own measure); held back by the battle director it keeps its distance, turns to
	 * face its target, guards or shouts. Its quick move, thrust, combination and wave slash (101, 104, 106, 107) are
	 * asked by nothing.
	 */
	class FElfKnight : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FElfKnight(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_ElfKnight.mbs";
		static constexpr int32 Type = 65;

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 ChoosePart(int32 StageLevel) const override;
		bool ChooseAttacking() override;
		bool ChooseHeldBack() override;
		void ClassAction(uint16 Action) override;
		void AfterStep() override;
		/** Its every step is a cutting one, for the expert's cut shot. */
		void ClassBeforeStep() override { bCutting = true; }
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool MayChooseAfter(uint16 Action) const override;
		/** In its parts 2 and 3 it never guards by its stance. */
		bool CanGuard() const override { return (Part & ~1) != 2 && FRefinedEnemy::CanGuard(); }
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds RunSpeeds() const override;
		bool GuardsHeldBack() const override;
		uint32 HeldBackGuardChance() const override { return 15; }
		bool LowersGuard(uint32 Frames) override;
		/** Its counter: the rolling slash. */
		bool CounterStep(uint32 Level) override;
		int32 CounterAttack() const override { return 0x1AA; }

	private:
		/** The choice by the measure, a draw or two of the generator; -1 for none. */
		int32 Choose(const FTargetMeasure& Of);
		/**
		 * The still variants' choice: variants 3 and 5 turn to a target behind them, else guard; 2 and 4 turn, walk in
		 * from their short range, slash below their far height, a draw each, or (-1) wait.
		 */
		int32 ChooseStill(const FTargetMeasure& Of);
		/** It shouts when its shout's wait is out, by a draw, unless two other knights' waits still run. */
		bool MayShout(uint16 Ended);
		/** Its slashes: the attack, the wind-up, active and recovery animations, through the enemy's attack sequence. */
		bool SlashAction(int32 Attack, int32 WindUp, int32 Active, int32 Recovery);
		/** Its rolling slash at a level: the attack sequence, standing still when it does not face its target. */
		bool RollingSlash(uint32 Level);
		/** Its shout (108): the shout's wait set anew, its pose played to its end. */
		bool ShoutAction();

		/** Frames before it may shout again. */
		int32 ShoutTimer = 0;
	};
}

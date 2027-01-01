#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

#include <memory>

namespace Psypher
{
	class FStageEffect;

	/** The gargoyle's actions above the common ones, by the game's own numbers. */
	namespace GargoyleAction
	{
		constexpr uint16 Fireball = 100, Tackle = 101, RollTurn = 102, DoubleRollTurn = 103, Statue = 104;
	}

	/** The shot a gargoyle looses, by the game's own number: its fireball. */
	namespace GargoyleShot
	{
		constexpr int32 Fireball = 0xD0;
	}

	/**
	 * The gargoyle (type 67): placed readied, it stands as a statue until the player comes near, then wakes into the
	 * air. Flying, it breathes three fireballs at once, tackles its target after a backswing, or rolls round through the
	 * depth of the stage to come at its target from the other side (once or twice); a draw picks among the choices its
	 * target's place allows.
	 */
	class FGargoyle : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FGargoyle(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);
		PSYPHERCORE_API ~FGargoyle() override;

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Gargoyle.mbs";
		static constexpr int32 Type = 67;

		/** It floats once past its entrance. */
		bool Floats() const override { return 1 < Action(); }
		/** None goes with one that was a statue, though its row is told of. */
		bool HasSmallGauge() const override { return false; }

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		void ClassAction(uint16 Action) override;
		void ActionChanging(uint16 Next) override;
		bool IdleStep(uint32 Level) override;
		void EntranceEnded() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		bool Hovers() const override { return false; }

	private:
		/** Its choice by the measure of its target; -1 for none. */
		int32 Choose(const FTargetMeasure& Of) const;
		/** Its fireballs: its breath, three fireballs ahead (level, up and down) from its mouth as it is newly posed, and
		 * itself kicked back. */
		void FireballAction();
		/** Its tackle at a level toward its point: its wind-up, its backswing, its tackle until there, its slowing; true
		 * once still. */
		bool TackleStep(uint32 Level);
		/** Its rolling turns at a level toward its point, a number of them; true once done (or at a wall). */
		bool RollTurns(uint32 Level, int32 Count);
		/** One rolling turn at a level, toward the view or away from it; true once still. */
		bool RollTurnStep(uint32 Level, bool bTowardView);
		/** Standing as a statue until the player comes near; then woken at its pose's anchor in the air. */
		void StatueAction();

		/** The trail its tackle leaves, ended as it slows. */
		std::weak_ptr<FStageEffect> Trail;
	};
}

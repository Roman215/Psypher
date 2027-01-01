#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The haunt's actions above the common ones, by the game's own numbers. */
	namespace HauntAction
	{
		constexpr uint16 QuickMove = 100, Scratch = 101, Thrust = 102, Rocket = 103;
	}

	/**
	 * The haunt (type 88): by the gap to its target and the height between them it walks, guards, hops back, darts
	 * up to its target leaving after-images (then scratches it, close and level), scratches, thrusts, leaps over it, or
	 * crouches and rockets up at a target above it. A draw picks among each place's choices, each weighed. Knocked
	 * down, it raises a burst of its own where it stands.
	 */
	class FHaunt : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FHaunt(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Haunt.mbs";
		static constexpr int32 Type = 88;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		int32 CounterAttack() const override { return 0x2F3; }
		void ActionChanging(uint16 Next) override;
		std::array<float, 4> Ranges() const override;
		bool MayChooseAfter(uint16 Action) const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;

	private:
		/** The choice by the measure, after the action that ended: a draw; -1 for none. */
		int32 Choose(const FTargetMeasure& Of, uint16 Ended);
		/**
		 * Its rocket at a level of its action: crouched (turned toward its point) for its start time; then sent straight
		 * at its point (or at its target's centre, when that stands ahead and above it within its heights and ranges) at
		 * its speed, falling slowly, turned along its flight, until it reaches the point (sent along or into the floor it
		 * stands on, it lands at once); its slowing, until it lands; its landing played. True once played.
		 */
		bool Rocket(uint32 Level, std::array<float, 2> Goal);
	};
}

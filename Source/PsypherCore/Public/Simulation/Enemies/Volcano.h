#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The volcano's actions above the common ones, by the game's own numbers. */
	namespace VolcanoAction
	{
		/** Its hops toward its point; its roll to it. */
		constexpr uint16 Hop = 100, Roll = 101;
	}

	/**
	 * The volcano (type 89): a lump of rock that hops toward a point past its target, landing in a cloud of dust, or
	 * rolls there once its curl has played its frames. Felled, it waits a while and bursts, its burst striking whatever
	 * is near as it fades. It comes into play by its own leap, bouncing once where it lands.
	 */
	class FVolcano : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FVolcano(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Volcane.mbs";
		static constexpr int32 Type = 89;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		bool DeathSequence(uint32 Level) override;
		void LeapInAction() override;
		std::array<float, 4> Ranges() const override;

	private:
		/** Its choice by the measure. */
		int32 Choose(const FTargetMeasure& Of);
		/** Its hops at a level of its action: crouched, a bound, its landing, a hop, again while its point lies ahead
		 * and no wall stops it; then its last landing. True once landed for good. */
		bool PlayHops(uint32 Level);
		/** Its roll at a level of its action: curled until its curl has looped its frames, then the charge to its point.
		 * True once done. */
		bool PlayRoll(uint32 Level);
	};
}

#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The geist's actions above the common ones, by the game's own numbers. */
	namespace GeistAction
	{
		constexpr uint16 Punch = 100, Acid = 101, Breath = 102, WarpOut = 103, WarpIn = 104, AirAcid = 105;
	}

	/** The shots a geist looses, by the game's own numbers. */
	namespace GeistShot
	{
		/** The acid it spits ahead, the acid it spits up into the air, the poison of its breath. */
		constexpr int32 Acid = 0xD1, AirAcid = 0xD2, Breath = 0xD3;
	}

	/**
	 * The geist (type 68): by the gap to its target it walks, punches, spits acid ahead (or high into the air at a
	 * target far above or below it), breathes poison, hops back, turns about, or sinks out of sight and rises again
	 * beside its target. A draw picks among each place's choices, each weighed. Knocked down, it raises a burst of its
	 * own where it stands.
	 */
	class FGeist : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FGeist(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Geist.mbs";
		static constexpr int32 Type = 68;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		void ActionChanging(uint16 Next) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		std::array<float, 2> HopBackSpeed() const override;
		bool DeathSequence(uint32 Level) override;

	private:
		/** The choice by the measure: the choices its place allows, each weighed, and a draw. */
		int32 Choose(const FTargetMeasure& Of);
		/** Its acid ahead (101) or into the air (105): spat from its hand as the pose raises it. */
		void SpitAcid(bool bIntoTheAir);
		/** Its poison breath (102): its breath drawn, the poison loosed every so often for a time, its end. */
		void Breathe();
		/**
		 * Its sinking out of sight, at a level of its action: sunk at a rate; then out of sight, out of play and unpushed
		 * for some frames. True once they are out.
		 */
		bool SinkOut(uint32 Level, uint32 Frames);
		/**
		 * Its rising again, at a level of its action: on the floor beneath, out of sight and out of play for some frames,
		 * a puff of dust about its feet every tenth frame; then risen, facing a live target. True once risen.
		 */
		bool RiseAgain(uint32 Level, uint32 Frames);
		/** Its warp in (104): placed by its target (or about it) as it begins, then risen there. */
		void WarpIn();
	};
}

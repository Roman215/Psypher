#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	/**
	 * A thing of the stage's that breaks (character type 12, 35 variants): phozon crystals, bones, pots, snowmen, boxes,
	 * barrels, a dove's nest, stones, a salamander's egg, fake gargoyles, a snail's shell and hanging fruit. It stands
	 * where it was placed, held there (it neither falls nor is pushed), with its row's hit points at its level (a crystal
	 * half of them). Struck, it shakes; broken, its pieces fly off the way it was struck, it gives up its phozons and what
	 * it holds, plays its breaking and is gone (the egg's shell stays). Breaking it counts as finding the treasure its
	 * arrangement names.
	 */
	class FBreakable final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 12;
		static constexpr int32 Variants = 35;

		PSYPHERCORE_API FBreakable(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		bool CastsNoShadow() const override { return true; }
		/** The hanging fruit. */
		bool Floats() const override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void Request(uint16 Action) override { ObjectRequest(Action); }
		void EndAction(int32 Reason) override;
		void RunActions() override;
		FStatusRules StatusRules() const override
		{
			FStatusRules Rules;
			Rules.bAlternateGrowth = bAlternateGrowth;
			return Rules;
		}
		/** Its row's hit points by its variant's share. */
		void AdjustStatus(FActorStatus& Status) override;
		/** Broken, its pieces fly (a bone turned from the blow first). */
		void AfterHit(FHitRecord& Hit) override;
		void Felled() override;

	private:
		void Step();
		/** Every step once it has appeared: held where it stands, pushless and out of the enemies' sight. */
		void HoldInPlace();
		/** Its pieces thrown off around its centre, spread about the way away from the blow. */
		void ScatterFragments(float Direction);
	};
}

#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	/**
	 * A fruit hanging on a plant grown from a planted seed (character type 9): it hangs where its plant holds it and
	 * shows the pose its plant gives it. A strike does not land on it; it only marks it struck, and its plant brings it
	 * down. Its plant gone, so is it.
	 */
	class FHangingFruit final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 9;

		PSYPHERCORE_API FHangingFruit(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, FRefinedObject& Plant, std::array<float, 2> Offset);

		/** It has been struck since it was hung. */
		bool Struck() const { return bStruck; }
		/** Where it hangs about its plant's place (across, its plant's way). */
		std::array<float, 2> Offset;
		/** The pose its plant gives it (its first, until it gives another). */
		int32 Pose = 0;
		/** Held still where its plant's pose now holds it. */
		void HoldAt(std::array<float, 2> At)
		{
			Offset = At;
			Gravity = 0.0f;
			SetVelocity({0.0f, 0.0f});
		}

		/** It hangs where its plant holds it, then its pass. */
		void ThirdPass() override;
		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override { return Request == 10000 ? 0 : -1; }
		void Request(uint16 Action) override { ObjectRequest(Action); }
		void EndAction(int32 Reason) override;
		void RunActions() override;
		/** A strike turned away, the fruit marked struck. */
		bool AdmitsStrike(FHitRecord& Hit) override;
		FStatusRules StatusRules() const override
		{
			FStatusRules Rules;
			Rules.bAlternateGrowth = bAlternateGrowth;
			return Rules;
		}

	private:
		void Step();

		const FRefinedObject* Plant;
		bool bStruck = false;
	};
}

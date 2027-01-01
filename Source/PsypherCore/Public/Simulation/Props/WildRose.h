#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	/**
	 * A wild rose (character type 22, the rest stages'): once a planted seed has come near it, it gives its phozons off
	 * one at a time, for the planted seeds first, each counting as finding its treasure; given all, it fades away.
	 */
	class FWildRose final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 22;

		PSYPHERCORE_API FWildRose(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		std::optional<std::array<int32, 2>> PhozonsToGive() const override
		{
			return 0 <= PhozonsLeft ? std::optional(std::array{PhozonsLeft, PhozonCount()}) : std::nullopt;
		}

	protected:
		int32 MapAnimation(int32) override { return -1; }
		void Request(uint16 Action) override { ObjectRequest(Action); }
		void EndAction(int32 Reason) override;
		void RunActions() override;
		FStatusRules StatusRules() const override
		{
			FStatusRules Rules;
			Rules.bAlternateGrowth = bAlternateGrowth;
			return Rules;
		}

	private:
		void Step();
		/** Its bloom, giving off its phozons (step 0), then fading (step 1). */
		void BloomAction();
		/** A planted seed taking phozons lies within its reach. */
		bool SeedWithinReach() const;

		/** The phozons it has left to give (none counted yet: -1), and whether a seed has come near. */
		int32 PhozonsLeft = -1;
		bool bSeedCame = false;
	};
}

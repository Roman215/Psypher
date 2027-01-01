#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	/**
	 * The bell of the rest stages' travelling restaurant (character type 16), hung in each round's own look: the
	 * player's strike rings it, and the first ring brings the restaurant in to its right.
	 */
	class FRestaurantBell final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 16;

		PSYPHERCORE_API FRestaurantBell(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		/** It has brought the restaurant in. */
		bool Answered() const { return bAnswered; }

	protected:
		bool CastsNoShadow() const override { return true; }
		int32 MapAnimation(int32 Request) override;
		void Request(uint16 Action) override { ObjectRequest(Action); }
		void EndAction(int32 Reason) override;
		void AfterHit(FHitRecord& Hit) override;
		void RunActions() override;

	private:
		void BeforeStep();
		void Step();
		void RingAction();

		bool bAnswered = false;
		/** Its last strike came from its right: it swings the other way. */
		bool bStruckFromRight = false;
	};
}

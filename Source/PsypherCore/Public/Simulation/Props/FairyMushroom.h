#pragma once

#include "Simulation/Items/WorldItem.h"

namespace Psypher
{
	/**
	 * The fairy mushroom (character type 23): a thing of the stage's made as an item is, never to be taken. Resting, it
	 * shrinks the player (the small state, for its parameter's frames) as she comes within its reach, once each time she
	 * comes; she must leave its reach before it shrinks her again. Struck, it hops as an item does.
	 */
	class FFairyMushroom final : public FWorldItem
	{
	public:
		static constexpr int32 Type = 23;

		PSYPHERCORE_API FFairyMushroom(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		bool MayBeTaken() const override { return false; }

	protected:
		/** Its poses are its own animation alone, which its rest sets. */
		int32 MapAnimation(int32) override { return -1; }
		void Rest() override;
	};
}

#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	/**
	 * A phozon butterfly (character type 21): it hovers, drifting toward 300 above the floor under it, and sparkles now
	 * and then. While the player draws phozons in within reach of it, it gives one up every so often (the first at once),
	 * until it has given its row's count; then it flies off and is gone. Each one it gives counts as finding the treasure
	 * its arrangement names.
	 */
	class FButterfly final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 21;

		PSYPHERCORE_API FButterfly(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		bool Floats() const override { return true; }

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

	private:
		void Step();
		/** Its idle: hovering and giving up phozons (step 0), then flying off (step 1). */
		void HoverAction();
		/** Where its phozons and sparkles come from: its body's first corner of kind 5, or its centre. */
		std::array<float, 2> GivingPoint() const;

		/** The phozons it has left to give (none counted yet: -1), and the frames until it may give the next (none yet:
		 * -1, so the first comes at once), with the wait it was last given. */
		int32 PhozonsLeft = -1;
		int32 Wait = -1, LastWait = -1;
	};
}

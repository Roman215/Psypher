#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	/**
	 * A trap of the stage's (character type 14, four variants): it stands where it was placed, waits a while and strikes,
	 * its variant's attack carried through its striking poses, then waits again, for as long as the stage lasts.
	 */
	class FStageTrap final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 14;
		static constexpr int32 Variants = 4;
		/** Its one action of its own: its strike. */
		static constexpr uint16 Strike = 100;

		PSYPHERCORE_API FStageTrap(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		bool CastsNoShadow() const override { return true; }
		/** Whether its row keeps it off the ground. */
		bool Floats() const override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void Request(uint16 Action) override { ObjectRequest(Action); }
		/** Whatever it ended, it strikes next. */
		void EndAction(int32 Reason) override;
		void RunActions() override;

	private:
		void Step();
		/** Its strike: its poses played with its attack, then a wait of 300 to 479 frames. */
		void StrikeAction();
		/** Waits a number of frames, standing. */
		void Wait(int32 Frames);
	};
}

#pragma once

#include "Foundation/Types.h"

namespace Psypher::Simulation
{
	/**
	 * How many of the game's steps a display frame plays: the steps keep their own pace whatever the display's. A frame
	 * that took long plays a few at most, so that a game too slow for the machine runs slower instead of falling further
	 * behind.
	 */
	class FStepClock
	{
	public:
		static constexpr int32 MostSteps = 4;

		/** The steps due once so many seconds more have passed. */
		PSYPHERCORE_API int32 Pass(double Seconds);

		/** How much of the next step has passed, 0 to 1. */
		float Part() const { return static_cast<float>(Passed); }
		/** The display has lately been showing more frames than there are steps: there is something to show between two. */
		bool IsOutpaced() const { return bOutpaced; }

		/** Something other than play took the time until the next frame (a stage's loading): that frame plays one step. */
		void Restart() { bRestarted = true; }

	private:
		/** What has passed of the next step, in steps. */
		double Passed = 0.0;
		/** The steps a display frame has taken lately. */
		double Usual = 1.0;
		bool bRestarted = true;
		bool bOutpaced = false;
	};
}

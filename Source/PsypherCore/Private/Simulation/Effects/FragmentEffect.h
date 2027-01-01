#pragma once

#include "Simulation/Effects/StageEffects.h"

namespace Psypher
{
	/**
	 * A fragment of a broken thing (the effects of kind 8): one of its body's own pieces, thrown off spinning, falling and
	 * bouncing on the floors at half its speed until it comes to rest; it ends once it rests, leaves the stage's bounds
	 * or has flown for 300 frames.
	 */
	class FFragmentEffect final : public FStageEffect
	{
	public:
		FFragmentEffect(FStageEffects& Manager, int32 Kind, uint16 Serial) : FStageEffect(Manager, Kind, Serial) {}

		/** Its own speed across and down, apart from the effect's. */
		std::array<float, 2> FlightSpeed{0.0f, -20.0f};

	protected:
		void ClassStep(uint16) override;

	private:
		/** Its spin, in degrees a frame (none once it slows on landing), and the pull down on it. */
		float Spin = 18.0f;
		float Fall = 0.7f;
		bool bLanded = false;
	};
}

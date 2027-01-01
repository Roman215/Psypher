#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * The bugbear's draining circle (0x43): each body it strikes lets go a drop of life, from a point within it, that
	 * rises off to one side and homes back on the bugbear. Of its two other sprites, drawn before its body, the second
	 * plays its glow; nothing sets the first one's.
	 */
	class FDrainCircle final : public FRefinedShot
	{
	public:
		FDrainCircle(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		void AnimationSet() override;
		void SyncSprites() override;
		int32 SpritesDrawnBeforeBody() const override { return 2; }
		bool FlightEnds(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};
}

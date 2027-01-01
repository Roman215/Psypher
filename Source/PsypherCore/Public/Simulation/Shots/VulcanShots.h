#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** The Vulcan's fire bolt (straight or arched): where it lands, a pillar of fire rises, its way. */
	class FVulcanBolt final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void OnLanding() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};
}

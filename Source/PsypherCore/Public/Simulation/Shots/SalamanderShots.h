#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * A salamander's spit (0x1BD, the larger one's 0x1BF): a plain shot that, landing, leaves a fire where it lands,
	 * burning a while along the way it flew.
	 */
	class FSalamanderSpit final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void OnLanding() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};
}

#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** An alraune's mandragora seed: where it lands a mandragora comes up, readied, and the seed is gone. */
	class FMandragoraSeed final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void OnLanding() override;
	};
}

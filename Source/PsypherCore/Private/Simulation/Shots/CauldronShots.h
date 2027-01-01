#pragma once

#include "Simulation/Shots/HomingShot.h"

namespace Psypher
{
	/** A beam of the Cauldron's eye: a floor that is jumped up through does not stop it. */
	class FCauldronBeam final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void AfterSteps() override;
	};

	/** A missile of the Cauldron's drone: it slows as it turns toward its target, then flies at it ever faster. */
	class FCauldronMissile final : public FHomingShot
	{
	public:
		using FHomingShot::FHomingShot;

	protected:
		bool WaitFrame(uint32 Level) override;
		void SteerFrame(uint32 Level) override;
	};
}

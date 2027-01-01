#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** Galon's wraith: it stands before its target, two sacrificed with it, waits, and strikes. */
	class FGalonWraith final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};

	/** One sacrificed to Galon's wraith: it waits, then is struck down. */
	class FGalonSacrifice final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
	};
}

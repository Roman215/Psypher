#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** A boltergeist's seed: landed, it plays its landing out, and creeps come up where it lies. */
	class FCreepsSeed final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void LandedStep() override;
	};

	/** A dragon's fireball of a boltergeist's ring: where it lands it bursts. */
	class FDragonFire final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void DressShot(int32 Kind, FShotLook& Look) override;
		void OnLanding() override;
	};

	/**
	 * A spear of a boltergeist's ring: it flies up out of the view, waits there unseen, then falls from the roof at a
	 * place drawn about where it rose, striking as it falls, and strikes the ground where it lands.
	 */
	class FFallingSpear final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void OnLanding() override;
	};
}

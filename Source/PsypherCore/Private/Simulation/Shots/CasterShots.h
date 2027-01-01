#pragma once

#include "Simulation/Shots/HomingShot.h"

namespace Psypher
{
	/**
	 * The elf caster's spark: it homes on its target, and where it strikes it splits into sparks that scatter round
	 * the place and slow to a stop, harmless until they stand; they split again, up to the caster's last generation.
	 */
	class FSpark final : public FHomingShot
	{
	public:
		using FHomingShot::FHomingShot;

	protected:
		bool FlightEnds(uint32 Level) override;
		void OnStruck() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};

	/** The elf caster's healing light: it homes on an ally and, striking it, gives it back a share of its hit points. */
	class FHealingLight final : public FHomingShot
	{
	public:
		using FHomingShot::FHomingShot;

	protected:
		void AfterStrike(FHitRecord& Hit) override;
	};

	/**
	 * The elf caster's whirlwind: it drifts along the ground, and in the forest whose trees bear fruit it shakes a
	 * fruit loose from above it now and then and raises dust.
	 */
	class FWhirlwind final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};
}

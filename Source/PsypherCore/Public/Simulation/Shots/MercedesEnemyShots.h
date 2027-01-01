#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** Mercedes's burst (fought as an enemy): however it ends (struck, on the ground, landed or gone), it breaks into a
	 * ring of spread bolts. */
	class FMercedesBurst final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void DressShot(int32 Kind, FShotLook& Look) override;
		void OnStruck() override { Break(); }
		void OnGrounded() override { Break(); }
		void OnLanding() override { Break(); }
		void VanishStep() override;

	private:
		/** Its ring: its count of bolts evenly about it from a turn drawn at random, each 100 out. */
		void Break();
	};

	/**
	 * A flame of Mercedes's flame stream: a while after it appears it looses the stream's next flame ahead of it (from
	 * the stream's given number on, turned toward its target as far as it may), larger by the stream's growth; the last
	 * looses none.
	 */
	class FMercedesFlame final : public FRefinedShot
	{
	public:
		FMercedesFlame(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		void Forget(const FRefinedObject& Gone) override;

	protected:
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool FlightEnds(uint32 Level) override;

	private:
		void LooseNext();

		FShotLook::FFlameStream Stream;
	};

	/** Mercedes's grenade: landed, it blasts where it lies and in a row along its way, each later and smaller. */
	class FMercedesGrenade final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void DressShot(int32 Kind, FShotLook& Look) override;
		void OnLanding() override;
	};
}

#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** A drop of Wagner's fire rain: where it lands, a fire elemental rises. */
	class FWagnerFireRain final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void OnLanding() override;
	};

	/** Wagner's tornado: as it stands, it sends out fire elementals ahead of it now and then (a second kind too, made
	 * outright, where its row's harder settings ask). */
	class FWagnerTornado final : public FRefinedShot
	{
	public:
		FWagnerTornado(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** One of its row's: the frames between its elementals, and between the others (none: never). */
		void SetElementalIntervals(int32 Every, int32 SecondEvery)
		{
			ElementalEvery = Every;
			SecondKindEvery = SecondEvery;
		}

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		int32 ElementalEvery = 0;
		int32 SecondKindEvery = 0;
	};

	/** Wagner's fireball: where it lands, a blaze stands. */
	class FWagnerFireball final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void OnLanding() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};
}

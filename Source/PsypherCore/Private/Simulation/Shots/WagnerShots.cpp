#include "Simulation/Shots/WagnerShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/Elemental.h"
#include "Simulation/Enemies/Wagner.h"
#include "Simulation/Enemies/WagnerParameters.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	namespace
	{
		/** The elementals: a fire one where a drop lands, the tornado's, and the larger fire ones its row makes. */
		constexpr int32 DropElemental = 0, TornadoElemental = 2, RowElemental = 5;
		/** A tornado sends nothing out over its first frames; it sends them a little ahead, from up to this high. */
		constexpr uint32 TornadoQuiet = 60;
		constexpr float TornadoAhead = 60.0f, TornadoHighest = -600.0f;
	}

	void FWagnerFireRain::OnLanding()
	{
		if (Objects != nullptr)
		{
			Objects->Summon(FElemental::Type, DropElemental, *this, Body.Motion.Position, Way()[0]);
		}
	}

	FWagnerTornado::FWagnerTornado(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		ElementalEvery = static_cast<int32>(Parameters.Float(WagnerParameter::TornadoElementalEvery));
	}

	bool FWagnerTornado::FlightEnds(uint32 Level)
	{
		// Past its first frames, every some frames an elemental a little ahead and up to some way above.
		const uint32 Age = Sequence.Ages()[Level];
		const auto Ahead = [this]
		{
			const float X = Body.Motion.Position[0] + Way()[0] * TornadoAhead;
			return std::array<float, 2>{X, Combat::RandomBetween(Random, TornadoHighest, 0.0f) + Body.Motion.Position[1]};
		};
		if (Objects == nullptr)
		{
			return false;
		}
		if (TornadoQuiet < Age && Age % static_cast<uint32>(ElementalEvery) == 0)
		{
			Objects->Summon(FElemental::Type, TornadoElemental, *this, Ahead(), Way()[0]);
		}
		if (0 < SecondKindEvery && TornadoQuiet < Age && Age % static_cast<uint32>(SecondKindEvery) == 0)
		{
			Objects->MakeActor(FElemental::Type, RowElemental, *this, Ahead(), Way()[0]);
		}
		return false;
	}

	void FWagnerFireball::OnLanding()
	{
		LaunchShot(WagnerShot::Blaze, Body.Motion.Position, {Way()[0], 0.0f}, 0);
	}

	void FWagnerFireball::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != WagnerShot::Blaze)
		{
			return;
		}
		// Its blaze burns in its own body, at its scale, and dies down in a pose of its own.
		Look = FShotLook{};
		Look.Animations = FRefinedShot::Look().Animations;
		Look.Poses[3] = 0x60;
		Look.Poses[8] = 0x61;
		Look.Scale = DrawScale;
	}
}

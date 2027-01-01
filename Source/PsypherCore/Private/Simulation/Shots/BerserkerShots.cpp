#include "Simulation/Shots/BerserkerShots.h"

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Berserker.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	namespace
	{
		namespace Parameter
		{
			/** BERSERKER.THROW_STRAIGHT_LANDWAVE_SAFEHEIGHT, _INTERVALTIME. */
			constexpr std::size_t LandWaveHeight = 0xFE2, LandWaveInterval = 0xFE3;
		}

		/** The flash the straight axe leaves where it flies. */
		constexpr int32 AxeFlash = 0x8E;
		/** Its waves and the arched axe's blasts: a step of 320 along the ground from any height, at their own scale. */
		constexpr float AnyHeight = 100000.0f, GroundStep = 320.0f;
	}

	bool FStraightAxe::FlightEnds(uint32 Level)
	{
		const uint32 Every = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::LandWaveInterval)));
		if (Sequence.Ages()[Level] % Every == 0)
		{
			if (FStageEffect* Flash = RaiseCommonEffect(AxeFlash))
			{
				Flash->Place = Body.Motion.Position;
				Flash->Direction = {FacingX, 0.0f};
			}
			if (HeightAboveFloor() <= Parameters.Float(Parameter::LandWaveHeight))
			{
				LaunchGroundShot(BerserkerShot::LandWave, Body.Motion.Position, {FacingX, 0.0f}, 0, 1.0f, AnyHeight,
					GroundStep);
			}
		}
		return false;
	}

	void FStraightAxe::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != BerserkerShot::LandWave)
		{
			return;
		}
		// One of the common effects' two waves (a draw).
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x35;
	}

	void FArchedAxe::OnLanding()
	{
		LaunchGroundShot(BerserkerShot::ArchedBlast, Body.Motion.Position, {FacingX, 0.0f}, 0, 1.0f, AnyHeight,
			GroundStep);
	}

	void FArchedAxe::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != BerserkerShot::ArchedBlast)
		{
			return;
		}
		// One of the common effects' two blasts (a draw).
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x2B;
	}
}

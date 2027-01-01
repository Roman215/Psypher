#include "Simulation/Shots/CasterShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/ElfCaster.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		namespace Parameter
		{
			/** The sparks a spark splits into, and the generation past which they no longer split. */
			constexpr std::size_t SparkSplits = 0xC62, SparkGenerations = 0xC63;
			/** The frames between the fruits a whirlwind shakes loose, and the times a fruit bounces. */
			constexpr std::size_t FruitInterval = 0xC67, FruitBounces = 0xC6B;
		}

		/** The fruits a whirlwind shakes loose, one of them a draw. */
		constexpr int32 Fruits[] = {0xDC, 0xDE, 0xE0, 0xE2, 0xE5, 0xEB, 0xED, 0xF0, 0xFF, 0x102};
		/** The round whose trees bear fruit: Ringford's. */
		constexpr int32 FruitRound = 6;
		/** Below this height above the floor a whirlwind touches the ground. */
		constexpr float Touching = 30.0f;
		/** A light's share of its ally's hit points. */
		constexpr float HealShare = 0.3f;
	}

	bool FSpark::FlightEnds(uint32 Level)
	{
		// A split spark is harmless, and out of play, until it has slowed to a stand.
		if (0 < Homing.Generation)
		{
			const float Speed = std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
			if (0.1f < Speed)
			{
				AttackId = -1;
				ObjectFlags[0] |= 1u << 16;
			}
		}
		return FHomingShot::FlightEnds(Level);
	}

	void FSpark::OnStruck()
	{
		if (Parameters.Int(Parameter::SparkGenerations) <= Homing.Generation)
		{
			return;
		}
		// It splits into sparks scattered evenly round its place from a drawn start.
		const int32 Count = Parameters.Int(Parameter::SparkSplits);
		uint32 Degrees = Random.Next();
		if (Count <= 0)
		{
			return;
		}
		Degrees %= 360u;
		const std::array<float, 2> Place = Body.Motion.Position;
		const auto Quarter = GameQuarterSine();
		for (int32 Index = 0; Index < Count; ++Index, Degrees += static_cast<uint32>(360 / Count))
		{
			std::array<float, 2> Way{1.0f, 0.0f};
			Simulation::TurnPoint(Quarter, static_cast<float>(static_cast<int32>(Degrees)) * 0.017453292f, Way[0], Way[1]);
			LaunchShot(ElfCasterShot::SplitSpark, Place, Way);
		}
	}

	void FSpark::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != ElfCasterShot::SplitSpark)
		{
			return;
		}
		Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x4B;
		Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) + 0x4D;
		Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) + 0x4D;
		Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) + 0x4D;
		Look.Homing.Generation = Homing.Generation + 1;
		Look.Scale = {1.5f, 1.5f};
	}

	void FHealingLight::AfterStrike(FHitRecord& Hit)
	{
		// Only the ally it homes on takes its light.
		if (Hit.Target == nullptr || Hit.Target != Homing.Target)
		{
			return;
		}
		Hit.Target->Heal(static_cast<int32>(static_cast<float>(Hit.Target->MostHitPoints()) * HealShare));
		Request(ShotAction::Struck);
	}

	bool FWhirlwind::FlightEnds(uint32 Level)
	{
		if (Objects == nullptr || Objects->Settings.Round != FruitRound)
		{
			return false;
		}
		const float Floor = Body.Ground.Contact.Position[1];
		if (100000.0f <= Floor || Touching <= std::fabs(Body.Motion.Position[1] - Floor))
		{
			return false;
		}
		const uint32 Age = Sequence.Ages()[Level];
		if (Age % static_cast<uint32>(Parameters.Int(Parameter::FruitInterval)) == 0)
		{
			// A fruit falls from above it, a little to one side or the other.
			std::array<float, 2> Start{Body.Motion.Position[0], Floor};
			const float Above = Combat::RandomBetween(Random, 40.0f, 60.0f);
			std::array<float, 2> Way{0.0f, -1.0f};
			Start[1] -= Above;
			const int32 Lean = static_cast<int32>(Random.Next() % 30u) - 15;
			Simulation::TurnPoint(GameQuarterSine(), static_cast<float>(Lean) * 0.017453292f, Way[0], Way[1]);
			if (FRefinedShot* Fruit = LaunchShot(ElfCasterShot::Fruit, Start, Way))
			{
				Fruit->SetStartSpeed(Combat::RandomBetween(Random, Fruit->Speeds()[0], Fruit->Speeds()[1]));
			}
		}
		if (Age % 10u == 0)
		{
			constexpr int32 DashDust = 5;
			RaiseFloorEffect(DashDust, 0.0f);
		}
		return false;
	}

	void FWhirlwind::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != ElfCasterShot::Fruit || Objects == nullptr)
		{
			return;
		}
		const int32 Fruit = Fruits[Random.Next() % 10u];
		Look = FShotLook{};
		Look.Animations = Objects->ItemAnimations();
		Look.Poses[3] = Fruit;
		Look.Bounce.Bounces = Parameters.Int(Parameter::FruitBounces);
	}
}

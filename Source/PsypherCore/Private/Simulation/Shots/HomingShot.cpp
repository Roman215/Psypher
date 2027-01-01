#include "Simulation/Shots/HomingShot.h"

#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;
	}

	FHomingShot::FHomingShot(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay), Homing(InLook.Homing)
	{
	}

	void FHomingShot::Forget(const FRefinedObject& Gone)
	{
		FRefinedShot::Forget(Gone);
		if (Homing.Target == &Gone)
		{
			Homing.Target = nullptr;
		}
	}

	bool FHomingShot::FlightEnds(uint32 Level)
	{
		const uint32 Age = Sequence.Ages()[Level];
		const auto Next = [this, Level] { Sequence.SetStep(Level, static_cast<uint16>(Sequence.Steps()[Level] + 1)); };
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// It waits out its frames before it steers.
			if (Homing.Wait < 1 || static_cast<uint32>(Homing.Wait) < Age || WaitFrame(Level + 1))
			{
				Next();
			}
			return false;
		case 1:
			if (0 < Homing.Steer && static_cast<uint32>(Homing.Steer) < Age)
			{
				Next();
				return false;
			}
			SteerFrame(Level + 1);
			return false;
		case 2:
			return SteeringEnds(Level + 1);
		default:
			return false;
		}
	}

	void FHomingShot::SteerAt(const std::array<float, 2>& Point, float Turn)
	{
		if (Point[0] * Point[0] + Point[1] * Point[1] < Epsilon)
		{
			return;
		}
		float Distance = 0.0f;
		const std::array<float, 2> Way = WayTo(Point, Distance);
		if (!(Speed() < Distance))
		{
			return;
		}
		// The angle from its heading to the point, bounded by its turn; it flies on at its speed along its new heading.
		const float Degrees = DegreesTo(Way);
		TurnHeading(Degrees < -Turn ? -Turn : (Turn < Degrees ? Turn : Degrees));
		FlyAlongHeading();
	}

	std::array<float, 2> FHomingShot::HomingPoint() const
	{
		return Homing.Target != nullptr ? Homing.Target->DamageCentre() : Homing.Point;
	}

	std::array<float, 2> FHomingShot::WayTo(const std::array<float, 2>& Point, float& Distance) const
	{
		const auto& Place = Body.Motion.Position;
		const float Across = NearerX(Place[0], Point[0]) - Place[0], Down = Point[1] - Place[1];
		Distance = std::sqrt(Across * Across + Down * Down);
		if (Distance < Epsilon)
		{
			return {0.0f, 0.0f};
		}
		const float Inverse = 1.0f / Distance;
		return {Across * Inverse, Down * Inverse};
	}

	float FHomingShot::DegreesTo(const std::array<float, 2>& Way) const
	{
		const float Cross = Heading[0] * Way[1] - Heading[1] * Way[0];
		const float Dot = Way[1] * Heading[1] + Heading[0] * Way[0];
		return static_cast<float>(Simulation::TableArctangent(Cross, Dot)) * 9.58738e-05f * 57.295776f;
	}

	void FHomingShot::TurnHeading(float Degrees)
	{
		Simulation::TurnPoint(GameQuarterSine(), Degrees * 0.017453292f, Heading[0], Heading[1]);
		const float Length = std::sqrt(Heading[0] * Heading[0] + Heading[1] * Heading[1]);
		if (Length < Epsilon)
		{
			Heading = {0.0f, 0.0f};
			return;
		}
		const float Inverse = 1.0f / Length;
		Heading = {Inverse * Heading[0], Inverse * Heading[1]};
	}

	void FHomingShot::FlyAlongHeading()
	{
		const float Length = Speed();
		VelocityX = Length * Heading[0];
		Body.Ground.VerticalVelocity = Heading[1] * Length;
	}

	float FHomingShot::Speed() const
	{
		return std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
	}
}

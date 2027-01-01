#include "GwendolynShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;

		namespace Parameter
		{
			constexpr std::size_t CometBlastScale = 587, CometFireX = 588, CometFireY = 589, CometDegreesLeast = 590,
				CometDegreesMost = 591;
		}
	}

	FIceBlitzShot::FIceBlitzShot(int32 InKind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FHomingShot(InKind, InOwner, InLook, Place, Direction, InDelay)
	{
	}

	void FIceBlitzShot::Aim(FRefinedObject* Target, int32 Wait, float Turn)
	{
		Homing.Point = {0.0f, 0.0f};
		Homing.Target = Target;
		StopFrames = Wait;
		Homing.Turn = Turn;
	}

	bool FIceBlitzShot::FlightEnds(uint32 Level)
	{
		const uint32 Age = Sequence.Ages()[Level];
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 0)
		{
			// It slows to a stop, its speeds kept for when it sets off again.
			if (Sequence.OnEntry(Level, true))
			{
				KeptStart = StartSpeed;
				KeptTop = TopSpeed;
				Acceleration = 0.0f;
				TopSpeed = Speed();
			}
			if (0.0f < Speed())
			{
				VelocityX *= 0.9f;
				Body.Ground.VerticalVelocity *= 0.9f;
			}
			else
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			if (StopFrames < static_cast<int32>(Age))
			{
				Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
			}
			return false;
		}
		if (Step != 1)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			Acceleration = KeptStart;
			TopSpeed = KeptTop;
			SetOffFacing = FacingX;
		}
		const int32 Frames = static_cast<int32>(Age);
		if ((0 <= Homing.Wait && Frames < Homing.Wait) || (0 <= Homing.Steer && Homing.Steer < Frames))
		{
			return false;
		}
		const std::array<float, 2> Point = HomingPoint();
		if (Point[0] * Point[0] + Point[1] * Point[1] < Epsilon)
		{
			return false;
		}
		float Distance = 0.0f;
		const std::array<float, 2> Way = WayTo(Point, Distance);
		// Within a frame's flight of its target, its flight ends (unless it flies on through).
		if (!bThroughTarget && Distance <= Speed())
		{
			return true;
		}
		if (SteerAfter < Frames)
		{
			float Degrees = DegreesTo(Way);
			if (0 < UpperFrames)
			{
				// Its first turns go the long way round, over the top.
				--UpperFrames;
				if (0.0f <= SetOffFacing)
				{
					if (0.0f < Degrees)
					{
						Degrees -= 360.0f;
					}
				}
				else if (Degrees < 0.0f)
				{
					Degrees += 360.0f;
				}
			}
			TurnHeading(Degrees < -Homing.Turn ? -Homing.Turn : (Homing.Turn < Degrees ? Homing.Turn : Degrees));
		}
		FlyAlongHeading();
		return false;
	}

	bool FViewFrost::FlightEnds(uint32 /*Level*/)
	{
		ObjectFlags[2] |= 1u << 8;
		if (Objects != nullptr)
		{
			const FStageCameraPose& View = Objects->Camera().Pose();
			Body.Motion.Position = {View.X, View.Y};
			const float Scale = View.Zoom <= 0.0f ? 1.0f : 1.0f / View.Zoom;
			DrawScale = {Scale, Scale};
		}
		return false;
	}

	void FCometSpear::OnAppear()
	{
		const FRefinedObject* Thrower = Owner();
		if (Thrower == nullptr)
		{
			return;
		}
		const auto& Place = Thrower->Body.Motion.Position;
		Body.Motion.Position = {Parameters.Float(Parameter::CometFireX) + Place[0],
			Parameters.Float(Parameter::CometFireY) + Place[1]};
		const float Degrees = Combat::RandomBetween(Random, Parameters.Float(Parameter::CometDegreesLeast),
			Parameters.Float(Parameter::CometDegreesMost));
		const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Degrees * 0.017453292f);
		Heading = {Way[0] * Thrower->Facing(), Way[1]};
	}

	void FCometSpear::OnLanding()
	{
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
		}
		LaunchShot(GwendolynShot::CometBlast, Body.Motion.Position, {FacingX, 0.0f});
	}

	void FCometSpear::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != GwendolynShot::CometBlast)
		{
			return;
		}
		Look.Poses[3] = 0x33;
		const float Scale = Parameters.Float(Parameter::CometBlastScale);
		Look.Scale = std::array<float, 2>{Scale, Scale};
	}

	bool FFeather::FlightEnds(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			SetLookGravity(0.0f);
			if (std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity) < 0.1f)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			SetLookGravity(1.0f);
			return Grounded();
		default:
			return false;
		}
	}
}

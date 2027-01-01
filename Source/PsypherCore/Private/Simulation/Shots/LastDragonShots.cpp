#include "Simulation/Shots/LastDragonShots.h"

#include "Simulation/Enemies/LastDragonParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = LastDragonParameter;

	FLastDragonBolt::FLastDragonBolt(int32 InKind, FRefinedObject& Owner, const FShotLook& Look,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(InKind, Owner, Look, Place, Direction, InDelay)
	{
		Body.GroundRules.Accept = &RunsAlong;
		Body.GroundRules.Context = this;
	}

	bool FLastDragonBolt::RunsAlong(const FStageFloorSegment& Floor, const void* Bolt)
	{
		for (const int32 Owner : static_cast<const FLastDragonBolt*>(Bolt)->Floors)
		{
			if (Owner == 0)
			{
				return false;
			}
			if (Owner == static_cast<uint16>(Floor.Owner))
			{
				return true;
			}
		}
		return false;
	}

	FLastDragonBullet::FLastDragonBullet(int32 InKind, FRefinedObject& Owner, const FShotLook& Look,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(InKind, Owner, Look, Place, Direction, InDelay)
	{
		ShotFlags() |= ShotFlag::Weightless;
		StartSpeed = Parameters.Float(Parameter::BulletStart);
		TopSpeed = Parameters.Float(Parameter::BulletTop);
	}

	void FLastDragonBullet::AfterSteps()
	{
		ObjectFlags[0] |= Object::PassesFloors;
	}

	void FLastDragonBullet::Accelerate()
	{
		constexpr float Epsilon = 1.1920929e-07f;
		constexpr int32 SlowsIn = 60;
		const float Steering = Parameters.Float(Parameter::BulletSteering);
		const uint32 Age = Sequence.Ages()[0];
		const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (static_cast<uint32>(FramesGiven() - SlowsIn) < Age)
		{
			const std::array<float, 2> Speed = Velocity();
			const float Length = std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]);
			const float Slowed = Length - Steering;
			const float Share = Epsilon <= Length ? 1.0f / Length : 0.0f;
			SetVelocity({Slowed * (Share * Speed[0]), Slowed * (Share * Speed[1])});
		}
		else if (static_cast<uint32>(Parameters.Int(Parameter::BulletSteersAfter)) < Age && Player != nullptr)
		{
			const std::array<float, 2>& Hers = Player->Body.Motion.Position;
			const std::array<float, 2>& Own = Body.Motion.Position;
			const std::array<float, 2> To{Hers[0] + Beside[0] - Own[0], Hers[1] + Beside[1] - Own[1]};
			const float Length = std::sqrt(To[0] * To[0] + To[1] * To[1]);
			if (Parameters.Float(Parameter::BulletNear) < Length)
			{
				const float Share = Epsilon <= Length ? Steering / Length : 0.0f;
				SetVelocity({Share * To[0] + VelocityX, Share * To[1] + Body.Ground.VerticalVelocity});
			}
		}
		FRefinedShot::Accelerate();
	}
}

#include "Simulation/Shots/SkulldyShots.h"

#include "Simulation/Enemies/Skulldy.h"
#include "Simulation/Enemies/SkulldyParameters.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/StageCamera.h"

namespace Psypher
{
	namespace
	{
		namespace Parameter = SkulldyParameter;

		/** The wall's own effect as it rises. */
		constexpr int32 WallRising = 0x59;
		/** The frame of its rising the ground shakes on. */
		constexpr uint32 WallShakeFrame = 7;
	}

	FSkulldySpark::FSkulldySpark(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FHomingShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
	}

	bool FSkulldySpark::FlightEnds(uint32 Level)
	{
		// It grows as its frames run out.
		const float Scale = Parameters.Float(Parameter::SparkGrowth) * (1.0f - FramesLeftShare())
			+ Parameters.Float(Parameter::SparkScale);
		DrawScale = {Scale, Scale};
		return FHomingShot::FlightEnds(Level);
	}

	void FSkulldySpark::Burst()
	{
		const float Flown = 1.0f - FramesLeftShare();
		int32 Kind = SkulldyShot::FirstBurst;
		if (0.25f <= Flown)
		{
			Kind = 0.5f <= Flown ? (0.75f <= Flown ? SkulldyShot::LastBurst : SkulldyShot::FirstBurst + 2)
				: SkulldyShot::FirstBurst + 1;
		}
		LaunchShot(Kind, Body.Motion.Position, {FacingX, 0.0f});
		EndTask();
	}

	void FSkulldySpark::OnStruck()
	{
		Burst();
	}

	void FSkulldySpark::OnGrounded()
	{
		Burst();
	}

	void FSkulldySpark::OnLanding()
	{
		Burst();
	}

	void FSkulldySpark::BounceOffWall()
	{
		Burst();
	}

	void FSkulldySpark::VanishStep()
	{
		if (Sequence.OnEntry(0))
		{
			Burst();
		}
		FRefinedShot::VanishStep();
	}

	void FSkulldySpark::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind < SkulldyShot::FirstBurst || SkulldyShot::LastBurst < Kind)
		{
			return;
		}
		// The common effects' burst, at the spark's size.
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = 0x50;
		Look.Poses[8] = 0x51;
		Look.Scale = DrawScale;
	}

	FSkulldyWall::FSkulldyWall(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		// It stands as part of the stage, and rises with an effect of its own.
		bSuppliesStageCollision = true;
		RaiseOwnEffect(WallRising);
	}

	void FSkulldyWall::LandedStep()
	{
		// Stopped where it rises, its rising played; the ground shakes once it has stood a few frames, then it stays.
		constexpr uint32 Level = 1;
		if (Sequence.Steps()[Level] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(0, true))
		{
			SetVelocity({0.0f, 0.0f});
			ChangeAnimation(Pose(10007));
		}
		if (Sequence.Ages()[Level] == WallShakeFrame)
		{
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 2);
			}
			Sequence.NextStep(Level);
		}
	}

	void FSkulldyWall::SpentStep()
	{
		// Brought down, it crumbles where it stands and the ground shakes.
		if (Sequence.OnEntry(0, true))
		{
			SetVelocity({0.0f, 0.0f});
			ChangeAnimation(Pose(10005));
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 0);
			}
		}
		if (AnimationEnded())
		{
			EndTask();
		}
	}
}

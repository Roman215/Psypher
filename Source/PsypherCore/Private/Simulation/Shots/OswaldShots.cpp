#include "Simulation/Shots/OswaldShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/OswaldParameters.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The frames it flies on before it slows: struck, unstruck. */
		constexpr std::size_t SlowAfterStrike = 1351, SlowAfter = 1352;
		/** Its pose while it waits and as it comes back. */
		constexpr int32 WaitingPose = 0x9F;
		constexpr uint32 Walls = (1u << 1) | (1u << 2);
	}

	bool FOswaldKnife::FlightEnds(uint32 Level)
	{
		FRefinedObject* Thrower = Owner();
		if (Thrower == nullptr)
		{
			EndTask();
			return false;
		}
		const bool bLeft = Thrower->Action() != FollowedAction || bLetGo;
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			const uint32 Next = Level + 1;
			const uint32 Age = Sequence.Ages()[Next];
			if (Sequence.Steps()[Next] == 1)
			{
				// Slowing: it stops dead, and once still (or at a wall) it waits.
				if (Sequence.OnEntry(Next, true))
				{
					Acceleration = 0.0f;
					if (bStruck && Objects != nullptr)
					{
						Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 0);
						Objects->RequestHitStop(13);
					}
				}
				VelocityX = 0.0f * VelocityX;
				Body.Ground.VerticalVelocity = 0.0f * Body.Ground.VerticalVelocity;
				const float Speed = std::fabs(std::sqrt(VelocityX * VelocityX
					+ Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity));
				if (Speed < 0.01f || (Body.Motion.ContactFlags & Walls) != 0)
				{
					Sequence.SetStep(Level, Sequence.Steps()[Level] + 1);
				}
			}
			else if (Sequence.Steps()[Next] == 0)
			{
				if ((static_cast<uint32>(Parameters.Int(SlowAfterStrike)) < Age && bStruck)
					|| static_cast<uint32>(Parameters.Int(SlowAfter)) < Age)
				{
					Sequence.SetStep(Next, Sequence.Steps()[Next] + 1);
				}
			}
			if (bLeft)
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetLookPose(10003, WaitingPose);
				ChangeAnimation(Pose(10003));
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			if (bLeft)
			{
				Sequence.SetStep(Level, 2);
			}
			if (bQuiet)
			{
				StrikeWith(-1);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				// Back to its owner's centre in twelve frames.
				SetLookPose(10003, WaitingPose);
				ChangeAnimation(Pose(10003));
				Acceleration = 0.0f;
				const std::array<float, 2> Centre = Thrower->DamageCentre();
				const float To = NearerX(Body.Motion.Position[0], Centre[0]);
				VelocityX = (To - Body.Motion.Position[0]) * 0.083333336f;
				Body.Ground.VerticalVelocity = (Centre[1] - Body.Motion.Position[1]) * 0.083333336f;
			}
			if (!bLetGo)
			{
				StrikeWith(-1);
			}
			if (12 <= Sequence.Ages()[1])
			{
				EndTask();
			}
			return false;
		default:
			return false;
		}
	}

	bool FVoidPillar::FlightEnds(uint32 Level)
	{
		if (Objects == nullptr)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, {4.0f, 4.0f, 4.0f, 1.0f, 120});
		}
		// The box about it, of the plain void's size whichever pillar it is (the berserk's own with the port's fix).
		const bool bBerserk = Kind() == 0x197 || Kind() == 0x198;
		const bool bStronger = bBerserk && Objects->Settings.BerserkVoid == EBerserkVoid::Stronger;
		const auto& [X, Y] = Body.Motion.Position;
		FForceZone Zone;
		Zone.Point = Body.Motion.Position;
		Zone.Power = Parameters.Float(bStronger ? OswaldParameter::BVoidPower : OswaldParameter::VoidPower);
		Zone.Area = FStrikeBox::Centred(X, Y,
			Parameters.Float(bStronger ? OswaldParameter::BVoidAreaX : OswaldParameter::VoidAreaX),
			Parameters.Float(bStronger ? OswaldParameter::BVoidAreaY : OswaldParameter::VoidAreaY));
		Zone.Owner = this;
		Objects->AddForceZone(Zone);
		return false;
	}

	void FDainsleifBlow::AfterStrike(FHitRecord& Hit)
	{
		FViewFrost::AfterStrike(Hit);
		constexpr uint32 Unmarked = (1u << 1) | (1u << 14);
		if (Hit.Target != nullptr && (Hit.Target->FrameFlags() & Object::TwentyFour) == 0
			&& (Hit.Target->SecondFrameFlags() & Unmarked) == 0)
		{
			// A number for a mark that is never made; what is drawn after it depends on it.
			constexpr float Most = 80.0f;
			Combat::RandomBetween(Random, 0.0f, Most);
		}
	}
}

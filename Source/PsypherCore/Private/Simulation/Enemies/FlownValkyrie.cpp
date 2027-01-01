#include "Simulation/Enemies/Valkyrie.h"

#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/StageCameraTask.h"

#include <bit>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** VALKYRIE.GLIDEATK_RISESPEED and its SH_* parameters: its idle, its run back, its swoop's speeds and its
		 * brake's. */
		namespace Parameter
		{
			constexpr std::size_t DiveRise = 0x13FF, IdleFrames = 0x1420;
			constexpr std::size_t RunAcceleration = 0x1421, RunDeceleration = 0x1422;
			constexpr std::size_t SwoopAcceleration = 0x1423, SwoopSpeed = 0x1424, SwoopDeceleration = 0x1425;
			constexpr std::size_t BrakeSpeed = 0x1426, BrakeGravity = 0x1427;
		}

		/** The leader's call: its pose, the pose after, and the frames the first holds at most. */
		constexpr int32 Calling = 0x84, Called = 0x87;
		constexpr uint32 CallFrames = 45;
		/** How far back it runs; its pass's glide: toward a place this far behind, its top speed, gain, slowing and
		 * stop, and its rise (the leader's higher). */
		constexpr float RunBack = 340.0f;
		constexpr float PassBehind = 1000.0f, PassTop = 15.0f, PassGain = 0.3f, PassSlowing = 0.3f, PassStop = 0.5f;
		constexpr float PassAhead = 5.0f, PassRise = -14.0f, LeaderPassRise = -20.0f;
		/** The frames it hides out of the view after its pass. */
		constexpr uint32 HiddenFrames = 30;
		/** Where it comes in again below the view's top (the leader higher). */
		constexpr float SwoopBelowTop = 240.0f, LeaderSwoopBelowTop = 200.0f;
		/** The swoop's poses: ahead, braking, turning about. */
		constexpr int32 Swooping = 0x51, Braking = 0x52, Turning = 0x56;
		/** The gravity it swoops by (just under 0.007, as the program keeps it). */
		constexpr float SwoopGravity = std::bit_cast<float>(0x3BE56041u);
		/** The plain form brakes within this of its target ahead; the leader turns within this of the view's right. */
		constexpr float BrakeNear = 250.0f, TurnShort = 360.0f;
		/** Its draw rank, but the leader's. */
		constexpr int32 PlainDrawRank = 2;
	}

	FFlownValkyrie::FFlownValkyrie(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FValkyrie(BodyAnimations, InParameters, InRandom, InVariant)
	{
		ObjectType = Type;
	}

	void FFlownValkyrie::Request(uint16 Next)
	{
		FRefinedEnemy::Request(Next);
	}

	void FFlownValkyrie::ClassSetUp()
	{
		// The plain form sets off at once; the leader waits to come into the view.
		if (!Leads())
		{
			Course = ECourse::RunBack;
		}
	}

	void FFlownValkyrie::ClassFrameFlags()
	{
		ObjectFlags[1] |= Object1::Pinned;
	}

	void FFlownValkyrie::AfterStep()
	{
		if (!Leads())
		{
			DrawRank = PlainDrawRank;
		}
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown | Object1::NeverLeftBehind
			| Object1::NeverFallenAway;
	}

	bool FFlownValkyrie::ChooseAttacking()
	{
		switch (Course)
		{
		case ECourse::Waiting:
			if ((Body.Motion.ContactFlags & Contact::OutOfView) != 0)
			{
				return false;
			}
			Course = ECourse::RunBack;
			if (!Leads())
			{
				return false;
			}
			Request(FlownValkyrieAction::Call);
			return true;
		case ECourse::RunBack:
		{
			// Back a little, running all the way, then its pass.
			FMoveOrder Order;
			Order.bFollows = false;
			Order.Point = {Body.Motion.Position[0] - RunBack, Body.Motion.Position[1]};
			const float Gain = Parameters.Float(Parameter::RunAcceleration);
			const float Slowing = Parameters.Float(Parameter::RunDeceleration);
			Order.Walk = {Gain, Gain, Slowing};
			Order.Run = {Gain, Gain, Slowing};
			Order.RunFrom = 0.0f;
			StartMove(Order);
			Course = ECourse::Swoop;
			Request(FlownValkyrieAction::Pass);
			return true;
		}
		case ECourse::Swoop:
			// In again from behind, high in the view.
			FacingX = 1.0f;
			Body.Motion.Position[1] = Objects->Camera().Top() + (Leads() ? LeaderSwoopBelowTop : SwoopBelowTop);
			Course = ECourse::Done;
			Request(FlownValkyrieAction::Swoop);
			return true;
		default:
			return false;
		}
	}

	bool FFlownValkyrie::MayChooseAfter(uint16) const
	{
		return true;
	}

	bool FFlownValkyrie::CounterStep(uint32 Level)
	{
		return FRefinedEnemy::CounterStep(Level);
	}

	int32 FFlownValkyrie::IdleChoiceFrames(uint16) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	void FFlownValkyrie::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		const uint16 Step = Sequence.Steps()[Level];
		switch (Number)
		{
		case FlownValkyrieAction::Call:
			if (Step == 0)
			{
				ChangeAnimation(Calling);
				if (AnimationEnded() || CallFrames < Sequence.Ages()[Level])
				{
					Sequence.SetStep(Level, 1);
				}
			}
			else if (Step == 1)
			{
				ChangeAnimation(Called);
				if (AnimationEnded())
				{
					EndAction(0);
				}
			}
			break;
		case FlownValkyrieAction::Pass:
			if (Step == 0)
			{
				// The leader glides at once; the plain form once back at its point.
				if (Leads() || WalkStep(Level + 1) || bMoveArrived)
				{
					Sequence.SetStep(Level, 1);
				}
			}
			else if (Step == 1)
			{
				const std::array<float, 2> SetOff{FacingX * PassAhead + VelocityX,
					(Leads() ? LeaderPassRise : PassRise) + Body.Ground.VerticalVelocity};
				if (Glide(Body.Motion.Position[0] - PassBehind, PassTop, PassGain, PassSlowing, PassStop, Level + 1, SetOff)
					|| (Body.Motion.ContactFlags & Contact::LeftOfView) != 0)
				{
					Sequence.SetStep(Level, 2);
				}
			}
			else if (Step == 2)
			{
				// Hidden out of the view, still and out of every play, for a while.
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
				ObjectFlags[0] |= Object::OutOfSight | Object::NoPush | Object::Sixteen | Object::OwnMotion
					| Object::Floating;
				ObjectFlags[2] |= Object2::Shadowless | Object2::Hidden;
				if (HiddenFrames < Sequence.Ages()[Level])
				{
					EndAction(0);
				}
			}
			break;
		case FlownValkyrieAction::Swoop:
			ObjectFlags[0] |= Object::PassesFloors;
			if (Step == 0)
			{
				if (Approach(Level + 1))
				{
					Sequence.SetStep(Level, 1);
				}
			}
			else if (Step == 1)
			{
				ObjectFlags[1] &= ~Object1::Pinned;
				if (Dive(Parameters.Float(Parameter::DiveRise), 1.0f, Level + 1))
				{
					EndTask();
					return;
				}
			}
			if ((Body.Motion.ContactFlags & Contact::BelowView) != 0)
			{
				EndTask();
			}
			break;
		default:
			break;
		}
	}

	bool FFlownValkyrie::Approach(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush | Object::OwnMotion;
		const float Slowing = Parameters.Float(Parameter::SwoopDeceleration);
		const float Brake = Parameters.Float(Parameter::BrakeSpeed);
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			ObjectFlags[1] &= ~Object1::Pinned;
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Swooping);
			}
			Gravity = SwoopGravity;
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::SwoopAcceleration),
				Parameters.Float(Parameter::SwoopSpeed));
			const FStageCameraTask& Camera = Objects->Camera();
			const float X = Body.Motion.Position[0];
			if (Leads())
			{
				// The leader turns about short of the view's right.
				if (TurnShort <= Camera.Right() - Objects->NearerTheView(X))
				{
					return false;
				}
				Sequence.SetStep(Level, 2);
				return false;
			}
			// The plain form brakes by its target ahead, or once past the view's middle.
			const bool bNear = Engaged != nullptr && Engaged->Body.Motion.Position[0] - X < BrakeNear;
			if (!bNear && 0.0f <= SideOf(X, (Camera.Left() + Camera.Right()) * 0.5f))
			{
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Braking);
			}
			Gravity = Parameters.Float(Parameter::BrakeGravity);
			VelocityX = Ease(VelocityX, Slowing, Brake);
			return std::fabs(VelocityX) <= Brake;
		case 2:
			ObjectFlags[1] &= ~Object1::Pinned;
			if (Sequence.OnEntry(Level, true))
			{
				FacingX = -FacingX;
				ChangeAnimation(Turning);
			}
			Gravity = Parameters.Float(Parameter::BrakeGravity) * 0.5f;
			VelocityX = Ease(VelocityX, Slowing, 0.0f);
			return std::fabs(VelocityX) <= 0.0f && AnimationEnded();
		default:
			return false;
		}
	}
}

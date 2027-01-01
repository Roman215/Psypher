#include "Simulation/Player/Mercedes.h"

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/MercedesParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Sprites/PosedBox.h"

#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	namespace Parameter = MercedesParameter;

	namespace
	{
		/** Her rides in and out: her own effects, the view they are drawn in, and the box whose first corner carries her. */
		constexpr int32 RideInEffect = 0x82, RideOutEffect = 0x83, RideView = 39;
		constexpr uint32 RideBox = 5;
		/** Her poses: riding, turning from it, hovering; flying the stage; her boost's start; landing. */
		constexpr int32 RidingPose = 0x6D, RideTurnPose = 0x6E, HoverPose = 0x5C, FlownPose = 0x69, BoostStartPose = 0x6C,
			LandingPose = 0x6B;
		/** She rides in from this far behind where she comes out. */
		constexpr float RideInFrom = 1600.0f;
		/** Her ride off: the scroll's quickening and its most, first and once she rides; the frames before she rides,
		 * and those after it before the stage is left. */
		constexpr float FirstQuickening = 0.05f, FirstMost = 16.0f, RideQuickening = 3.0f, RideMost = 20.0f;
		constexpr uint32 RideWait = 30, LeaveWait = 18;
		/** Her landing: eased a share of the way under the camera's middle, at most so far a frame, this far below it. */
		constexpr float LandingEase = 0.1f, LandingMost = 5.0f, LandingBelow = 100.0f;
		/** A status's numbers: her curse and her freeze. */
		constexpr int32 LetOff[] = {StatusNumber::Curse, StatusNumber::Freeze};
	}

	void FMercedes::EnteredStage()
	{
		if (Objects != nullptr && Objects->Flown())
		{
			for (const int32 Status : LetOff)
			{
				if (FAttachedEffect* Effect = FindEffect(StatusNumber::EffectOf(Status)))
				{
					Effect->End();
				}
			}
			// Her frog form ends, its smoke raised, whether she was one or not.
			SetFrogForm(false);
			FlightFlags |= Flight::Stage | Flight::Flying;
		}
		else
		{
			FlightFlags &= ~(Flight::Stage | Flight::Flying);
		}
		FlightFlags |= Flight::Entered;
		FRefinedPlayer::EnteredStage();
	}

	uint16 FMercedes::FirstAction(bool bFalls) const
	{
		return OnShootingStage() ? MercedesAction::RideIn : FRefinedPlayer::FirstAction(bFalls);
	}

	void FMercedes::RaiseRide(int32 Animation)
	{
		bRideCounted = false;
		Ride.reset();
		if (FStageEffect* Effect = RaiseOwnEffect(Animation))
		{
			Effect->View = RideView;
			Effect->Place = {0.0f, 0.0f};
			Effect->Direction = {1.0f, 0.0f};
			Ride = Effect->weak_from_this();
		}
	}

	bool FMercedes::RideCorner(std::size_t Pace)
	{
		const std::shared_ptr<FStageEffect> Effect = Ride.lock();
		if (!Effect)
		{
			return false;
		}
		const float Rate = Parameters.Float(Pace) * 1000.0f;
		Effect->SpriteForDrawing().Speed = 0.0f <= Rate ? static_cast<int32>(Rate) : 0;
		const std::optional<Simulation::FPosedBox> Box = Simulation::FindPosedBox(Effect->Sprite(), RideBox,
			Simulation::ESpriteSpace::World, 0);
		if (!Box)
		{
			return false;
		}
		const std::array<float, 2> Corner = Box->Corner(0, Simulation::EMultiplyAdd::Rounded);
		if (!bRideCounted)
		{
			bRideCounted = true;
			RideLast = Corner;
		}
		SetVelocity({Corner[0] - RideLast[0], Corner[1] - RideLast[1]});
		RideLast = Corner;
		return true;
	}

	bool FMercedes::RideOver() const
	{
		const std::shared_ptr<FStageEffect> Effect = Ride.lock();
		return !Effect || Effect->Ended() || (Effect->Sprite().Flags & Simulation::SpriteFlags::Marked) != 0;
	}

	bool FMercedes::AskStageEnd()
	{
		if (Objects == nullptr)
		{
			return false;
		}
		if (Objects->bWonHere && Action() != MercedesAction::Land)
		{
			Request(MercedesAction::Land);
			return true;
		}
		if (Settings().bRoundFlag1)
		{
			Request(MercedesAction::FlyOut);
			return true;
		}
		return false;
	}

	void FMercedes::RideInAction()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush | Object::PassesFloors | Object::NearFallStart;
		ObjectFlags[1] |= Object1::PassesViewWalls;
		FlightFlags |= Flight::Flying;
		Gravity = 0.0f;
		ActionFlags |= Action::Quiet;
		if (Sequence.OnEntry(1, true))
		{
			SetAnimation(RidingPose);
			RaiseRide(RideInEffect);
			Body.Motion.Position[0] -= RideInFrom;
		}
		// Carried by her ride, she turns from it once it carries her back, then hovers.
		if (RideCorner(Parameter::RideInPace))
		{
			switch (Sequence.Steps()[2])
			{
			case 0:
				if (VelocityX < 0.0f)
				{
					SetAnimation(RideTurnPose);
					Sequence.SetStep(2, 1);
				}
				break;
			case 1:
				if (AnimationEnded())
				{
					SetAnimation(HoverPose);
					Sequence.SetStep(2, 2);
				}
				break;
			default:
				break;
			}
		}
		if (RideOver())
		{
			EndAction(0);
		}
	}

	void FMercedes::FlyOutAction()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush | Object::OutOfSight | Object::PassesFloors | Object::Sixteen;
		ObjectFlags[1] |= Object1::PassesViewWalls;
		FlightFlags |= Flight::Flying;
		Gravity = 0.0f;
		FacingX = 1.0f;
		ActionFlags |= Action::Quiet;
		if (Objects == nullptr)
		{
			return;
		}
		FStageCameraSequence& Camera = Objects->Camera().Sequence;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(FlownPose);
				SetVelocity({0.0f, 0.0f});
			}
			Camera.QuickenScroll(FirstQuickening, FirstMost);
			if (RideWait < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				RaiseRide(RideOutEffect);
			}
			Camera.QuickenScroll(RideQuickening, RideMost);
			RideCorner(Parameter::RideOutPace);
			// Her boost's start, its dash as she rides, then the stage left by its end a moment after her ride is over.
			switch (Sequence.Steps()[2])
			{
			case 0:
				if (Sequence.OnEntry(2, true))
				{
					ChangeAnimation(BoostStartPose);
				}
				if (AnimationEnded())
				{
					SetAnimation(RidingPose);
					Sequence.SetStep(2, 1);
				}
				break;
			case 1:
				if (RideOver())
				{
					Sequence.SetStep(2, 2);
				}
				break;
			case 2:
				if (LeaveWait < Sequence.Ages()[2])
				{
					Objects->FlyOut();
				}
				break;
			default:
				break;
			}
			break;
		default:
			break;
		}
	}

	void FMercedes::LandAction()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		Gravity = 0.0f;
		FacingX = 1.0f;
		if (Objects == nullptr)
		{
			return;
		}
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(FlownPose);
				SetVelocity({0.0f, 0.0f});
			}
			// Eased toward a point below the camera's middle.
			const FStageCameraPose& View = Objects->Camera().Pose();
			EaseToward({View.X, View.Y + LandingBelow}, LandingEase, LandingMost);
			if (Objects->Landed())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		}
		case 1:
			if (PlayToEnd(2, LandingPose))
			{
				EndAction(0);
				FlightFlags &= ~(Flight::Stage | Flight::Flying);
			}
			break;
		default:
			break;
		}
	}
}

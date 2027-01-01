#include "Simulation/Enemies/Salamander.h"

#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/StageCameraTask.h"

#include <string_view>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** Its run's speed and gain (its slowing the salamander's). */
		constexpr float RunTop = 18.0f, RunGain = 4.0f;
		/** How far ahead it runs, and from how far from there it runs rather than walks. */
		constexpr float RunAhead = 1370.0f, RunsFrom = 100.0f;
		/** Its breath's frames: no wind-up, then the breath. */
		constexpr int32 BreathCharge = 0, BreathFrames = 60;
		/** Going down for good: its pose, held no frames under the ground. */
		constexpr int32 GoingDown = 0x41;
	}

	FArrangedSalamander::FArrangedSalamander(const FSpriteAnimationSet& BodyAnimations,
		const FRefinedParameters& InParameters, Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FSalamander(BodyAnimations, InParameters, InRandom, InVariant)
	{
		ObjectType = Type;
	}

	void FArrangedSalamander::ClassSetUp()
	{
		FSalamander::ClassSetUp();
		Wait = Arranged.First;
		const std::string_view Word = Arranged.Word;
		if (Word.empty())
		{
			return;
		}
		Part = Word == "FIREBREATH" ? EPart::Breathing : Word == "RUNNER" ? EPart::Running : EPart::Spitting;
	}

	void FArrangedSalamander::ClassFrameFlags()
	{
		ObjectFlags[1] |= Object1::Pinned;
	}

	void FArrangedSalamander::ClassBeforeStep()
	{
		Frames = Frames < Wait ? Frames + 1 : Wait;
	}

	bool FArrangedSalamander::InView() const
	{
		const FStrikeBox Box = Boxes().Kinds[StrikeKind::Body].At(Body.Motion.Position[0], Body.Motion.Position[1]);
		const FStageCameraTask& Camera = Objects->Camera();
		return Camera.Left() <= Objects->NearerTheView(Box.X1) && Objects->NearerTheView(Box.X0) <= Camera.Right()
			&& Camera.Top() <= Box.Y1 && Box.Y0 <= Camera.Bottom();
	}

	bool FArrangedSalamander::ChooseAttacking()
	{
		const FTargetMeasure Measure = MeasureTarget(*Engaged);
		uint16 Next = ObjectAction::Turn;
		if (!Measure.bBehind)
		{
			switch (Part)
			{
			case EPart::Going:
				Next = ArrangedSalamanderAction::Gone;
				break;
			case EPart::Running:
			{
				// Far ahead, then it spits.
				FMoveOrder Order;
				Order.bFollows = false;
				Order.Point = {Body.Motion.Position[0] + RunAhead, Body.Motion.Position[1]};
				Order.RunFrom = RunsFrom;
				StartMove(Order);
				Part = EPart::Spitting;
				Next = ObjectAction::Walk;
				break;
			}
			default:
				// In the view, and its wait past.
				if (!InView() || Frames < Wait)
				{
					return false;
				}
				if (Part == EPart::Breathing)
				{
					Next = ArrangedSalamanderAction::FireBreath;
				}
				else if (ChosenAfter == ArrangedSalamanderAction::Spit)
				{
					Next = ArrangedSalamanderAction::Gone;
				}
				else
				{
					Next = ArrangedSalamanderAction::Spit;
					Point = Measure.Centre;
				}
				break;
			}
		}
		Request(Next);
		return true;
	}

	bool FArrangedSalamander::MayChooseAfter(uint16) const
	{
		return true;
	}

	int32 FArrangedSalamander::IdleChoiceFrames(uint16 Ended) const
	{
		return FRefinedEnemy::IdleChoiceFrames(Ended);
	}

	FMoveSpeeds FArrangedSalamander::RunSpeeds() const
	{
		FMoveSpeeds Speeds = FSalamander::RunSpeeds();
		Speeds.Speed = RunTop;
		Speeds.Acceleration = RunGain;
		return Speeds;
	}

	void FArrangedSalamander::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case ArrangedSalamanderAction::Upper:
			if (UpperBite(0))
			{
				EndAction(0);
			}
			break;
		case ArrangedSalamanderAction::Spit:
			// Spat once, it goes.
			if (SpitSteps())
			{
				Part = EPart::Going;
				EndAction(0);
			}
			SpitShot();
			break;
		case ArrangedSalamanderAction::FireBreath:
			if (Breathe(BreathCharge, BreathFrames))
			{
				EndAction(0);
			}
			break;
		case ArrangedSalamanderAction::Gone:
			if (Burrow(1, GoingDown, 0))
			{
				EndTask();
			}
			break;
		default:
			break;
		}
	}
}

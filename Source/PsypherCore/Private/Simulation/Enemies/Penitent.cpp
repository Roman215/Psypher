#include "Simulation/Enemies/Penitent.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"

#include <utility>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** Its poses by the request each answers. */
		constexpr std::pair<int32, int32> Poses[] = {
			{10000, 0}, {10001, 7}, {10002, 3}, {10003, 2}, {10004, 4}, {10005, 5}, {10030, 9}, {10050, 11},
			{10061, 11}, {10062, 1},
		};
		/** Its walk's pace across. */
		constexpr std::size_t WanderPace = 0x1236;
		/** Its setting off and its walk. */
		constexpr int32 SettingOff = 10003, Walking = 10004;
	}

	FPenitent::FPenitent(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InType, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = InType;
		Variant = InVariant;
		BodyLight = {true, {-14.0f, -120.0f}, {0x11, 0x88, 0, 0x10}, 600.0f};
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FPenitent::MapAnimation(int32 Request)
	{
		for (const auto& [Number, Animation] : Poses)
		{
			if (Number == Request)
			{
				return Animation;
			}
		}
		return -1;
	}

	void FPenitent::EndAction(int32)
	{
		// The wandering one wanders on; another idles its frames, with no choice of its own.
		if (ObjectType == Type && Variant == Wandering)
		{
			Request(PenitentAction::Wander);
			return;
		}
		const int32 Frames = IdleChoiceFrames(Action());
		Request(ObjectAction::Idle);
		IdleFrames = Frames;
	}

	void FPenitent::ClassAction(uint16 Action)
	{
		if (Action == PenitentAction::Wander)
		{
			WanderAction();
		}
	}

	void FPenitent::AfterStep()
	{
		// No strike reaches it, no body pushes it and no enemy sees it.
		ObjectFlags[0] |= Object::NoPush | Object::Sixteen | Object::OutOfSight;
	}

	void FPenitent::WanderAction()
	{
		Drag = 0.0f;
		float Pace = 0.0f;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (PlayToEnd(2, SettingOff))
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
		{
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(Walking);
			}
			// At a wall or where its floor runs out ahead it turns about (still walking this frame).
			const FStageFloorContact& Floor = Body.Ground.Contact;
			if (FacingX < 0.0f)
			{
				if ((Body.Motion.ContactFlags & Contact::WallLeft) != 0 || Floor.LeftDistance < ScaledWidth())
				{
					Sequence.SetStep(1, 2);
				}
			}
			else if (0.0f < FacingX)
			{
				if ((Body.Motion.ContactFlags & Contact::WallRight) != 0 || Floor.RightDistance < ScaledWidth())
				{
					Sequence.SetStep(1, 2);
				}
			}
			Pace = Parameters.Float(WanderPace) * FacingX;
			break;
		}
		case 2:
			if (TurnStep(2))
			{
				Sequence.SetStep(1, 0);
			}
			break;
		default:
			break;
		}
		VelocityX = Pace;
	}
}

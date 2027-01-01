#include "Simulation/Enemies/Warrior.h"

#include "Simulation/Objects/ObjectFlags.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** Its throw's pose; the box its hand is; the way up it throws. */
		constexpr int32 Throwing = 100;
		constexpr uint32 HandBox = 3;
		constexpr float ThrowRise = -0.8f;
		/** The frames it idles between choices. */
		constexpr int32 RestsFor = 30;
	}

	FFlownWarrior::FFlownWarrior(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FWarrior(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
	}

	bool FFlownWarrior::ChooseAttacking()
	{
		// Only once in the view, and only while it holds its weapon.
		if ((Body.Motion.ContactFlags & Contact::OutOfView) != 0 || Barehanded())
		{
			return false;
		}
		Request(FlownWarriorAction::Throw);
		return true;
	}

	bool FFlownWarrior::MayChooseAfter(uint16) const
	{
		return true;
	}

	int32 FFlownWarrior::IdleChoiceFrames(uint16) const
	{
		return RestsFor;
	}

	void FFlownWarrior::AfterStep()
	{
		FWarrior::AfterStep();
		ObjectFlags[1] |= Object1::Pinned;
	}

	void FFlownWarrior::ClassAction(uint16 Number)
	{
		if (Number != FlownWarriorAction::Throw)
		{
			FWarrior::ClassAction(Number);
			return;
		}
		constexpr uint32 Level = 1;
		if (PlayToEnd(Level, Throwing))
		{
			EndAction(0);
		}
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
			{
				ThrowWeapon(*Hand, {FacingX, ThrowRise});
			}
		}
	}
}

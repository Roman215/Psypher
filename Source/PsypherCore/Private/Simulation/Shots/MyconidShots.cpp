#include "Simulation/Shots/MyconidShots.h"

#include "Simulation/Enemies/Myconid.h"
#include "Simulation/Objects/ObjectFlags.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The mushroom's waiting pose. */
		constexpr int32 MushroomWaiting = 0x6F;
	}

	void FMyconidSpit::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != MyconidShot::SpitSplash)
		{
			return;
		}
		// In the spit's own body, at its scale.
		Look = FShotLook{};
		Look.Animations = &Animations;
		Look.Poses[3] = 0x52;
		for (std::size_t Pose = 4; Pose < Look.Poses.size(); ++Pose)
		{
			Look.Poses[Pose] = 0x54;
		}
		Look.Scale = DrawScale;
	}

	void FMyconidSpit::Splash()
	{
		LaunchShot(MyconidShot::SpitSplash, Body.Motion.Position, LaunchHeading());
		EndTask();
	}

	void FMyconidSpit::VanishStep()
	{
		if (Sequence.OnEntry(0))
		{
			Splash();
		}
		FRefinedShot::VanishStep();
	}

	bool FMyconidMushroom::FlightEnds(uint32 Level)
	{
		const FRefinedObject* Sower = Owner();
		if (Sower == nullptr || Sower->Action() != SowerAction)
		{
			return false;
		}
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MushroomWaiting);
			}
			AttackId = -1;
			ObjectFlags[0] |= Object::Sixteen | Object::TwentyFour;
			if (bSetOff)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Pose(10003));
			}
			return false;
		default:
			return false;
		}
	}
}

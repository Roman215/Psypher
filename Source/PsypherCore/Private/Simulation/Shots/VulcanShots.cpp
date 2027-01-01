#include "Simulation/Shots/VulcanShots.h"

#include "Simulation/Enemies/Vulcan.h"

namespace Psypher
{
	void FVulcanBolt::OnLanding()
	{
		LaunchShot(VulcanShot::Pillar, Body.Motion.Position, Heading);
	}

	void FVulcanBolt::DressShot(int32 Kind, FShotLook& Look)
	{
		// Its pillar plays from its own look's animations.
		if (Kind == VulcanShot::Pillar)
		{
			Look = FShotLook{};
			Look.Animations = this->Look().Animations;
			Look.Poses[3] = 0x57;
		}
	}
}

#include "Simulation/Shots/WarriorShots.h"

namespace Psypher
{
	void FWarriorWeapon::Forget(const FRefinedObject& Gone)
	{
		// Its warrior gone, it goes too.
		if (&Gone == Owner())
		{
			Request(ShotAction::Vanish);
		}
		FRefinedShot::Forget(Gone);
	}

	void FWarriorWeapon::LandedStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			OnLanding();
		}
		PlayOut(1, Pose(10007), true);
	}
}

#include "Simulation/Combat/WhipSlam.h"

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	void FWhipSlamWatch::Forget(const FRefinedObject& Gone)
	{
		if (ThrowerObject == &Gone)
		{
			ThrowerObject = nullptr;
		}
	}

	void FWhipSlamWatch::Step()
	{
		CountDownToEnd();
		if (ThrowerObject != nullptr)
		{
			// Still in the air, it waits on (its time's end has ended it already).
			if (!Owner->Grounded())
			{
				return;
			}
			Owner->BurstMarkFor(ThrowerObject);
			LaunchGroundShotOf(*ThrowerObject, ShotKind, Owner->Body.Motion.Position, {Owner->Facing(), 0.0f});
		}
		End();
	}
}

#include "Simulation/Combat/VelvetMark.h"

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	void FVelvetMark::Burst(const FRefinedObject* Striker)
	{
		if (bBurst || Striker == nullptr || Striker != MarkerObject)
		{
			return;
		}
		if (MarkerObject->BurstMark(Owner->Body.Motion.Position, Owner->Facing()))
		{
			bBurst = true;
		}
	}

	void FVelvetMark::Forget(const FRefinedObject& Gone)
	{
		if (MarkerObject == &Gone)
		{
			MarkerObject = nullptr;
		}
	}

	void FVelvetMark::ShowSign()
	{
		constexpr int32 Sign = 0xC1;
		if (Look || MarkerObject == nullptr || !MarkerObject->IsPlayer())
		{
			return;
		}
		if (FStageEffect* Raised = RaiseOwnEffectOf(*MarkerObject, Sign))
		{
			Look.Hold(*Raised);
			Raised->AttachAtCentre(*Owner, true, -1);
			Raised->Place = Owner->DrawnPlace();
			Raised->Direction = {Owner->Facing(), 0.0f};
		}
	}

	void FVelvetMark::Step()
	{
		CountDownToEnd();
		ShowSign();
		// Once its body is out of its struck and down actions (11-13, 25, 26), the next down may burst again.
		constexpr uint32 StruckActions = 0x6003800u;
		const uint16 Number = Owner->Action();
		if (26 < Number || ((StruckActions >> Number) & 1u) == 0)
		{
			bBurst = false;
		}
	}
}

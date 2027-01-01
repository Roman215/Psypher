#include "Simulation/Enemies/RefinedEnemy.h"

#include "Simulation/Effects/Phozons.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	void FRefinedEnemy::SpendPhozons(int32 Count)
	{
		const int32 Spent = Count < 0 ? 0 : -Count;
		const int32 Left = PhozonsTaken + Spent;
		PhozonsTaken = Left < 0 ? 0 : Left;
	}

	void FRefinedEnemy::AbsorbAction()
	{
		constexpr uint32 Level = 1;
		// The frame's mark that it is not drawing phozons in, which its request raises.
		constexpr uint32 NotAbsorbing = 1u << 21;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 10064))
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10065);
				if (Objects != nullptr)
				{
					Objects->Phozons().AddAbsorber(*this);
				}
			}
			ObjectFlags[1] &= ~NotAbsorbing;
			AbsorbingReach = AbsorbReach();
			if (AbsorbDone(Sequence.Ages()[Level]))
			{
				if (Objects != nullptr)
				{
					Objects->Phozons().RemoveAbsorber(*this);
				}
				Sequence.SetStep(Level, 2);
			}
			return;
		case 2:
			if (PlayToEnd(Level + 1, 10066))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FRefinedEnemy::TakePhozon(FPhozon& Phozon)
	{
		FRefinedObject::TakePhozon(Phozon);
		if (Phozon.Owner == EPhozonOwner::Enemy)
		{
			if (const int32 Healed = PhozonHeal(); Healed != 0)
			{
				Heal(Healed, false);
			}
		}
	}
}

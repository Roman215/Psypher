#include "Simulation/Shots/AlrauneShots.h"

#include "Simulation/Enemies/Alraune.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	void FMandragoraSeed::OnLanding()
	{
		// A mandragora summoned where it lies, heading its way, coming in readied (facing a way drawn).
		if (Objects != nullptr)
		{
			if (FRefinedEnemy* Mandragora = Objects->Summon(FAlrauneMandragora::Type, 0, *this, Body.Motion.Position,
				FacingX))
			{
				Mandragora->EnterFromViewEdge(0.0f, 0);
			}
		}
		EndTask();
	}
}

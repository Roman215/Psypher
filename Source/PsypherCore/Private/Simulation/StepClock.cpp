#include "Simulation/StepClock.h"

#include "Simulation/Pace.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	int32 FStepClock::Pass(double Seconds)
	{
		if (bRestarted)
		{
			bRestarted = false;
			Passed = 0.0;
			return 1;
		}
		const double Taken = Seconds > 0.0 ? Seconds * static_cast<double>(StepsPerSecond) : 0.0;
		Passed += Taken;
		// A display of 60 frames shows as many as there are steps. The two bounds lie apart, so that it does not go back and forth.
		constexpr double Weight = 0.05, Outpaced = 0.9, KeptUpWith = 0.96;
		Usual += (std::min(Taken, 2.0) - Usual) * Weight;
		bOutpaced = Usual < (bOutpaced ? KeptUpWith : Outpaced);
		const double Due = std::floor(Passed);
		if (Due > static_cast<double>(MostSteps))
		{
			Passed = 0.0;
			return MostSteps;
		}
		Passed -= Due;
		return static_cast<int32>(Due);
	}
}

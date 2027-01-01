#include "Simulation/Interface/ChainCounter.h"

#include <algorithm>

namespace Psypher
{
	void FChainCounter::Show(int32 Strikes, int32 Frames)
	{
		Count = Strikes;
		Shown = 0xFF;
		FadeLeft = Frames;
	}

	void FChainCounter::Break(bool bAtOnce)
	{
		Count = 0;
		bBroken = bBroken || bAtOnce;
	}

	void FChainCounter::Logic()
	{
		if (bHeld)
		{
			return;
		}
		constexpr float SlideStep = 1.0f / 15.0f;
		// Each of its steps is taken in the frame it is come to, the closing included.
		if (Step == EStep::Closed)
		{
			bBroken = false;
			if (Shown == 0 || Count < 1)
			{
				return;
			}
			Step = EStep::Opening;
			Left = 1.0f;
		}
		if (Step == EStep::Opening)
		{
			Left = std::max(0.0f, Left - SlideStep);
			if (0.0f < Left && !bBroken)
			{
				return;
			}
			Step = EStep::Running;
		}
		if (bBroken || Count < 1)
		{
			Step = EStep::Closed;
			Shown = 0;
			FadeLeft = 0;
			Left = 1.0f;
		}
	}

	void FChainCounter::Finish()
	{
		if (bHeld || FadeLeft == 0)
		{
			return;
		}
		Shown -= Shown / FadeLeft;
		--FadeLeft;
	}
}

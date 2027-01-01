#include "Simulation/Interface/ManualScreen.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		constexpr float PageWidth = 100.0f, ToPages = 0.01f;
		/** The most it goes a frame, gathered as fast; and the least as it comes to rest. */
		constexpr float Fastest = 6.5f, Gathers = 6.5f, Slowest = 0.01f;
		/** So many times its fastest before a page it begins to slow down. */
		constexpr float SlowsWithin = 3.0f;
		constexpr float Nothing = 1.1920929e-07f;

		bool IsNothing(float Value) { return std::fabs(Value) < Nothing; }
	}

	float FManualScreen::Goal() const
	{
		if (IsNothing(Side))
		{
			return At;
		}
		const float Pages = At * ToPages;
		if (0.0f < Side)
		{
			return (std::trunc(Pages) + 1.0f) * PageWidth;
		}
		const float Before = std::trunc(Pages) * PageWidth;
		return IsNothing(Before - At) ? std::trunc(Pages - 1.0f) * PageWidth : Before;
	}

	void FManualScreen::Pass()
	{
		if (IsNothing(Side))
		{
			return;
		}
		const float To = Goal();
		if (bPushed)
		{
			Pace = std::min(Pace + Gathers, Fastest);
		}
		else if (const float Left = std::fabs(To - At); Left < Fastest * SlowsWithin)
		{
			Pace = IsNothing(Left) ? 0.0f : std::max(Pace + Pace * Pace / (Left * -2.0f), Slowest);
		}
		At += Pace * Side;
		if (0.0f < Side ? To <= At : At <= To)
		{
			if (!bPushed)
			{
				At = To;
			}
			if (!bTurnedBack)
			{
				Shown = std::clamp(Shown + (0.0f < Side ? 1 : -1), 0, PageCount - 1);
			}
			bTurnedBack = false;
		}
		if (!bPushed && IsNothing(At - To))
		{
			Pace = Side = 0.0f;
		}
		bPushed = false;
	}

	void FManualScreen::Push(float ToSide)
	{
		bPushed = true;
		if (ToSide * Side < 0.0f)
		{
			bTurnedBack = !bTurnedBack;
		}
		Side = ToSide;
	}

	float FManualScreen::Passed() const
	{
		if (IsNothing(Side))
		{
			return 0.0f;
		}
		float Share = (PageWidth - std::fabs(Goal() - At)) * Side;
		if (bTurnedBack)
		{
			Share += Side <= 0.0f ? PageWidth : -PageWidth;
		}
		return Share * ToPages;
	}

	void FManualScreen::WhileOpening(FScreenFrame&)
	{
		constexpr uint16 Waits = 0, ComesUp = 1;
		if (Sequence.Steps()[1] == Waits && bRead)
		{
			Sequence.SetStep(1, ComesUp);
		}
		if (Sequence.Steps()[1] == ComesUp && static_cast<uint32>(Darkens) <= Sequence.Ages()[1])
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FManualScreen::WhileRunning(FScreenFrame& Frame)
	{
		Pass();
		const int32 Last = PageCount - 1;
		const int32 ComesTo = static_cast<int32>(Goal() * ToPages);
		if (Frame.Held(ELogicalInput::MenuRight) && Shown < Last && ComesTo != Last)
		{
			Push(1.0f);
		}
		else if (Frame.Held(ELogicalInput::MenuLeft) && 0 < Shown && ComesTo != 0)
		{
			Push(-1.0f);
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Sequence.SetStep(0, ScreenStep::Closing);
		}
	}

	void FManualScreen::WhileClosing(FScreenFrame&)
	{
		if (static_cast<uint32>(Darkens) <= Sequence.Ages()[0])
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}
}

#include "Simulation/Interface/ArtworksScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"

namespace Psypher
{
	namespace
	{
		constexpr int32 Passes = 293, Fades = 30;
	}

	bool FArtworksScreen::Change(FScreenFrame& Frame, bool bTo)
	{
		constexpr uint16 Darkens = 0, Reads = 1, Lightens = 2;
		FScreenFade& Fade = Frame.Screens.Fade;
		switch (Sequence.Steps()[1])
		{
		case Darkens:
			if (Sequence.OnEntry(1, true))
			{
				Fade.Begin(FScreenFade::EWay::Out, Fades);
			}
			else if (Fade.Over(FScreenFade::EWay::Out))
			{
				bShown = bRead = false;
				Sequence.SetStep(1, bTo ? Reads : Lightens);
			}
			return false;
		case Reads:
			bWants = true;
			if (bRead)
			{
				bWants = false;
				bShown = true;
				Sequence.SetStep(1, Lightens);
			}
			return false;
		default:
			if (Sequence.OnEntry(1, true))
			{
				Fade.Begin(FScreenFade::EWay::In, Fades);
				return false;
			}
			return Fade.Over(FScreenFade::EWay::In);
		}
	}

	void FArtworksScreen::WhileOpening(FScreenFrame& Frame)
	{
		if (Change(Frame, true))
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FArtworksScreen::WhileRunning(FScreenFrame& Frame)
	{
		const bool bBack = Frame.Repeated(ELogicalInput::MenuLeft), bOn = Frame.Repeated(ELogicalInput::MenuRight);
		if (bBack || bOn)
		{
			Frame.PlaySound(Passes);
			Asked = (Asked + (bBack ? Count - 1 : 1)) % Count;
			Sequence.SetStep(0, Turns);
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Close();
		}
	}

	void FArtworksScreen::InStep(FScreenFrame& Frame, uint16 Step)
	{
		if (Step == Turns && Change(Frame, true))
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FArtworksScreen::WhileClosing(FScreenFrame& Frame)
	{
		if (Change(Frame, false))
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}
}

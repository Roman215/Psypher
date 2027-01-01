#include "Simulation/Interface/DifficultyScreen.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	namespace
	{
		constexpr int32 Asks = 0x99;
		constexpr int32 DarkensIn = 60;
		/** Where the question stands. */
		constexpr std::size_t QuestionHeight = 0x19C5;
		/** Its steps: one chosen, and taken. */
		constexpr uint16 Choosing = 1, Took = 2;
	}

	FDifficultyScreen::FDifficultyScreen(bool bWithHardest, const FSpriteAnimationSet* Sprites) : Count(bWithHardest ? 4 : 3)
	{
		SetAnimations(Sprites);
		Open();
	}

	void FDifficultyScreen::Play()
	{
		Panel.Restart(Picture, 1.0f);
		++PlayCount;
	}

	void FDifficultyScreen::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Play();
			Frame.Screens.Message.ShowFor(Asks, -1);
			Frame.Screens.Message.Lower(Frame.Objects.Parameters().Float(QuestionHeight));
		}
		if (static_cast<uint32>(ComesIn) <= Sequence.Ages()[0])
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FDifficultyScreen::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.Steps()[1] == 0)
		{
			Sequence.SetStep(1, Choosing);
		}
		else if (Sequence.Steps()[1] == Choosing)
		{
			if (Frame.Pressed(ELogicalInput::MenuConfirm))
			{
				Frame.PlaySound(MenuSound::Decided);
				Sequence.SetStep(1, Took);
				return;
			}
			const int32 Way = Frame.Repeated(ELogicalInput::MenuUp) ? -1 : Frame.Repeated(ELogicalInput::MenuDown) ? 1 : 0;
			if (Way != 0)
			{
				Frame.PlaySound(MenuSound::Cursor);
				Chosen = (Chosen + Way + Count) % Count;
				Play();
			}
		}
		else if (Sequence.OnEntry(1, true))
		{
			bTaken = true;
			Play();
		}
		else if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Closing);
		}
	}

	void FDifficultyScreen::WhileClosing(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Frame.Screens.Fade.Begin(FScreenFade::EWay::Out, DarkensIn);
		}
		else if (Frame.Screens.Fade.Over(FScreenFade::EWay::Out))
		{
			Frame.Screens.Message.Dismiss();
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}
}

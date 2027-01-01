#include "Simulation/Interface/MessageDialog.h"

#include "Simulation/Interface/MenuSounds.h"

#include <array>

namespace Psypher
{
	namespace
	{
		/** A panel's animations, for a text of one line (every other's are as long): opening, shown, closing; a
		 * title's opening, which stands and closes by the two after it likewise. */
		namespace Panels
		{
			constexpr int32 Opens = 0x36F, Shown = 0x370, Closes = 0x371, TitleOpens = 0x136;
		}
		/** The question's yes and no: appearing, gone, each chosen and taken. */
		namespace Choices
		{
			constexpr int32 Opens = 0x1B1, Closes = 0x1B3;
			constexpr int32 Yes = 0x1B4, YesTaken = 0x1B5, No = 0x1B6, NoTaken = 0x1B7;
		}
		/** The frames a message is up before a button closes it, unless it is asked otherwise. */
		constexpr uint32 UsualLeastFrames = 30;
		/** The frames the question shows its answer for. */
		constexpr uint32 AnswerFrames = 40;

		/** The question's steps as it runs: begun, one chosen, taken, let go, leaving. */
		constexpr uint16 Begun = 0, Choosing = 2, Taken = 3, LetGo = 4, Leaving = 5;

		/** Any of the menus' buttons. */
		bool AnyButton(const FLogicalInputs& Inputs)
		{
			constexpr std::array Buttons = {ELogicalInput::MenuConfirm, ELogicalInput::MenuCancel,
				ELogicalInput::MenuSquare, ELogicalInput::MenuTriangle, ELogicalInput::MenuOption,
				ELogicalInput::MenuOther, ELogicalInput::MenuView, ELogicalInput::MenuEquip};
			for (const ELogicalInput Button : Buttons)
			{
				if (Inputs.Pressed(Button))
				{
					return true;
				}
			}
			return false;
		}
	}

	void FMessageDialog::Begin(int32 InMessage)
	{
		if (!bUp)
		{
			// Made anew for each message once the last has gone.
			Sequence.SetStep(0, ScreenStep::Made);
			bCloseAsked = false;
			bAsksButton = false;
			Queue.clear();
		}
		bUp = true;
		bHoldsStage = true;
		Shown = InMessage;
		Named = 0;
		SkillNamed = LineNamed = -1;
		Left = -1;
		Down = 0.0f;
		Numbers = {};
		bNamesNothing = false;
		Pictured.reset();
		LeastFrames = UsualLeastFrames;
		bAside = bTitle = bGlows = false;
		Revealed = -1.0f;
		++MadeCount;
		Open();
	}

	void FMessageDialog::Show(int32 InMessage, int32 InItem, std::array<int32, 2> InFigures)
	{
		Begin(InMessage);
		Named = InItem;
		Numbers = InFigures;
		bAsksButton = true;
	}

	void FMessageDialog::ShowFor(int32 InMessage, int32 Frames, int32 InItem, std::array<int32, 2> InFigures)
	{
		Begin(InMessage);
		Named = InItem;
		Numbers = InFigures;
		Left = Frames;
	}

	void FMessageDialog::ShowBriefly(int32 InMessage, uint32 Least, int32 Most)
	{
		Begin(InMessage);
		bAsksButton = true;
		LeastFrames = Least;
		Left = Most;
	}

	void FMessageDialog::ShowAside(int32 InMessage, int32 Frames, float InPace, float InRevealEnd, float InUp)
	{
		Begin(InMessage);
		Left = Frames;
		bAside = true;
		bHoldsStage = false;
		Pace = InPace;
		Revealed = 0.0f;
		RevealEnd = InRevealEnd;
		Up = InUp;
	}

	void FMessageDialog::ShowTitle(int32 InMessage, bool bButton, int32 Frames)
	{
		Begin(InMessage);
		bTitle = true;
		bAsksButton = bButton;
		if (!bButton)
		{
			Left = Frames;
			bHoldsStage = false;
		}
	}

	int32 FMessageDialog::PanelFirst() const
	{
		return bTitle ? Panels::TitleOpens : Panels::Opens;
	}

	void FMessageDialog::Dismiss()
	{
		Sequence.SetStep(0, ScreenStep::Closed);
		bOpenAsked = bCloseAsked = false;
		Queue.clear();
		bUp = false;
		Shown = -1;
	}

	void FMessageDialog::WhileOpening(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			// From its start even when the last message was let go as it opened.
			Panel.Restart(PanelFirst(), 1.0f);
			return;
		}
		if (Panel.MarkedThisStep())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FMessageDialog::WhileRunning(FScreenFrame& Frame)
	{
		Panel.Change(PanelFirst() + Panels::Shown - Panels::Opens);
		const bool bRevealed = Revealed < 0.0f || RevealEnd <= Revealed;
		// Its frames are counted once its words have all appeared.
		if (bRevealed && 0 < Left)
		{
			--Left;
		}
		if (bAsksButton && AnyButton(Frame.Inputs))
		{
			// A button shows the words whole first.
			if (!bRevealed)
			{
				Revealed = RevealEnd;
			}
			else if (LeastFrames <= Sequence.Ages()[0])
			{
				Close();
			}
		}
		if (Left == 0)
		{
			Close();
		}
	}

	void FMessageDialog::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(PanelFirst() + Panels::Closes - Panels::Opens);
			return;
		}
		if (Panel.Marked())
		{
			if (!Queue.empty())
			{
				Shown = Queue.front().Message;
				Named = Queue.front().Item;
				Queue.pop_front();
				// Whatever the page before stood on and beside, the next stands on the messages' own panel, its words alone.
				bAside = bTitle = bGlows = false;
				Revealed = -1.0f;
				Pictured.reset();
				Sequence.SetStep(0, ScreenStep::Opening);
				return;
			}
			Sequence.SetStep(0, ScreenStep::Closed);
			bUp = false;
			Shown = -1;
		}
	}

	void FMessageDialog::FinishPictures()
	{
		Panel.Step();
		// Its words appear in the frame's last pass, not while an aside opens.
		if (0.0f <= Revealed && Step() != ScreenStep::Opening)
		{
			Revealed += Pace;
		}
	}

	void FQuestionDialog::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		Choice.SetAnimations(Set);
	}

	void FQuestionDialog::FinishPictures()
	{
		Choice.Step();
		Panel.Step();
	}

	void FQuestionDialog::Ask(int32 InMessage, bool bInNoFirst)
	{
		Shown = InMessage;
		SkillNamed = LineNamed = -1;
		Number = 0;
		bNamesNothing = false;
		bNoFirst = bInNoFirst;
		Chosen = EAnswer::None;
		Given = EAnswer::None;
		Open();
	}

	void FQuestionDialog::WhileOpening(FScreenFrame&)
	{
		if (Sequence.Steps()[1] != 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				Choice.Change(bNoFirst ? Choices::No : Choices::Yes);
			}
			if (Choice.Marked())
			{
				Sequence.SetStep(0, ScreenStep::Running);
			}
			return;
		}
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Panels::Opens);
			Choice.Change(Choices::Opens);
			return;
		}
		if (Choice.Marked())
		{
			Sequence.SetStep(1, 1);
		}
	}

	void FQuestionDialog::WhileRunning(FScreenFrame& Frame)
	{
		switch (Sequence.Steps()[1])
		{
		case Begun:
			Sequence.SetStep(1, Choosing);
			break;
		case Choosing:
			if (Frame.Pressed(ELogicalInput::MenuConfirm))
			{
				Sequence.SetStep(1, Taken);
				Sequence.StopRepeating = true;
			}
			else if (Frame.Pressed(ELogicalInput::MenuCancel))
			{
				Sequence.SetStep(1, LetGo);
				Sequence.StopRepeating = true;
			}
			else if (Frame.Repeated(ELogicalInput::MenuUp) && Choice.Playing() != Choices::Yes)
			{
				Choice.Change(Choices::Yes);
			}
			else if (Frame.Repeated(ELogicalInput::MenuDown))
			{
				Choice.Change(Choices::No);
			}
			break;
		case Taken:
			if (Sequence.OnEntry(1, true))
			{
				const bool bNo = Choice.Playing() == Choices::No;
				Chosen = bNo ? EAnswer::No : EAnswer::Yes;
				Choice.Change(bNo ? Choices::NoTaken : Choices::YesTaken);
				break;
			}
			if (AnswerFrames < Sequence.Ages()[1])
			{
				Panel.Change(Panels::Closes);
				Sequence.SetStep(1, Leaving);
			}
			break;
		case LetGo:
			Frame.PlaySound(MenuSound::Cancelled);
			Chosen = EAnswer::None;
			Close();
			break;
		case Leaving:
			if (Choice.Marked() || Choice.TurnedBack())
			{
				Sequence.SetStep(0, ScreenStep::Closing);
			}
			break;
		default:
			break;
		}
	}

	void FQuestionDialog::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(1, true))
		{
			Given = Chosen;
			Panel.Change(Panels::Closes);
		}
		Choice.Change(Choices::Closes);
		if (Choice.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}
}

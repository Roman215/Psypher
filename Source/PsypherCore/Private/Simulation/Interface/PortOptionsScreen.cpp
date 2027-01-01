#include "Simulation/Interface/PortOptionsScreen.h"

#include "Simulation/Interface/GameWindow.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/PortLines.h"

namespace Psypher
{
	namespace
	{
		constexpr int32 ListRows = 7;

		/** Its steps as it runs. */
		constexpr uint16 Choosing = 0, Warns = 1, Turns = 2, Waits = 3;
	}

	FPortOptionsScreen::FPortOptionsScreen(EKind InKind) : FListScreen(ListRows, FPortList::TitleOf(InKind)), Page(InKind), Coming(InKind) {}

	void FPortOptionsScreen::SetUp(const FScreenFrame& Frame)
	{
		Page.Read(Frame.Objects.Settings.Options.Port, Frame.Objects.Settings.OwnWays, 0 < Frame.Screens.TrophyCount && Frame.Screens.bTrophyDress,
			Frame.Screens.Window != nullptr && Frame.Screens.Window->IsTouched(), Frame.Screens.bHasDress);
		List(Page.Count());
	}

	// The last item's words are the game's own.
	int32 FPortOptionsScreen::LineOf(int32 Place) const { return Page.IsLast(Place) ? DefaultsLine : Page.LineOf(Place); }

	int32 FPortOptionsScreen::Help() const
	{
		return AtLast() ? DefaultsHelp : Strikes(Choice()) ? FPortList::WaitsAs(Page.ItemAt(Choice()))->Help : Page.HelpOf(Choice());
	}

	FListValue FPortOptionsScreen::Value(int32 Place) const
	{
		return Strikes(Place) ? FListValue{.Shown = FListValue::EShown::Told, .Line = FPortList::WaitsAs(Page.ItemAt(Place))->Line} : Page.Value(Place);
	}

	void FPortOptionsScreen::Change(FScreenFrame& Frame, int32 By)
	{
		if (!Page.Value(Choice()).HasOn(By))
		{
			return;
		}
		Frame.PlaySound(MenuSound::Cursor);
		Page.Change(Choice(), By);
		Renew(Choice());
	}

	void FPortOptionsScreen::Renew(int32 Place)
	{
		if (Page.Count() != ItemCount())
		{
			Relist(Page.Count(), Place);
		}
	}

	bool FPortOptionsScreen::MayTake() const { return AtLast() || Page.Waits(Choice()) || Page.OpenedBy(Choice()) != nullptr; }

	void FPortOptionsScreen::Take()
	{
		if (AtLast())
		{
			Page.SetBack();
			Renew(Page.Count() - 1);
		}
		else if (const FPortList::FBehind* const Opened = Page.OpenedBy(Choice()); Opened != nullptr && !Opened->bWarns)
		{
			TurnTo(Opened->Page);
		}
		else
		{
			Sequence.SetStep(1, Opened != nullptr ? Warns : Waits);
		}
	}

	bool FPortOptionsScreen::GoesBack()
	{
		const FPortList::FBehind* const Behind = Page.Behind();
		if (Behind == nullptr)
		{
			return false;
		}
		TurnTo(Behind->Front);
		return true;
	}

	bool FPortOptionsScreen::Strikes(int32 Place) const { return Place == Choice() && Sequence.Steps()[1] == Waits; }

	void FPortOptionsScreen::Strike(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(1, true))
		{
			return;
		}
		if (Page.Give(Choice(), Frame.Inputs.Struck(), Frame.Inputs.StruckButton()))
		{
			Frame.PlaySound(MenuSound::Decided);
			Hand(Frame);
		}
		else if (Frame.Pressed(ELogicalInput::MenuConfirm) || Frame.Pressed(ELogicalInput::MenuCancel) || Frame.Pressed(ELogicalInput::Pause))
		{
			Frame.PlaySound(MenuSound::Cancelled);
		}
		else
		{
			return;
		}
		// What was struck means nothing to the list besides.
		Frame.Inputs.SuppressAll();
		Sequence.SetStep(1, Choosing);
	}

	void FPortOptionsScreen::Hand(FScreenFrame& Frame) const { Page.Hand(Frame.Objects.Settings.Options.Port); }

	void FPortOptionsScreen::TurnTo(EKind To)
	{
		Coming = To;
		Sequence.SetStep(1, Turns);
	}

	void FPortOptionsScreen::Turn()
	{
		if (Sequence.OnEntry(1, true))
		{
			Empty();
		}
		else if (IsEmpty())
		{
			const int32 Place = Page.Turn(Coming);
			Relist(Page.Count(), Place);
			Head(Page.Title());
			Sequence.SetStep(1, Choosing);
		}
	}

	void FPortOptionsScreen::WhileRunning(FScreenFrame& Frame)
	{
		switch (Sequence.Steps()[1])
		{
		case Choosing:
			if (RunList(Frame))
			{
				Hand(Frame);
			}
			break;
		case Waits:
			Strike(Frame);
			break;
		case Warns:
			if (FQuestionDialog& Question = Frame.Screens.Question; Sequence.OnEntry(1, true))
			{
				Question.Ask(PortLine::AsksToTellAhead, true);
			}
			else if (Question.Closed())
			{
				if (Question.Answer() == FQuestionDialog::EAnswer::Yes)
				{
					TurnTo(Page.OpenedBy(Choice())->Page);
				}
				else
				{
					Sequence.SetStep(1, Choosing);
				}
			}
			break;
		default:
			Turn();
			break;
		}
	}
}

#include "Simulation/Interface/FighterScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The questions: this one, and back to the attic; the line of the first character's name. */
		constexpr int32 AsksFighter = 0x3CB, AsksAttic = 0x80, FirstName = 76;
		/** The frames the one sent is shown, and the screen darkens over. */
		constexpr uint32 SentTime = 121;
		constexpr int32 DarkensIn = 10;
		/** How near its end a slide must have come for the next. */
		constexpr float NearlyThere = 80.0f;
	}

	FFighterScreen::FFighterScreen(const FLastBattles& InBattles) : Battles(InBattles) { Open(); }

	void FFighterScreen::WhileOpening(FScreenFrame&) { Sequence.SetStep(0, ScreenStep::Running); }

	void FFighterScreen::WhileRunning(FScreenFrame& Frame)
	{
		const uint16 Step = Sequence.Steps()[1];
		if (Step == Chooses || Step == AsksWho || Step == AsksWay)
		{
			constexpr float Most = 100.0f, Least = 1.0f;
			Simulation::StepToward(SlideAt, SlideTo, 0.1f, Most, Least);
			Simulation::StepToward(CursorAt, static_cast<float>(Cursor) * MarksApart, 0.5f, Most, Least);
		}
		switch (Step)
		{
		case Begins:
			Sequence.SetStep(1, Chooses);
			break;
		case Chooses:
			Choose(Frame);
			break;
		case Shelf:
			if (Sequence.OnEntry(1, true))
			{
				Frame.Screens.OpenShelf({.bToSilence = true});
			}
			else if (Frame.Screens.Shelf == nullptr)
			{
				Sequence.SetStep(1, Chooses);
			}
			break;
		case Saves:
		{
			std::unique_ptr<FSavesScreen>& Places = Frame.Screens.Saves;
			if (Sequence.OnEntry(1, true))
			{
				Places = std::make_unique<FSavesScreen>(FSavesScreen::EKind::Save, false, *Frame.Screens.Places);
				Places->Open();
				bHidden = true;
			}
			else if (Places->Closed())
			{
				Places.reset();
				bHidden = false;
				Sequence.SetStep(1, Chooses);
			}
			break;
		}
		case AsksWho:
			if (const std::optional<bool> Yes = Asked(Frame, AsksFighter, FirstName + Cursor))
			{
				Sequence.SetStep(1, *Yes ? Goes : Chooses);
			}
			break;
		case AsksWay:
			if (const std::optional<bool> Yes = Asked(Frame, AsksAttic, -1))
			{
				Cursor = *Yes ? ToAttic : Cursor;
				Sequence.SetStep(1, *Yes ? Darkens : Chooses);
			}
			break;
		case Goes:
			if (Sequence.OnEntry(1, true))
			{
				bSends = true;
			}
			if (SentTime <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Darkens);
			}
			break;
		default:
			if (Sequence.OnEntry(1, true))
			{
				Frame.Screens.Fade.Begin(FScreenFade::EWay::Out, DarkensIn);
			}
			else if (Frame.Screens.Fade.Over(FScreenFade::EWay::Out))
			{
				bAnswered = true;
				Sequence.SetStep(0, ScreenStep::Closed);
			}
			break;
		}
	}

	std::optional<bool> FFighterScreen::Asked(FScreenFrame& Frame, int32 Message, int32 Name)
	{
		FQuestionDialog& Question = Frame.Screens.Question;
		if (Sequence.OnEntry(1, true))
		{
			Question.Ask(Message);
			Question.NameLine(Name);
			return std::nullopt;
		}
		return Question.Closed() ? std::optional(Question.Answer() == FQuestionDialog::EAnswer::Yes) : std::nullopt;
	}

	void FFighterScreen::Choose(FScreenFrame& Frame)
	{
		const int32 Way = (Frame.Repeated(ELogicalInput::MenuDown) ? 1 : 0) - (Frame.Repeated(ELogicalInput::MenuUp) ? 1 : 0);
		if (Way != 0 && std::fabs(SlideAt - SlideTo) < NearlyThere)
		{
			Frame.PlaySound(MenuSound::Cursor);
			Turn(Way);
		}
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			if (Frame.Answer(!WasSent(Cursor)))
			{
				Sequence.SetStep(1, AsksWho);
			}
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Sequence.SetStep(1, AsksWay);
		}
		else if (Frame.Pressed(ELogicalInput::MenuEquip))
		{
			Frame.PlaySound(MenuSound::Decided);
			Sequence.SetStep(1, Shelf);
		}
		else if (Frame.Pressed(ELogicalInput::MenuView) && Frame.Screens.Places != nullptr)
		{
			Frame.PlaySound(MenuSound::Decided);
			Sequence.SetStep(1, Saves);
		}
	}

	void FFighterScreen::Turn(int32 Way)
	{
		// They go round from either end.
		const auto Round = [](int32 Index) { return (Index + Characters) % Characters; };
		Cursor = Round(Cursor + Way);
		const int32 First = Way < 0 ? Cursor : Cursor - 1;
		Shown = {Round(First), Round(First + 1)};
		SlideAt = Way < 0 ? -BooksApart : 0.0f;
		SlideTo = Way < 0 ? 0.0f : -BooksApart;
		bMoved = true;
	}
}

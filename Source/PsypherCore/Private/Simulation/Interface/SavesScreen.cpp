#include "Simulation/Interface/SavesScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Story/GameSave.h"
#include "Sound/StageMusic.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr int32 LightensIn = 5;
		/** The frames it is told for that something has been done. */
		constexpr int32 ToldFor = 60;
		/** The places the list keeps between the one chosen and its edge. */
		constexpr int32 Margin = 1;

		namespace Line
		{
			constexpr int32 AsksToSave = 0x7F, Overwrites = 0x42E, Saved = 0x430, LosesProgress = 0x431, Loads = 0x432,
				Loaded = 0x434, Begins = 0x435, Begun = 0x436, Deletes = 0x43F, Deleted = 0x441, Broken = 0x450, Unable = 0x452;
		}

		/** What is being done while it is chosen from. */
		namespace Doing
		{
			constexpr uint16 Nothing = 0, AsksSave = 1, Saves = 2, AsksLoad = 3, Loads = 4, AsksDelete = 5, Deletes = 6, Cannot = 7,
				AsksBegin = 8, Begins = 9, IsBroken = 10, GoesOn = 11;
		}

		bool IsUsed(const FGameSave* Game) { return Game != nullptr && Game->Frames != 0; }
	}

	FSavesScreen::FSavesScreen(EKind InKind, bool bInFromTitle, ISavePlaces& InPlaces, bool bInAsksFirst)
		: Saved(InPlaces), Shown(InKind), bFromTitle(bInFromTitle), bAsksFirst(bInAsksFirst)
		, Latest(InKind == EKind::Latest ? InPlaces.Latest() : std::vector<TSavedGame<FGameSave>>())
		, Listed(PlacesNow())
	{
		Select(StartsAt());
	}

	int32 FSavesScreen::StartsAt() const
	{
		if (Shown == EKind::Cleared || Shown == EKind::Latest)
		{
			return 0;
		}
		if (Shown == EKind::Load)
		{
			return std::max(0, bFromTitle ? Saved.Last() : Saved.InPlay());
		}
		if (0 <= Saved.InPlay())
		{
			return Saved.InPlay();
		}
		int32 Least = 0;
		for (int32 Place = 0; Place < Listed; ++Place)
		{
			const FGameSave* Game = Saved.At(Place);
			if (Game == nullptr && !Saved.IsBroken(Place))
			{
				return Place;
			}
			const auto Played = [this](int32 Of) { return Saved.At(Of) != nullptr ? Saved.At(Of)->Frames : 0; };
			Least = Played(Place) < Played(Least) ? Place : Least;
		}
		return Least;
	}

	void FSavesScreen::Select(int32 Place)
	{
		Chosen = (Place + Count()) % Count();
		WindowTop = std::clamp(WindowTop, Chosen + Margin - (Rows - 1), Chosen - Margin);
		WindowTop = std::clamp(WindowTop, 0, std::max(0, Count() - Rows));
	}

	const FGameSave* FSavesScreen::GameAt(int32 Row) const
	{
		return Count() <= Row ? nullptr : Shown == EKind::Latest ? LatestAt(Row).Game : Saved.At(Row);
	}

	bool FSavesScreen::CanTake(int32 Place) const
	{
		const FGameSave* Game = GameAt(Place);
		return IsUsed(Game) && (Shown != EKind::Cleared || Game->bCleared());
	}

	void FSavesScreen::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			bAnswered = false;
			Frame.Screens.Fade.Begin(FScreenFade::EWay::In, LightensIn);
		}
		else if (Frame.Screens.Fade.Over(FScreenFade::EWay::In))
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FSavesScreen::WhileRunning(FScreenFrame& Frame)
	{
		switch (Sequence.Steps()[1])
		{
		case First:
			if (!bAsksFirst)
			{
				Sequence.SetStep(1, ComesUp);
			}
			else if (Sequence.OnEntry(1, true))
			{
				Frame.Screens.Question.Ask(Line::AsksToSave);
			}
			else if (Frame.Screens.Question.Closed())
			{
				if (Frame.Screens.Question.Answer() == FQuestionDialog::EAnswer::Yes)
				{
					Sequence.SetStep(1, ComesUp);
				}
				else
				{
					Close();
				}
			}
			break;
		case ComesUp:
			if (ComesIn <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Choosing);
			}
			break;
		case Choosing:
			Choose(Frame);
			break;
		default:
			break;
		}
	}

	void FSavesScreen::Choose(FScreenFrame& Frame)
	{
		switch (Sequence.Steps()[2])
		{
		case Doing::Nothing:
			if (Frame.Repeated(ELogicalInput::MenuUp) || Frame.Repeated(ELogicalInput::MenuDown))
			{
				Frame.PlaySound(MenuSound::Cursor);
				Select(Chosen + (Frame.Repeated(ELogicalInput::MenuUp) ? -1 : 1));
			}
			else if (Frame.Repeated(ELogicalInput::MenuLeft) || Frame.Repeated(ELogicalInput::MenuRight))
			{
				const int32 To = std::clamp(Chosen + (Frame.Repeated(ELogicalInput::MenuLeft) ? -Rows : Rows), 0, Count() - 1);
				if (To != Chosen)
				{
					Frame.PlaySound(MenuSound::Cursor);
					Select(To);
				}
			}
			else if (Frame.Pressed(ELogicalInput::MenuConfirm))
			{
				if (Shown == EKind::Cleared)
				{
					if (Frame.Answer(CanTake(Chosen)))
					{
						Sequence.SetStep(2, Doing::AsksBegin);
					}
					break;
				}
				Frame.PlaySound(MenuSound::Decided);
				if (Shown == EKind::Latest)
				{
					Sequence.SetStep(2, Doing::GoesOn);
				}
				else if (Shown == EKind::Save)
				{
					// Nothing is asked where nothing is lost.
					Sequence.SetStep(2, Saved.At(Chosen) != nullptr || Saved.IsBroken(Chosen) ? Doing::AsksSave : Doing::Saves);
				}
				else if (CanTake(Chosen))
				{
					Sequence.SetStep(2, Doing::AsksLoad);
				}
				else if (Saved.IsBroken(Chosen))
				{
					Sequence.SetStep(2, Doing::IsBroken);
				}
				else
				{
					Frame.PlaySound(MenuSound::Refused);
				}
			}
			else if (Shown != EKind::Cleared && Shown != EKind::Latest && Frame.Pressed(ELogicalInput::MenuSquare))
			{
				Frame.PlaySound(MenuSound::HeldApart);
				if (Saved.At(Chosen) != nullptr || Saved.IsBroken(Chosen))
				{
					Sequence.SetStep(2, Doing::AsksDelete);
				}
				else
				{
					Frame.PlaySound(MenuSound::Refused);
				}
			}
			else if (Frame.Pressed(ELogicalInput::MenuCancel))
			{
				Frame.PlaySound(MenuSound::Cancelled);
				Close();
			}
			break;
		case Doing::AsksSave:
			Ask(Frame, Line::Overwrites, Doing::Saves);
			break;
		case Doing::Saves:
			if (Sequence.Steps()[3] == 0)
			{
				const bool bDone = Saved.Save(Chosen);
				bAnswered = bAnswered || bDone;
				Done(bDone, Doing::Cannot);
			}
			else if (Told(Frame, Line::Saved))
			{
				Sequence.SetStep(2, Doing::Nothing);
			}
			break;
		case Doing::AsksLoad:
			Ask(Frame, bFromTitle ? Line::Loads : Line::LosesProgress, Doing::Loads);
			break;
		case Doing::Loads:
			if (Sequence.Steps()[3] == 0)
			{
				bAnswered = Saved.Load(Chosen);
				Done(bAnswered, Doing::IsBroken);
			}
			else if (Told(Frame, Line::Loaded))
			{
				if (FStageMusic* Music = Frame.Objects.Music())
				{
					Music->Silence();
				}
				Close();
			}
			break;
		case Doing::GoesOn:
			// The title's own confirming was the question.
			bAnswered = Saved.GoOnWith(LatestAt(Chosen));
			if (!bAnswered)
			{
				Sequence.SetStep(2, Doing::IsBroken);
				break;
			}
			if (FStageMusic* Music = Frame.Objects.Music())
			{
				Music->Silence();
			}
			Close();
			break;
		case Doing::AsksDelete:
			Ask(Frame, Line::Deletes, Doing::Deletes, true);
			break;
		case Doing::Deletes:
			if (Sequence.Steps()[3] == 0)
			{
				Done(Saved.Delete(Chosen), Doing::Cannot);
			}
			else if (Told(Frame, Line::Deleted))
			{
				Sequence.SetStep(2, Doing::Nothing);
			}
			break;
		case Doing::AsksBegin:
			Ask(Frame, Line::Begins, Doing::Begins);
			break;
		case Doing::Begins:
			if (Told(Frame, Line::Begun))
			{
				bAnswered = true;
				Close();
			}
			break;
		case Doing::Cannot:
		case Doing::IsBroken:
			if (Told(Frame, Sequence.Steps()[2] == Doing::Cannot ? Line::Unable : Line::Broken, false))
			{
				Sequence.SetStep(2, Doing::Nothing);
			}
			break;
		default:
			break;
		}
	}

	void FSavesScreen::Done(bool bDone, uint16 Otherwise)
	{
		++ReadCount;
		Listed = std::max(Listed, PlacesNow());
		if (bDone)
		{
			Sequence.SetStep(3, 1);
		}
		else
		{
			Sequence.SetStep(2, Otherwise);
		}
	}

	void FSavesScreen::Ask(FScreenFrame& Frame, int32 Message, uint16 Then, bool bNoFirst)
	{
		FQuestionDialog& Question = Frame.Screens.Question;
		if (Sequence.OnEntry(2, true))
		{
			Question.Ask(Message, bNoFirst);
			Question.GiveNumber(Chosen + 1);
		}
		else if (Question.Closed())
		{
			Sequence.SetStep(2, Question.Answer() == FQuestionDialog::EAnswer::Yes ? Then : Doing::Nothing);
		}
	}

	bool FSavesScreen::Told(FScreenFrame& Frame, int32 Message, bool bNumbered)
	{
		FMessageDialog& Dialog = Frame.Screens.Message;
		if (Sequence.OnEntry(3, true))
		{
			Dialog.ShowFor(Message, ToldFor);
			if (bNumbered)
			{
				Dialog.GiveNumber(Chosen + 1);
			}
			return false;
		}
		return Dialog.Gone();
	}

	void FSavesScreen::WhileClosing(FScreenFrame&) { Sequence.SetStep(0, ScreenStep::Closed); }
}

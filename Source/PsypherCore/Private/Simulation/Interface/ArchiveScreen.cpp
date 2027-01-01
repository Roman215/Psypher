#include "Simulation/Interface/ArchiveScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Story/StoryArchive.h"
#include "Sound/StageMusic.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The frames the dark takes over the attic, over the pause menu, and over the archive itself. */
		constexpr int32 DarkensAttic = 10, DarkensMenu = 30, Fades = 30;
		/** How a scene may be played, each with its help; and the question, out of the attic and out of a round. */
		constexpr FChoiceDialog::FLine OneScene{0x467, 0x46A}, ToTheEnd{0x468, 0x46B}, NotAtAll{0x469, 0x46C};
		constexpr int32 AsksInAttic = 0x465, AsksInRound = 0x466;
		/** The frames after its last move in which another counts as held on. */
		constexpr int32 HeldOn = 10;
	}

	FArchiveScreen::FArchiveScreen(FStoryArchive& InStory, EFrom InFrom, bool bInBack)
		: Table(InStory), From(InFrom), bBack(bInBack)
	{
		Open();
	}

	void FArchiveScreen::WhileOpening(FScreenFrame& Frame)
	{
		FScreenFade& Fade = Frame.Screens.Fade;
		if (!bBack)
		{
			if (Sequence.OnEntry(0, true))
			{
				Fade.Begin(FScreenFade::EWay::Out, From == EFrom::Attic ? DarkensAttic : DarkensMenu);
				return;
			}
			if (!Fade.Over(FScreenFade::EWay::Out))
			{
				return;
			}
		}
		else if (From == EFrom::Attic && !Fade.Over(FScreenFade::EWay::In))
		{
			return;
		}
		bShown = true;
		Sequence.SetStep(0, ScreenStep::Running);
	}

	void FArchiveScreen::WhileRunning(FScreenFrame& Frame)
	{
		FScreenFade& Fade = Frame.Screens.Fade;
		FQuestionDialog& Question = Frame.Screens.Question;
		const bool bEnters = Sequence.OnEntry(1, true);
		switch (Sequence.Steps()[1])
		{
		case Comes:
			if (bEnters)
			{
				Fade.Begin(FScreenFade::EWay::In, Fades);
			}
			else if (Fade.Over(FScreenFade::EWay::In))
			{
				Sequence.SetStep(1, Chooses);
			}
			break;
		case Goes:
			if (bEnters)
			{
				Fade.Begin(FScreenFade::EWay::Out, Fades);
			}
			else if (Fade.Over(FScreenFade::EWay::Out))
			{
				bShown = false;
				Sequence.SetStep(0, ScreenStep::Closing);
			}
			break;
		case Chooses:
			Choose(Frame);
			break;
		case AsksHow:
			if (bEnters)
			{
				Choice = std::make_unique<FChoiceDialog>(std::vector{OneScene, ToTheEnd, NotAtAll}, true, Frame.Screens.InterfaceAnimations());
			}
			else if (Choice->Closed())
			{
				const std::optional<std::size_t> Answer = Choice->Answer();
				Choice.reset();
				Table.bToEnd = Answer == 1u;
				Sequence.SetStep(1, Answer && *Answer < 2 ? AsksWhether : Chooses);
				Sequence.StopRepeating = true;
			}
			break;
		case AsksWhether:
			if (bEnters)
			{
				Question.Ask(From == EFrom::Attic ? AsksInAttic : AsksInRound, true);
			}
			else if (Question.Closed())
			{
				Sequence.SetStep(1, Question.Answer() == FQuestionDialog::EAnswer::Yes ? Decides : Chooses);
			}
			break;
		case Decides:
			if (Table.Chosen()->Part == FStoryArchive::StaffRoll)
			{
				Sequence.SetStep(0, StaffRollGoes);
				break;
			}
			Table.bAsked = true;
			Sequence.SetStep(1, Goes);
			break;
		default:
			break;
		}
		if (HeldFor != 0 && --HeldFor == 0)
		{
			HeldMoves = 0;
		}
		Table.Slide();
	}

	template <typename FMove>
	void FArchiveScreen::Move(FScreenFrame& Frame, int32 Times, FMove&& Moves)
	{
		bool bMoved = false;
		for (int32 Made = 0; Made < Times; ++Made)
		{
			bMoved = Moves();
		}
		if (bMoved)
		{
			Frame.PlaySound(MenuSound::Cursor);
			++HeldMoves;
			HeldFor = HeldOn;
		}
	}

	void FArchiveScreen::Choose(FScreenFrame& Frame)
	{
		using enum ELogicalInput;
		/** After so many moves held, a row more at once; and the most more. */
		constexpr int32 MovesARow = 5, MostMore = 3;
		const int32 Rows = 1 + std::min(HeldMoves / MovesARow, MostMore);
		const FArchiveCell* Cell = Table.Chosen();
		if (Frame.Pressed(MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Sequence.SetStep(1, Goes);
		}
		else if (Frame.Pressed(MenuConfirm) && Cell != nullptr && Table.IsOpen(*Cell))
		{
			Frame.PlaySound(MenuSound::Decided);
			Sequence.SetStep(1, AsksHow);
			// The dialog comes a frame later, lest the press that asks for it answers it as well.
			Sequence.StopRepeating = true;
		}
		else if (Frame.Repeated(MenuLeft)) { Move(Frame, 1, [this] { return Table.GoAcross(-1); }); }
		else if (Frame.Repeated(MenuRight)) { Move(Frame, 1, [this] { return Table.GoAcross(1); }); }
		else if (Frame.Repeated(MenuUp)) { Move(Frame, Rows, [this] { return Table.GoUp(); }); }
		else if (Frame.Repeated(MenuDown)) { Move(Frame, Rows, [this] { return Table.GoDown(); }); }
		else if (Frame.Pressed(MenuSquare) && Table.HasBothOrders())
		{
			Frame.PlaySound(MenuSound::ChangesPlaces);
			Table.ChangeOrder();
		}
	}

	void FArchiveScreen::WhileClosing(FScreenFrame& Frame)
	{
		FScreenFade& Fade = Frame.Screens.Fade;
		if (Table.bAsked)
		{
			// The dark stays for the scene, and the cursor where it is.
			Sequence.SetStep(0, ScreenStep::Closed);
		}
		else if (Sequence.OnEntry(0, true))
		{
			Fade.Begin(FScreenFade::EWay::In, Fades);
		}
		else if (Fade.Over(FScreenFade::EWay::In))
		{
			Table.PutBack();
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FArchiveScreen::InStep(FScreenFrame& Frame, uint16 Step)
	{
		if (Step != StaffRollGoes)
		{
			return;
		}
		FStageMusic* Music = Frame.Objects.Music();
		if (Sequence.OnEntry(0, true))
		{
			bRolled = false;
			if (Music != nullptr)
			{
				Music->Silence();
			}
		}
		else if (bRolled)
		{
			if (Music != nullptr)
			{
				Music->Resume(Frame.Objects.MusicBattle());
			}
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FArchiveScreen::Carry(FScreenFrame& Frame)
	{
		if (Choice != nullptr)
		{
			Choice->Logic(Frame);
		}
	}

	void FArchiveScreen::FinishPictures()
	{
		FInterfaceScreen::FinishPictures();
		if (Choice != nullptr)
		{
			Choice->Finish();
		}
	}
}

#include "Simulation/Interface/TitleScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/SavesScreen.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Story/GameSave.h"
#include "Sound/StageMusic.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** Its own steps: the picture, the menu, the saves' screen over it to load a game or to choose a cleared one, the
		 * options over it, and left alone; that screen with the games to go on with. */
		constexpr uint16 Picture = 5, Choosing = 6, Loads = 7, SetsOptions = 8, Begins = 9, Leaves = 10, GoesOn = 11;
		/** The picture's: it comes, it stands, it goes dark before the menu. */
		constexpr uint16 Coming = 0, Standing = 1, Darkening = 2;
		/** The menu's: made, resting, an item taken. */
		constexpr uint16 Makes = 0, Rests = 1, Took = 2;
		/** The saves' screen, gone with a game. */
		constexpr uint16 Gone = 1;

		constexpr int32 DarkensIn = 30, LeavesIn = 60, SavesGoIn = 15;
		/** A button pressed before the picture. */
		constexpr int32 Begun = 327;

		bool AnyPressed(const FLogicalInputs& Inputs)
		{
			for (std::size_t Input = 0; Input < FLogicalInputs::Count; ++Input)
			{
				if (Inputs.Pressed(static_cast<ELogicalInput>(Input)))
				{
					return true;
				}
			}
			return false;
		}
	}

	FTitleScreen::FTitleScreen(ISavePlaces& InPlaces, const FSpriteAnimationSet* Sprites) : Places(InPlaces)
	{
		SetAnimations(Sprites);
		ItemPicture.SetAnimations(Sprites);
		Open();
	}

	void FTitleScreen::WhileOpening(FScreenFrame&) { Sequence.SetStep(0, Picture); }

	void FTitleScreen::InStep(FScreenFrame& Frame, uint16 Step)
	{
		switch (Step)
		{
		case Picture: Come(Frame); break;
		case Choosing: Choose(Frame); break;
		case Loads:
		case GoesOn:
		case Begins: AskSaves(Frame); break;
		case SetsOptions: AskOptions(Frame); break;
		case Leaves: Leave(Frame); break;
		default: break;
		}
	}

	void FTitleScreen::Come(FScreenFrame& Frame)
	{
		FStageMusic* Music = Frame.Objects.Music();
		switch (Sequence.Steps()[1])
		{
		case Coming:
			if (Sequence.OnEntry(1, true))
			{
				Panel.Change(Comes);
				if (Music != nullptr)
				{
					Music->BeginTitle(false);
				}
			}
			else if (Panel.TurnedBack())
			{
				Sequence.SetStep(1, Standing);
			}
			else if (Frame.Pressed(ELogicalInput::MenuConfirm) || Frame.Pressed(ELogicalInput::MenuCancel)
				|| Frame.Pressed(ELogicalInput::Pause))
			{
				// The picture stands at once, with the music that goes with it: the same press does not go on from there.
				if (Music != nullptr)
				{
					Music->BeginTitle(true);
				}
				Frame.Inputs.SuppressAll();
				Sequence.SetStep(1, Standing);
			}
			break;
		case Standing:
			Panel.Change(Stands);
			if (AnyPressed(Frame.Inputs))
			{
				Frame.PlaySound(Begun);
				Sequence.SetStep(1, Darkening);
			}
			else if (Music != nullptr ? Music->TitlePlayedOut() : static_cast<uint32>(LeftAlone) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(0, Leaves);
			}
			break;
		case Darkening:
			if (Sequence.OnEntry(1, true))
			{
				Frame.Screens.Fade.Begin(FScreenFade::EWay::Out, DarkensIn);
			}
			else if (Frame.Screens.Fade.Over(FScreenFade::EWay::Out))
			{
				Frame.Screens.Fade = {};
				Sequence.SetStep(0, Choosing);
			}
			break;
		default:
			break;
		}
	}

	void FTitleScreen::Play(bool bInTaken)
	{
		bTaken = bInTaken;
		++PlayCount;
	}

	void FTitleScreen::MakeMenu()
	{
		const bool bBack = !Menu.empty();
		Menu = {ETitleItem::NewGame, ETitleItem::Load, ETitleItem::Classic, ETitleItem::Options, ETitleItem::Exit};
		if (Places.HasCleared())
		{
			Menu.insert(Menu.begin() + 1, ETitleItem::NewFromCleared);
		}
		if (!Places.Latest().empty())
		{
			Menu.insert(Menu.begin(), ETitleItem::Continue);
		}
		// It stands at its top, where a game is gone on with if there is one; back from the saves on what opened them.
		const auto Before = std::ranges::find(Menu, Opened);
		Chosen = bBack && Before != Menu.end() ? static_cast<std::size_t>(Before - Menu.begin()) : 0;
	}

	void FTitleScreen::Choose(FScreenFrame& Frame)
	{
		switch (Sequence.Steps()[1])
		{
		case Makes:
			Panel.Change(Behind);
			LogoShown = Logo;
			MakeMenu();
			Sequence.SetStep(1, Rests);
			break;
		case Rests:
			if (Sequence.OnEntry(1, true))
			{
				Untouched = LeftAlone;
				Frame.PlaySound(MenuSound::Cursor);
				Play(false);
			}
			if (Frame.Pressed(ELogicalInput::MenuConfirm))
			{
				Sequence.SetStep(1, Took);
				break;
			}
			if (Frame.Repeated(ELogicalInput::MenuUp) || Frame.Repeated(ELogicalInput::MenuDown))
			{
				Untouched = LeftAlone;
				const bool bUp = Frame.Repeated(ELogicalInput::MenuUp);
				if (bUp ? 0 < Chosen : Chosen + 1 < Menu.size())
				{
					Chosen = bUp ? Chosen - 1 : Chosen + 1;
					Frame.PlaySound(MenuSound::Cursor);
					Play(false);
				}
			}
			if (--Untouched <= 0)
			{
				Sequence.SetStep(0, Leaves);
			}
			break;
		case Took:
			if (Sequence.OnEntry(1, true))
			{
				Frame.PlaySound(MenuSound::Decided);
				Play(true);
				ItemPicture.Restart(FirstItem + Taken * OfEachStage + WithAll, 1.0f);
				LogoShown = LogoGoes;
			}
			else if (ItemPicture.TurnedBack())
			{
				Opened = Menu[Chosen];
				switch (Opened)
				{
				case ETitleItem::Continue: Sequence.SetStep(0, GoesOn); break;
				case ETitleItem::Load: Sequence.SetStep(0, Loads); break;
				case ETitleItem::NewFromCleared: Sequence.SetStep(0, Begins); break;
				case ETitleItem::Options: Sequence.SetStep(0, SetsOptions); break;
				default: End(Menu[Chosen]); break;
				}
			}
			break;
		default:
			break;
		}
	}

	void FTitleScreen::AskSaves(FScreenFrame& Frame)
	{
		std::unique_ptr<FSavesScreen>& Saves = Frame.Screens.Saves;
		using EKind = FSavesScreen::EKind;
		const EKind Kind = Opened == ETitleItem::Continue ? EKind::Latest : Opened == ETitleItem::Load ? EKind::Load : EKind::Cleared;
		if (Sequence.Steps()[1] == Gone)
		{
			if (Frame.Screens.Fade.Over(FScreenFade::EWay::Out))
			{
				End(Opened);
			}
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			Saves = std::make_unique<FSavesScreen>(Kind, true, Places);
			Saves->Open();
			return;
		}
		if (!Saves->Closed())
		{
			return;
		}
		const bool bAnswered = Saves->Answered();
		Cleared = bAnswered && Kind == EKind::Cleared ? Saves->Choice() : -1;
		Saves.reset();
		if (bAnswered)
		{
			Frame.Screens.Fade.Begin(FScreenFade::EWay::Out, SavesGoIn);
			Sequence.SetStep(1, Gone);
		}
		else
		{
			Sequence.SetStep(0, Choosing);
		}
	}

	void FTitleScreen::AskOptions(FScreenFrame& Frame)
	{
		FSimpleMenu& Menus = Frame.Screens.OptionsMenu;
		if (Sequence.OnEntry(0, true))
		{
			Menus.Open();
		}
		else if (Menus.Closed())
		{
			// The menu stands again on its item, with what the games brought in meanwhile add to it.
			LogoShown = Logo;
			MakeMenu();
			Sequence.SetStep(0, Choosing);
			Sequence.SetStep(1, Rests);
		}
	}

	void FTitleScreen::Leave(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			if (FStageMusic* Music = Frame.Objects.Music())
			{
				Music->EndTitle();
			}
			Frame.Screens.Fade.Begin(FScreenFade::EWay::Out, LeavesIn);
		}
		else if (Frame.Screens.Fade.Over(FScreenFade::EWay::Out))
		{
			End(std::nullopt);
		}
	}

	void FTitleScreen::End(std::optional<ETitleItem> Item)
	{
		Answered = Item;
		bOver = true;
		Close();
	}

	void FTitleScreen::WhileClosing(FScreenFrame&) { Sequence.SetStep(0, ScreenStep::Closed); }

	void FTitleScreen::Carry(FScreenFrame& Frame)
	{
		if (FStageMusic* Music = Frame.Objects.Music())
		{
			Music->StepTitle();
		}
	}

	void FTitleScreen::FinishPictures()
	{
		Panel.Step();
		ItemPicture.Step();
	}
}

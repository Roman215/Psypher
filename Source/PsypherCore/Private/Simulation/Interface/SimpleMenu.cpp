#include "Simulation/Interface/SimpleMenu.h"

#include "Simulation/Interface/GameUpdates.h"
#include "Simulation/Interface/GameWindow.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Interface/UpdateList.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/LogicalInputs.h"
#include "Sound/StageMusic.h"
#include "Text/PortLines.h"

#include <algorithm>
#include <array>
#include <vector>

namespace Psypher
{
	namespace
	{
		/** The stage manager's mode past the five books'. */
		constexpr int32 LastMode = 5;

		/** A menu's lines: how many items it has, the first's and its help (each item's after the one before), its title's. */
		struct FMenuLines
		{
			int32 Count, Items, Help, Title;
		};
		constexpr FMenuLines KindLines[] = {{2, 0x61, 0x63, 0x27A}, {2, 0x69, 0x6B, 0x27B}, {4, 0x210, 0x214, 0x27C},
			{4, 0x6D, 0x71, 0x27D}, {4, 0x210, 0x214, 0x27C}};
		constexpr FMenuLines LastModeRetry = {2, 0x65, 0x67, 0x27A};
		/** The last mode's system menu saves nothing: it begins with the second item. */
		constexpr FMenuLines LastModeSystem = {3, 0x6E, 0x72, 0x27D};

		/** The questions: the stage again, the one before (in the last mode its own), the world map, the base; the attic, the
		 * title. */
		namespace Asks
		{
			constexpr int32 StageAgain = 0x79, StageBefore = 0x7A, LastModeBefore = 0x7B, WorldMap = 0x7C, Base = 0x7D, Attic = 0x80,
				Title = 0x81;
		}

		/** The options' items, and the system's. */
		namespace Item
		{
			constexpr uint16 Settings = 0, Buttons = 1, Display = 2, Window = 4, Controls = 5, Enhancements = 6, Balance = 7,
				Trophies = 8, SavedGames = 9, Mods = 10, Updates = 11;
			constexpr uint16 Save = 0, Load = 1, Title = 2;
		}

		/** The title's line and its help, after the attic's options. */
		constexpr int32 TitleLine = 0x6F, TitleHelp = 0x73;

		/** The frames the screen darkens over before the saved games. */
		constexpr int32 DarkensIn = 5;

		const FMenuLines& LinesOf(FSimpleMenu::EKind Kind) { return KindLines[static_cast<std::size_t>(Kind)]; }

		bool HasOptions(FSimpleMenu::EKind Kind) { return Kind == FSimpleMenu::EKind::Options || Kind == FSimpleMenu::EKind::Attic; }

		/** The rows a menu is made with. */
		int32 MostRows(FSimpleMenu::EKind Kind)
		{
			return HasOptions(Kind) ? static_cast<int32>(FSimpleMenu::MostItems) : LinesOf(Kind).Count;
		}
	}

	FSimpleMenu::FSimpleMenu(EKind InKind) : FMenuScreen(MostRows(InKind), LinesOf(InKind).Title), Which(InKind) {}

	void FSimpleMenu::OpenFor(int32& InAnswer)
	{
		Answer = &InAnswer;
		Open();
	}

	void FSimpleMenu::SetUp(const FScreenFrame& Frame)
	{
		const bool bLastMode = Frame.Objects.Settings.StageMode == LastMode;
		const bool bSystem = Which == EKind::System && bLastMode;
		const FMenuLines& Lines = bSystem ? LastModeSystem : Which == EKind::Retry && bLastMode ? LastModeRetry : LinesOf(Which);
		// The port's own after the game's: the trophies where the player's copy has them, all of the saved games, the mods and the updates on the title.
		std::vector<int32> PortItems;
		if (HasOptions(Which))
		{
			PortItems = {PortLine::Window, PortLine::Controls, PortLine::Enhancements, PortLine::Balance};
			for (std::size_t Place = 0; Place < Ways.size(); ++Place)
			{
				Ways[Place] = static_cast<uint16>(Place);
			}
			const auto Offer = [&](bool bOffered, int32 Line, uint16 Way)
			{
				if (bOffered && Frame.Screens.Places != nullptr)
				{
					Ways[static_cast<std::size_t>(Lines.Count) + PortItems.size()] = Way;
					PortItems.push_back(Line);
				}
			};
			Offer(0 < Frame.Screens.TrophyCount, PortLine::Trophies, Item::Trophies);
			Offer(Frame.Screens.Title != nullptr, PortLine::SavedGames, Item::SavedGames);
			Offer(Frame.Screens.Title != nullptr && Frame.Screens.Mods != nullptr, PortLine::Mods, Item::Mods);
			if (const IGameUpdates* const Updates = Frame.Screens.Updates; Updates != nullptr && Updates->MayAsk())
			{
				Offer(Frame.Screens.Title != nullptr, FUpdateList::NameOf(*Updates), Item::Updates);
			}
		}
		const int32 OfPort = static_cast<int32>(PortItems.size());
		LayOutFor(Lines.Count + OfPort + (Which == EKind::Attic ? 1 : 0));
		FirstItem = bSystem ? 1 : 0;
		// The retry offers the stage before only where there is one, but always in the last mode.
		Filled = Which == EKind::Retry && !Frame.Objects.bStageBefore && !bLastMode ? 1 : Rows();
		for (int32 Index = 0; Index < Rows(); ++Index)
		{
			Write(Index, Index < Filled ? Lines.Items + Index : -1);
			Helps[static_cast<std::size_t>(Index)] = Index < Filled ? Lines.Help + Index : -1;
		}
		for (int32 Own = 0; Own < OfPort; ++Own)
		{
			const int32 Line = PortItems[static_cast<std::size_t>(Own)];
			Write(Lines.Count + Own, Line);
			const bool bAdds = Line == PortLine::Mods && Frame.Screens.Window != nullptr && Frame.Screens.Window->Files() != nullptr;
			Helps[static_cast<std::size_t>(Lines.Count + Own)] = bAdds ? static_cast<int32>(PortLine::AddModsHelp) : Line + 1;
		}
		if (Which == EKind::Attic)
		{
			Write(Rows() - 1, TitleLine);
			Helps[static_cast<std::size_t>(Rows() - 1)] = TitleHelp;
		}
	}

	void FSimpleMenu::Choose(int32 Index)
	{
		// The list goes round from either end.
		Cursor = (Index % Filled + Filled) % Filled;
	}

	void FSimpleMenu::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Frame.Inputs.Suppress(ELogicalInput::Pause);
		}
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			Frame.PlaySound(MenuSound::Decided);
			Sequence.SetStep(0, static_cast<uint16>(FirstWay + Cursor));
		}
		else if (Frame.Repeated(ELogicalInput::MenuUp))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Choose(Cursor - 1);
		}
		else if (Frame.Repeated(ELogicalInput::MenuDown))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Choose(Cursor + 1);
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel) || Frame.Pressed(ELogicalInput::Pause))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Frame.Inputs.Suppress(ELogicalInput::Pause);
			Sequence.SetStep(0, ScreenStep::Closing);
		}
	}

	void FSimpleMenu::GoBack()
	{
		bHidden = false;
		Sequence.SetStep(0, ScreenStep::Running);
	}

	void FSimpleMenu::Ask(FScreenFrame& Frame, int32 Message, EAnswer Given, bool bNoFirst)
	{
		FQuestionDialog& Question = Frame.Screens.Question;
		if (Sequence.OnEntry(1, true))
		{
			Question.Ask(Message, bNoFirst);
			bHidden = true;
			return;
		}
		if (!Question.Closed())
		{
			return;
		}
		if (Question.Answer() != FQuestionDialog::EAnswer::Yes)
		{
			GoBack();
			return;
		}
		if (FStageMusic* Music = Given == ToTitle ? Frame.Objects.Music() : nullptr)
		{
			Music->Silence();
		}
		if (Answer != nullptr)
		{
			*Answer = Given;
		}
		Close();
	}

	void FSimpleMenu::OptionsWay(FScreenFrame& Frame, uint16 Place)
	{
		FStageScreens& Screens = Frame.Screens;
		if (Sequence.OnEntry(0, true))
		{
			switch (Ways[Place])
			{
			case Item::Settings:
				Screens.OpenSettings(Which == EKind::Attic ? FSettingsScreen::EKind::Attic : FSettingsScreen::EKind::Game);
				break;
			case Item::Buttons: Screens.OpenButtons(); break;
			case Item::Display: Screens.OpenSettings(FSettingsScreen::EKind::Display); break;
			case Item::Window: Screens.OpenWindowSettings(); break;
			case Item::Controls: Screens.OpenPortOptions(FPortOptionsScreen::EKind::Controls); break;
			case Item::Enhancements: Screens.OpenPortOptions(FPortOptionsScreen::EKind::Enhancements); break;
			case Item::Balance: Screens.OpenPortOptions(FPortOptionsScreen::EKind::Balance); break;
			case Item::Trophies: Screens.OpenTrophies(); break;
			case Item::SavedGames: Screens.OpenSavedGames(); break;
			case Item::Mods: Screens.OpenMods(); break;
			case Item::Updates: Screens.OpenUpdates(); break;
			default: Screens.OpenManual(); break;
			}
			bHidden = true;
			return;
		}
		if (!Screens.OptionsUp())
		{
			if (Ways[Place] == Item::Updates)
			{
				// One may have been found there.
				const int32 Line = FUpdateList::NameOf(*Screens.Updates);
				Write(Place, Line);
				Helps[Place] = Line + 1;
			}
			GoBack();
		}
	}

	void FSimpleMenu::SavesWay(FScreenFrame& Frame, bool bLoads)
	{
		FStageScreens& Screens = Frame.Screens;
		if (Screens.Places == nullptr)
		{
			GoBack();
			return;
		}
		if (Sequence.Steps()[1] == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				Screens.Fade.Begin(FScreenFade::EWay::Out, DarkensIn);
			}
			if (Screens.Fade.Over(FScreenFade::EWay::Out))
			{
				Sequence.NextStep(1);
			}
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			bHidden = true;
			Screens.Saves = std::make_unique<FSavesScreen>(bLoads ? FSavesScreen::EKind::Load : FSavesScreen::EKind::Save, false,
				*Screens.Places);
			Screens.Saves->Open();
			return;
		}
		if (!Screens.Saves->Closed())
		{
			return;
		}
		if (bLoads && Screens.Saves->Answered() && Answer != nullptr)
		{
			*Answer = LoadedGame;
		}
		Screens.Saves.reset();
		Close();
	}

	void FSimpleMenu::InStep(FScreenFrame& Frame, uint16 Step)
	{
		if (Step < FirstWay)
		{
			return;
		}
		const uint16 Way = static_cast<uint16>(Step - FirstWay);
		const bool bFirst = Way == 0;
		switch (Which)
		{
		case EKind::Retry:
			if (bFirst)
			{
				Ask(Frame, Asks::StageAgain, StageAgain);
			}
			else
			{
				Ask(Frame, Frame.Objects.Settings.StageMode == LastMode ? Asks::LastModeBefore : Asks::StageBefore, StageBefore);
			}
			break;
		case EKind::Home:
			Ask(Frame, bFirst ? Asks::WorldMap : Asks::Base, bFirst ? WorldMap : Base);
			break;
		case EKind::Options:
			OptionsWay(Frame, Way);
			break;
		case EKind::Attic:
			if (Way == Rows() - 1)
			{
				Ask(Frame, Asks::Title, ToTitle, true);
			}
			else
			{
				OptionsWay(Frame, Way);
			}
			break;
		case EKind::System:
			switch (Way + FirstItem)
			{
			case Item::Save:
			case Item::Load: SavesWay(Frame, Way + FirstItem == Item::Load); break;
			case Item::Title: Ask(Frame, Asks::Title, ToTitle, true); break;
			default: Ask(Frame, Asks::Attic, ToAttic, true); break;
			}
			break;
		}
	}
}

#include "Simulation/Interface/SavedGamesScreen.h"

#include "Simulation/Interface/GameWindow.h"
#include "Simulation/Interface/SavesScreen.h"
#include "Simulation/Interface/StageScreens.h"
#include "Text/PortLines.h"

#include <algorithm>
#include <utility>

namespace Psypher
{
	namespace
	{
		constexpr int32 ListRows = 7;

		/** Its steps as it runs. */
		enum : uint16 { Choosing, Looks, AsksToBring, Copies, AsksToGoBack, Tells, Picks, Puts };
	}

	FSavedGamesScreen::FSavedGamesScreen() : FListScreen(ListRows, PortLine::SavedGames) {}

	void FSavedGamesScreen::SetUp(const FScreenFrame& Frame)
	{
		Files = Frame.Screens.Window != nullptr ? Frame.Screens.Window->Files() : nullptr;
		Backups = Frame.Screens.Places->Backups();
		List(FirstBackup() + static_cast<int32>(Backups.size()));
	}

	int32 FSavedGamesScreen::LineOf(int32 Place) const
	{
		return FirstBackup() <= Place ? DateLine::Of(Backups[static_cast<std::size_t>(Place - FirstBackup())])
			: Place == Import ? (Files != nullptr ? PortLine::PickGames : PortLine::ConsoleGames) : Place == BackUp ? PortLine::BackUp : PortLine::PackUp;
	}

	int32 FSavedGamesScreen::Help() const
	{
		return FirstBackup() <= Choice() ? PortLine::BackupHelp
			: Choice() == Import ? (Files != nullptr ? PortLine::PickGamesHelp : PortLine::ConsoleGamesHelp) : Choice() == BackUp ? PortLine::BackUpHelp : PortLine::PackUpHelp;
	}

	void FSavedGamesScreen::Take()
	{
		Sequence.SetStep(1, FirstBackup() <= Choice() ? AsksToGoBack : Choice() == Import ? (Files != nullptr ? Picks : Looks) : Choice() == BackUp ? Copies : Puts);
	}

	void FSavedGamesScreen::Tell(FScreenFrame& Frame, int32 Line, std::array<int32, 2> Figures)
	{
		Frame.Screens.Message.Show(Line, 0, Figures);
		Frame.Screens.Message.GiveNumber(Figures[0]);
		Sequence.SetStep(1, Tells);
	}

	void FSavedGamesScreen::Look(FScreenFrame& Frame, const FConsoleGames& Games)
	{
		switch (Games.Found)
		{
		case FConsoleGames::EFound::New:
			Frame.Screens.Question.Ask(PortLine::AsksToBring);
			Frame.Screens.Question.GiveNumber(Games.New);
			Sequence.SetStep(1, AsksToBring);
			break;
		case FConsoleGames::EFound::Known: Tell(Frame, PortLine::KnownConsoleGames); break;
		case FConsoleGames::EFound::Locked: Tell(Frame, PortLine::LockedConsoleGames); break;
		case FConsoleGames::EFound::Backup:
			Tell(Frame, PortLine::PickedBackup);
			Renew(Frame);
			break;
		default: Tell(Frame, Files != nullptr ? PortLine::NoGamesPicked : PortLine::NoConsoleGames); break;
		}
	}

	void FSavedGamesScreen::TellBackUp(FScreenFrame& Frame, EBackedUp Made)
	{
		Tell(Frame, Made == EBackedUp::Done ? PortLine::BackedUp : Made == EBackedUp::Nothing ? PortLine::NothingToBackUp : PortLine::BackupFailed);
		Renew(Frame);
	}

	bool FSavedGamesScreen::Agreed(FScreenFrame& Frame)
	{
		const FQuestionDialog& Question = Frame.Screens.Question;
		if (!Question.Closed()) { return false; }
		if (Question.Answer() == FQuestionDialog::EAnswer::Yes) { return true; }
		Sequence.SetStep(1, Choosing);
		return false;
	}

	void FSavedGamesScreen::Renew(FScreenFrame& Frame)
	{
		const FSaveDate Stood = FirstBackup() <= Choice() ? Backups[static_cast<std::size_t>(Choice() - FirstBackup())] : FSaveDate{};
		Backups = Frame.Screens.Places->Backups();
		const auto Now = std::ranges::find(Backups, Stood);
		Relist(FirstBackup() + static_cast<int32>(Backups.size()), Now != Backups.end() ? FirstBackup() + static_cast<int32>(Now - Backups.begin()) : Choice());
	}

	void FSavedGamesScreen::WhileRunning(FScreenFrame& Frame)
	{
		ISavePlaces& Places = *Frame.Screens.Places;
		switch (Sequence.Steps()[1])
		{
		case Choosing: RunList(Frame); break;
		case Looks: Look(Frame, Places.FindConsoleGames()); break;
		case Picks:
			if (Sequence.OnEntry(1, true)) { Files->Pick(); }
			else if (const auto Picked = Files->TakePicked())
			{
				if (Picked->empty()) { Sequence.SetStep(1, Choosing); }
				else { Look(Frame, Places.LookIn(*Picked)); }
			}
			break;
		case AsksToBring:
			if (Agreed(Frame))
			{
				const FBroughtGames Brought = Places.BringConsoleGames();
				Tell(Frame, Brought.bFailed ? PortLine::ConsoleGamesFailed : Brought.NoPlace != 0 ? PortLine::NoPlaceForConsoleGames
					: PortLine::BroughtConsoleGames, {Brought.Added, Brought.NoPlace});
			}
			break;
		case Copies:
			TellBackUp(Frame, Places.BackUp());
			break;
		case Puts:
			if (Sequence.OnEntry(1, true))
			{
				FPackedGames Packed = Places.PackUp();
				if (Packed.Made == EBackedUp::Done) { Files->Put(Packed.Name, std::move(Packed.Bytes)); }
				else { TellBackUp(Frame, Packed.Made); }
			}
			else if (const std::optional<EPutFile> Put = Files->TakePut())
			{
				if (*Put != EPutFile::Left) { return TellBackUp(Frame, *Put == EPutFile::Done ? EBackedUp::Done : EBackedUp::Failed); }
				Renew(Frame);
				Sequence.SetStep(1, Choosing);
			}
			break;
		case AsksToGoBack:
			if (Sequence.OnEntry(1, true)) { Frame.Screens.Question.Ask(PortLine::AsksToGoBack, true); }
			else if (Agreed(Frame))
			{
				const bool bBack = Places.GoBackTo(Backups[static_cast<std::size_t>(Choice() - FirstBackup())]);
				Tell(Frame, bBack ? PortLine::WentBack : PortLine::GoingBackFailed);
				Renew(Frame);
			}
			break;
		default:
			if (Frame.Screens.Message.Gone()) { Sequence.SetStep(1, Choosing); }
			break;
		}
	}
}

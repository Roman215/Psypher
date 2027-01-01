#include "Games/ClassicChapter.h"

#include "Games/ClassicScenes.h"
#include "Presentation/Classic/ClassicCockpit.h"
#include "Simulation/Objects/Attic.h"

#include <algorithm>

namespace Psypher
{
	using namespace Presentation;
	using namespace Simulation;

	namespace
	{
		/** The script of the endings. */
		constexpr std::string_view EndingsScript = "F6_2.SSB";
		/** After the five battles there is what they have come to. */
		constexpr int32 LastChapter = ClassicWord::Battles + 1;
	}

	int32 FClassicChapter::PlaysWhom() const
	{
		if (!IsLate()) { return Book; }
		const FClassicFlags& Flags = Parts.Game.Flags;
		const int32 Sent = Flags.Word(ClassicWord::FirstSent - 1 + Flags.Word(ClassicWord::Chapter));
		return 0 <= Sent && Sent < FClassicSave::Characters ? Sent : 0;
	}

	TResult<std::string> FClassicChapter::GoOnLate(const FGameFiles& Files)
	{
		FClassicFlags& Flags = Parts.Game.Flags;
		if (World != nullptr) { Flags.PutBack(Parts.Game.KeptFlags); }
		if (Book != AtticBooks::LastBattles) { return std::string(EndingsScript); }
		const int32 Next = Flags.Word(ClassicWord::BattlesWon) + 1;
		if (Next < 1 || LastChapter < Next)
		{
			for (int32 Number = ClassicWord::FirstSent; Number <= ClassicWord::BattlesWon; ++Number) { Flags.SetWord(Number, -1); }
			return StoryScript(Book, 0);
		}
		Flags.SetWord(ClassicWord::Book, Book);
		Flags.SetWord(ClassicWord::Chapter, Next);
		Parts.Game.KeptFlags = Flags;
		return ComeTo(Files, std::string(ZoneBetween), std::nullopt);
	}

	std::optional<bool> FClassicChapter::RunEnd(const FStageCommand& Command, int32 Passes)
	{
		FClassicFlags& Flags = Parts.Game.Flags;
		switch (Command.Code)
		{
		case StageCommands::SetBook:
			// The titles of its scenes go by it too.
			if (const int32 Next = Command.Whole(0) - 1; 0 <= Next && Next < FClassicSave::Books) { Book = Next; }
			return std::nullopt;
		case StageCommands::EndBook: EndBook(Command.Whole(0)); return true;
		case StageCommands::FindText:
			Flags.SetBit(FClassicTexts::BitOf(Command.Whole(0)), true);
			Parts.Trophies.FindText();
			return true;
		case StageCommands::ReadText:
			if (Passes == 0) { OpenText(Command.Whole(0)); }
			return !Texts.has_value();
		case StageCommands::WinStage:
			if (Book == AtticBooks::LastBattles)
			{
				const int32 Won = Flags.Word(ClassicWord::FirstChapter + Book);
				Flags.SetWord(ClassicWord::BattlesWon, Won);
				Parts.Trophies.WinLastBattle(Won, PlaysWhom());
			}
			return std::nullopt;
		case StageCommands::NextFile:
			// Told out of their order the last battles come to no end of their own: she is back in the room.
			if (Book == AtticBooks::LastBattles && Flags.Word(ClassicWord::FirstChapter + Book) == LastChapter && Command.Name(0) == RoomScript)
			{
				Parts.Trophies.EndBook(Book);
			}
			return std::nullopt;
		default: return std::nullopt;
		}
	}

	void FClassicChapter::EndBook(int32 Which)
	{
		Parts.Trophies.EndBook(Which);
		FClassicSave& Game = Parts.Game;
		int32 Told = std::min(Which, AtticBooks::LastBattles) + 1;
		if (0 <= Which && Which < FClassicSave::Characters) { Game.Flags.SetBit(ClassicBit::FirstBookTold + Which, true); }
		Game.Flags.BeginAnew(Book);
		Game.Flags.ForgetMaps(Book);
		Game.KeptFlags.ForgetMaps(Book);
		// The last of all lies there only once nothing of the game is left to be seen.
		const bool bRight = AtticBooks::LastBattles <= Which && (Game.Flags.Bit(ClassicBit::RightOrder) || Game.Flags.TellRightOrder());
		if (bRight && Game.Flags.TellAllSeen() && Game.Flags.HasAllTexts()) 
		{
			Told = FClassicSave::Books;
			Parts.Trophies.FindLastBook();
		}
		Game.BooksTold = std::max(Game.BooksTold, Told);
		if (!IsLate())
		{
			Kept(EWhen::AtHome) = {};
			Kept(EWhen::BeforeBattle) = {};
			Kept(EWhen::Last).At = {};
		}
		LetZoneGo();
	}

	void FClassicChapter::LetZoneGo()
	{
		Signs.reset();
		Map.reset();
		Zone.reset();
		File.clear();
	}

	void FClassicChapter::OpenText(int32 Number)
	{
		Texts.emplace(Parts.Pen, Parts.Game.Flags);
		Texts->Open(FClassicTexts::NameOf(Number));
	}

	void FClassicChapter::CountStep()
	{
		if (!IsLate()) { ++Parts.Game.StepsOf[static_cast<std::size_t>(Book)]; }
		if (Book != AtticBooks::LastBattles) { return; }
		// They are counted from where the battles begin.
		const int32 Steps = Parts.Game.Flags.Word(ClassicWord::BattlesSteps);
		if (Steps != -1) { Parts.Game.Flags.SetWord(ClassicWord::BattlesSteps, Steps + 1); }
	}
}

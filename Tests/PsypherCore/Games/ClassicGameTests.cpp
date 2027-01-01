#include "Games/ClassicGame.h"

#include "Games/Achievements.h"
#include "Games/UpdateCheck.h"
#include "Input/PlayersTyping.h"
#include "Support/ClassicGamePlay.h"
#include "Support/InterfaceTexts.h"
#include "Support/AchievementServer.h"
#include "Support/TestWeb.h"
#include "Text/PortLines.h"

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	using FRoom = Tests::FClassicPlayed;

	constexpr int32 AsksDifficulty = 0x52F, SaysEasy = 0x52B, AsksVoices = 0x822, SaysEnglish = 0x823;

	bool IsHeard(FRoom& Room, int64 Number)
	{
		const FSoundEffects& Effects = Room.Game->StageSound().Manager().Effects();
		return std::ranges::any_of(Effects.PlayingSlots(), [&](uint8 Slot) { return Effects.Slot(Slot).Number == Number; });
	}

	/** Until none of the interface's sounds is under way. */
	void Quieten(FRoom& Room)
	{
		using namespace Presentation;
		REQUIRE(0 <= Room.Until([&]
		{
			return !IsHeard(Room, ClassicSounds::Move) && !IsHeard(Room, ClassicSounds::Take) && !IsHeard(Room, ClassicSounds::Cancel);
		}, 600));
	}
}

TEST_CASE("Alice's room asks the first questions of a new game, and she comes in", "[Games][ClassicGame]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	Room.Enter(true);
	const auto Says = [&](int32 Message) { return [&Room, Message] { return Room.Windows().Line() != nullptr && Room.Windows().Line()->Shown() == Message; }; };
	const auto CanChoose = [&] { return Room.Windows().Choice() != nullptr && Room.Windows().Choice()->IsOpen(); };

	CHECK(Room.Windows().ShowsSign());
	CHECK(0 < Room.Until([&] { return !Room.Windows().ShowsSign(); }));
	REQUIRE(0 <= Room.Until(Says(AsksDifficulty)));
	REQUIRE(0 < Room.Until(CanChoose));
	CHECK(Room.Windows().Choice()->RowCount() == 3);
	CHECK(Room.Windows().Choice()->Chosen() == 1);
	// It cannot be left.
	Room.Press(EPadButton::Circle);
	REQUIRE(CanChoose());
	Room.Press(EPadButton::Up);
	CHECK(Room.Windows().Choice()->Chosen() == 0);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 < Room.Until(Says(SaysEasy)));
	CHECK(Room.Game->Played().Flags.Word(ClassicWord::Difficulty) == 0);
	REQUIRE(0 < Room.Until(Says(AsksVoices)));
	REQUIRE(0 < Room.Until(CanChoose));
	CHECK(Room.Windows().Choice()->RowCount() == 2);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 < Room.Until(Says(SaysEnglish)));
	CHECK(Room.Game->Played().Flags.Bit(ClassicBit::Asked));
	CHECK(Room.Game->Played().Flags.Word(ClassicWord::EnglishVoices) == 1);

	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::ComesIn); }));
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));
	CHECK(600.0f <= Room.Alice()->Place[0]);
	CHECK(10 < Room.Drawn);

	// Her steps are heard.
	constexpr int64 StepOfHers = 0xEB;
	Room.Pad.Hold(EPadButton::Left);
	CHECK(0 < Room.Until([&] { return IsHeard(Room, StepOfHers); }));
	Room.Pad.Hold(EPadButton::Left, false);
	CHECK(0 < Room.Game->Played().Steps);
}

TEST_CASE("The Japanese Classic game asks for the difficulty alone", "[Games][ClassicGame][GameData]")
{
	FRoom Room(EReleaseId::PlayStation4Japan);
	Room.Enter(true);
	const auto Says = [&](int32 Message) { return [&Room, Message] { return Room.Windows().Line() != nullptr && Room.Windows().Line()->Shown() == Message; }; };
	REQUIRE(0 <= Room.Until(Says(AsksDifficulty)));
	REQUIRE(0 < Room.Until([&] { return Room.Windows().Choice() != nullptr && Room.Windows().Choice()->IsOpen(); }));
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 < Room.Until(Says(SaysEasy)));
	CHECK(Room.Until(Says(AsksVoices), 600) == -1);
	CHECK(Room.Game->Played().Flags.Bit(ClassicBit::Asked));
	CHECK(Room.Does(AliceDoes::Free));
}

TEST_CASE("A book is taken from the shelf, read of on its plate, put back, and opened in the chair", "[Games][ClassicGame]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	Room.Game->Played().Flags.SetBit(ClassicBit::Asked, true);
	Room.Game->Played().BooksTold = 2;
	Room.Enter(false);
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));

	// Three books lie there by now, the first of them nearest to the door.
	const auto Shows = [&](int32 Book) { return [&Room, Book] { return Room.Windows().BookPlate() != nullptr && Room.Windows().BookPlate()->Book() == Book; }; };
	Room.Pad.Hold(EPadButton::Right);
	for (int32 Book = 0; Book < 3; ++Book) { REQUIRE(0 < Room.Until(Shows(Book))); }
	Room.Pad.Hold(EPadButton::Right, false);
	REQUIRE(0 <= Room.Until([&] { return Room.Windows().FootLine() != nullptr; }, 60));
	CHECK(Room.Windows().NameShown() != 0);

	Room.Press(EPadButton::Cross);
	REQUIRE(Room.Does(AliceDoes::GoesToBook));
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));
	CHECK(Shows(2)());
	Room.Press(EPadButton::Circle);
	REQUIRE(Room.Does(AliceDoes::PutsBookBack));
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));

	Room.Press(EPadButton::Cross);
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));
	Room.Press(EPadButton::Up);
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Sits); }));
	REQUIRE(0 < Room.Until([&] { return Room.AsksYes(); }));
	CHECK_FALSE(Room.Game->BookOpened());
	Room.Press(EPadButton::Cross);
	REQUIRE(0 < Room.Until([&] { return Room.Game->BookOpened().has_value(); }));
	CHECK(Room.Game->BookOpened() == 2);
}

TEST_CASE("With the cat in her lap Alice sees the story's scenes again", "[Games][ClassicGame]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	FClassicFlags& Flags = Room.Game->Played().Flags;
	Flags.SetBit(ClassicBit::Asked, true);
	// The last of the books has the table's first scene, though it has been told to its end since and begins anew.
	constexpr int32 LastBook = 4;
	Flags.Tell(LastBook, 1, 2);
	Flags.BeginAnew(LastBook);
	Room.Game->Played().KeptFlags = Flags;
	Room.Enter(false);
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));

	// The cat goes about: she follows it until it is within reach.
	REQUIRE(Room.Find("cat") != nullptr);
	const int32 Followed = Room.Until([&]
	{
		const float Off = Room.Find("cat")->Place[0] - Room.Alice()->Place[0];
		Room.Pad.Hold(EPadButton::Right, 8.0f < Off);
		Room.Pad.Hold(EPadButton::Left, Off < -8.0f);
		return std::abs(Off) <= 8.0f;
	});
	REQUIRE(0 <= Followed);
	Room.Pad = {};
	Room.Press(EPadButton::Cross);
	REQUIRE(Room.Does(AliceDoes::GoesToCat));
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));
	Room.Press(EPadButton::Up);
	REQUIRE(0 < Room.Until([&] { return Room.AsksYes(); }));
	Room.Press(EPadButton::Cross);

	const auto Open = [&] { return Room.Windows().Archive() != nullptr && Room.Windows().Archive()->CanChoose(); };
	REQUIRE(0 < Room.Until(Open));
	CHECK(Room.Windows().Archive()->Told() == 0);
	Quieten(Room);
	Room.Press(EPadButton::Right);
	CHECK(IsHeard(Room, Presentation::ClassicSounds::Move));
	for (int32 Book = 1; Book < LastBook; ++Book) { Room.Press(EPadButton::Right); }
	CHECK(Room.Windows().Archive()->Told() != 0);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 < Room.Until([&] { return Room.Windows().Archive()->How() != nullptr && Room.Windows().Archive()->How()->IsOpen(); }));
	CHECK(Room.Windows().Archive()->How()->RowCount() == 3);
	const uint32 Entries = Room.Game->Entries();
	Room.Press(EPadButton::Cross);
	REQUIRE(0 < Room.Until([&] { return Room.Game->Stage().Playing() != nullptr; }));
	CHECK(Room.Game->Entries() == Entries + 1);
	CHECK(Room.Alice() == nullptr);
	CHECK(Room.Windows().Archive() == nullptr);

	// Once it has been told she is back in her chair, and the archive opens again where it was.
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::SeesArchive); }, 30000));
	REQUIRE(0 < Room.Until(Open));
	CHECK_FALSE(Room.Game->Archive().bAsked);
	Room.Press(EPadButton::Circle);
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Sits); }));
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));
	CHECK_FALSE(Room.Find("cat")->bHidden);
}

TEST_CASE("Alice's room is played in both programs", "[Games][ClassicGame]")
{
	const EReleaseId Id = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	FRoom Room(Id);
	Room.Game->Played().Flags.SetBit(ClassicBit::Asked, true);
	Room.Enter(true);
	CHECK(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));
}

namespace
{
	using Presentation::FClassicOptions;
	using Presentation::FClassicPause;
	using Presentation::FClassicTitle;

	using EItem = FClassicTitle::EItem;
	using FItems = std::vector<EItem>;

	/** Alice free to walk in her room, her first questions long answered. */
	void EnterFree(FRoom& Room)
	{
		Room.Game->Played().Flags.SetBit(ClassicBit::Asked, true);
		Room.Enter(false);
		REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));
	}

	const FClassicPause& Pause(FRoom& Room)
	{
		if (Room.Game->Paused() == nullptr) { Room.Press(EPadButton::Options); }
		REQUIRE(Room.Game->Paused() != nullptr);
		REQUIRE(0 <= Room.Until([&] { return Room.Game->Paused()->CanChoose(); }, 200));
		return *Room.Game->Paused();
	}

	void Answer(FRoom& Room, bool bYes)
	{
		const auto Asked = [&Room]() -> const Presentation::FClassicYesNo*
		{
			const FClassicPause* const Pause = Room.Game->Paused();
			if (Pause == nullptr) { return nullptr; }
			return Pause->Saving() != nullptr ? Pause->Saving()->Question() : Pause->Options() != nullptr ? Pause->Options()->Question() : Pause->Question();
		};
		REQUIRE(0 <= Room.Until([&] { return Asked() != nullptr && Asked()->IsOpen() && Asked()->Chosen() == Presentation::FClassicYesNo::EChoice::Yes; }, 200));
		if (!bYes) { Room.Press(EPadButton::Down); }
		Room.Press(EPadButton::Cross);
	}

	/** The pause menu's first place for saved games taken, and the game written there. */
	void SaveFirst(FRoom& Room, bool bOver)
	{
		REQUIRE(Pause(Room).Chosen() == FClassicPause::ERow::Save);
		Room.Press(EPadButton::Cross);
		Answer(Room, true);
		const auto Window = [&Room] { return Room.Game->Paused()->Saving(); };
		REQUIRE(0 <= Room.Until([&] { return Window() != nullptr && Window()->CanChoose(); }, 200));
		Room.Press(EPadButton::Cross);
		if (bOver) { Answer(Room, true); }
		constexpr int32 SaysWritten = 0x7C2;
		REQUIRE(0 < Room.Until([&] { return Window()->Line() != nullptr && Window()->Line()->Shown() == SaysWritten; }, 400));
		Room.Press(EPadButton::Cross);
	}
}

TEST_CASE("Alice turns round and goes where she is steered, whatever she carries", "[Games][ClassicGame]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	Room.Game->Played().BooksTold = 2;
	EnterFree(Room);
	const auto At = [&Room] { return Room.Alice()->Place[0]; };
	const auto Goes = [&](EPadButton Way, int32 Steps)
	{
		Room.Pad = {};
		Room.Pad.Hold(Way);
		const float From = At();
		for (int32 Each = 0; Each < Steps; ++Each) { Room.Step(); }
		REQUIRE(Room.Does(AliceDoes::Free));
		return At() - From;
	};
	// To the books, then to and fro: a turn takes her a moment, no more, and she walks on at her own pace.
	constexpr int32 Walk = 60;
	(void)Goes(EPadButton::Right, 40);
	for (const float Pace : {3.0f, 2.0f})
	{
		for (int32 Each = 0; Each < 3; ++Each)
		{
			CHECK(Goes(EPadButton::Left, Walk) < -Pace * 0.4f * static_cast<float>(Walk));
			CHECK(Pace * 0.4f * static_cast<float>(Walk) < Goes(EPadButton::Right, Walk));
		}
		// Let go in the middle of a turn she stands.
		(void)Goes(EPadButton::Left, 5);
		Room.Pad = {};
		for (int32 Each = 0; Each < 40; ++Each) { Room.Step(); }
		const float Stood = At();
		Room.Step();
		CHECK(At() == Stood);
		if (Pace == 2.0f) { break; }
		// The rest with a book in her arms.
		Room.Pad.Hold(EPadButton::Right);
		REQUIRE(0 <= Room.Until([&] { return Room.Windows().BookPlate() != nullptr; }));
		Room.Pad = {};
		Room.Press(EPadButton::Cross);
		REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));
		REQUIRE(Room.Windows().BookPlate() != nullptr);
	}
}

TEST_CASE("The Classic title leads to a new game, a saved one or back", "[Games][ClassicGame]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	// What plays may be mixed on while something is read: it is told when, and always that it is over.
	int32 Reads = 0;
	bool bReads = false, bByTurns = true;
	Room.Game->WhileReading = [&](bool bBegins)
	{
		bByTurns = bByTurns && bBegins != bReads;
		bReads = bBegins;
		Reads += bBegins ? 1 : 0;
	};
	Room.OpenMenu();
	CHECK(Room.Game->Title()->Shown() == FItems{EItem::NewGame, EItem::Load, EItem::Modes, EItem::Options, EItem::Exit});
	CHECK(Room.Game->Title()->Chosen() == EItem::NewGame);
	CHECK(3 <= Room.Drawn);
	// The menu stops at its ends.
	Room.Press(EPadButton::Up);
	CHECK(Room.Game->Title()->Chosen() == EItem::NewGame);
	for (int32 Each = 0; Each < 5; ++Each) { Room.Press(EPadButton::Down); }
	CHECK(Room.Game->Title()->Chosen() == EItem::Exit);

	// Nothing is saved yet: no place can be taken, and the list is left for the menu, which stands on it.
	(void)Room.ToList(EItem::Load);
	Room.Press(EPadButton::Cross);
	REQUIRE(Room.Game->Loading() != nullptr);
	CHECK(Room.Game->Loading()->Answer() == Presentation::FClassicSavesWindow::EAnswer::None);
	Room.Press(EPadButton::Down);
	CHECK(Room.Game->Loading()->Place() == 1);
	Room.Press(EPadButton::Circle);
	CHECK(Room.Game->Loading() == nullptr);
	REQUIRE(0 <= Room.Until([&] { return Room.Game->Title()->CanChoose(); }, 200));
	CHECK(Room.Game->Title()->Chosen() == EItem::Load);

	Room.Take(EItem::NewGame);
	REQUIRE(0 <= Room.Until([&] { return Room.Game->Title() == nullptr; }, 200));
	CHECK(Room.Windows().ShowsSign());
	CHECK_FALSE(Room.Game->Played().Flags.Bit(ClassicBit::Asked));
	CHECK_FALSE(Room.Game->Played().Flags.Bit(ClassicBit::Cleared));
	CHECK(0 < Room.Until([&] { return Room.Windows().Choice() != nullptr; }));
	CHECK(1 < Reads);
	CHECK(bByTurns);
	CHECK_FALSE(bReads);
	Room.Game->WhileReading = {};

	Room.OpenMenu();
	Room.Take(EItem::Modes);
	CHECK(0 < Room.Until([&] { return Room.Game->LeftFor() == ELeftFor::Refined; }, 200));
	Room.OpenMenu();
	CHECK_FALSE(Room.Game->LeftFor());
	Room.Take(EItem::Exit);
	CHECK(0 < Room.Until([&] { return Room.Game->LeftFor() == ELeftFor::Nowhere; }, 200));
}

TEST_CASE("The options every game shares are set from the Classic title, which another language begins anew", "[Games][ClassicGame][Options]")
{
	using EPage = FClassicOptions::EPage;
	FRoom Room(EReleaseId::PlayStation4Europe);
	Room.OpenMenu();
	Room.Take(EItem::Options);
	const auto Options = [&] { return Room.Game->OptionsOfTitle(); };
	const auto Stands = [&](EPage Page) { return 0 <= Room.Until([&] { return Options() != nullptr && Options()->Shown() == Page && Options()->Choice().IsOpen(); }, 300); };
	REQUIRE(Stands(EPage::First));
	CHECK(0 < Room.Drawn);
	// What belongs to a game that is played is left out.
	CHECK(Options()->Choice().RowCount() == 3);
	Room.Press(EPadButton::Cross);
	const auto Across = [&](std::size_t Row)
	{
		FSprite Box = Options()->Choice().Box(Row);
		std::array<float, 4> Extent{};
		REQUIRE(Box.MeasureBounds(Extent));
		return Extent[2] - Extent[0];
	};
	// The boxes of rows with more beside their words are the short ones from the first.
	REQUIRE(0 <= Room.Until([&] { return Options()->Shown() == EPage::Sound; }, 300));
	std::array<float, 5> Widest{};
	for (int32 Each = 0; Each < 90; ++Each)
	{
		for (std::size_t Row = 0; Row < Widest.size(); ++Row) { Widest[Row] = std::max(Widest[Row], Across(Row)); }
		Room.Step();
	}
	REQUIRE(Stands(EPage::Sound));
	CHECK(Options()->Choice().RowCount() == Widest.size());
	for (std::size_t Row = 1; Row < Widest.size(); ++Row)
	{
		INFO(Row << ": " << Widest[Row] << " opening, " << Across(Row) << " open");
		CHECK(Widest[Row] <= Across(Row) + 8.0f);
	}
	const uint8 Loud = Room.Game->Options().Music;
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Left);
	CHECK(Room.Game->Options().Music == Loud - 1);
	Room.Press(EPadButton::Circle);
	REQUIRE(Stands(EPage::First));
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	REQUIRE(Stands(EPage::Colour));
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	REQUIRE(Stands(EPage::First));
	CHECK(Room.Game->Options().Balloons == FGameOptions().Balloons + 1);

	// The port's own, its languages at the head of the first page.
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	const auto Ports = [&] { return Options() != nullptr ? Options()->OfPort() : nullptr; };
	const auto OnPage = [&](bool bOwn) { return 0 <= Room.Until([&] { return Ports() != nullptr && (Ports()->Page() != nullptr) == bOwn && Options()->Choice().IsOpen(); }, 300); };
	REQUIRE(OnPage(false));
	CHECK(Room.Saves.Options().Music == Loud);
	const auto Languages = [&]
	{
		for (std::size_t Page = 0; Page < Options()->Choice().RowCount(); ++Page)
		{
			Room.Press(EPadButton::Cross);
			REQUIRE(OnPage(true));
			for (std::size_t Row = 0; Row < Options()->Choice().RowCount(); ++Row)
			{
				Room.Press(EPadButton::Right);
				if (Room.Game->Options().Port.Language) { return true; }
				Room.Press(EPadButton::Left);
				Room.Press(EPadButton::Down);
			}
			Room.Press(EPadButton::Circle);
			REQUIRE(OnPage(false));
			Room.Press(EPadButton::Down);
		}
		return false;
	};
	REQUIRE(Languages());
	while (*Room.Game->Options().Port.Language != ELanguage::German) { Room.Press(EPadButton::Right); }
	for (int32 Each = 0; Each < 30; ++Each) { Room.Step(); }
	CHECK_FALSE(Room.Game->LeftFor());
	Room.Press(EPadButton::Circle);
	REQUIRE(OnPage(false));
	Room.Press(EPadButton::Circle);
	REQUIRE(Stands(EPage::First));
	Room.Press(EPadButton::Circle);
	REQUIRE(0 < Room.Until([&] { return Room.Game->LeftFor() == ELeftFor::Classic; }, 200));
	Room.Game->KeepOptions();
	CHECK(Room.Saves.Options().Port.Language == ELanguage::German);
	CHECK(Room.Saves.Options().Music == Loud - 1);
}

TEST_CASE("The Classic games to go on with are listed on the title, the last one first", "[Games][ClassicGame]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	FClassicSaves& Saves = Room.Saves.Classic();
	const auto At = [](int32 Minute) { return FSaveDate{2026, 12, 26, 1, Minute, 0}; };
	FClassicSave Game;
	Game.Flags.SetBit(ClassicBit::Asked, true);
	for (int32 Told = 0; Told < 6; ++Told)
	{
		Game.BooksTold = Told;
		REQUIRE_FALSE(Saves.SaveOnItsOwn(Game, std::nullopt, At(Told), true));
	}
	Game.BooksTold = 0;
	REQUIRE_FALSE(Saves.SaveQuick(Game, std::nullopt, At(30)));
	Game.BooksTold = 6;
	REQUIRE_FALSE(Saves.Save(2, Game, At(0)));
	REQUIRE(Saves.Latest().size() == 7);

	Room.OpenMenu();
	CHECK(Room.Game->Title()->Shown() == FItems{EItem::Continue, EItem::NewGame, EItem::Load, EItem::Modes, EItem::Options, EItem::Exit});
	CHECK(Room.Game->Title()->Chosen() == EItem::Continue);
	const Presentation::FClassicSavesWindow& List = Room.ToList(EItem::Continue);
	CHECK(List.ToGoOnWith().size() == 7);
	CHECK(List.Place() == 0);
	const std::size_t OfARow = Room.Drawn / 5;
	const std::size_t Drawn = Room.Drawn;
	for (int32 Each = 0; Each < 8; ++Each) { Room.Press(EPadButton::Down); }
	CHECK(List.Place() == 6);
	// Five are seen, whichever it stands on.
	CHECK(Room.Drawn < Drawn + OfARow);
	Room.Press(EPadButton::Circle);
	REQUIRE(0 <= Room.Until([&] { return Room.Game->Loading() == nullptr && Room.Game->Title()->CanChoose(); }, 200));
	CHECK(Room.Game->Title()->Chosen() == EItem::Continue);

	// Taken twice it is the last one, unasked; the one in a place is gone on with as if it were loaded.
	const int32 Row = GENERATE(0, 1, 6);
	(void)Room.ToList(EItem::Continue);
	for (int32 Each = 0; Each < Row; ++Each) { Room.Press(EPadButton::Down); }
	Room.Press(EPadButton::Cross);
	REQUIRE(0 <= Room.Until([&] { return Room.Game->Title() == nullptr; }, 200));
	CHECK(Room.Game->Played().BooksTold == (Row == 0 ? 0 : Row == 1 ? 5 : 6));
	CHECK(Saves.Last() == 2);
	CHECK(Room.Windows().ShowsSign() == (Row == 6));
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));
}

TEST_CASE("The Classic title left alone shows the story and comes back", "[Games][ClassicGame]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	Room.Game->OpenTitle();
	REQUIRE(0 < Room.Until([&] { return Room.Game->ShowsStory(); }, 20000));
	REQUIRE(0 < Room.Until([&] { return Room.Game->Stage().Playing() != nullptr && Room.Game->Stage().Playing()->IsPlaying(); }));
	for (int32 Each = 0; Each < 300; ++Each) { Room.Step(); }
	REQUIRE(Room.Game->ShowsStory());
	CHECK(Room.Game->TellsStory());
	Room.Press(EPadButton::Cross);
	REQUIRE(0 < Room.Until([&] { return Room.Game->Title() != nullptr; }));
	CHECK_FALSE(Room.Game->ShowsStory());
	CHECK_FALSE(Room.Game->TellsStory());
}

TEST_CASE("The Classic game is paused, saved, loaded and left", "[Games][ClassicGame]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	EnterFree(Room);
	const FClassicWorld* const World = Room.Game->Stage().World();
	const std::array<float, 2> View = World->View, Alice = Room.Alice()->Place;
	const uint64 Steps = Room.Game->Played().Steps;
	Room.Press(EPadButton::Options);
	REQUIRE(Room.Game->Paused() != nullptr);
	// Nobody moves. The room is no wider than the screen, so the view has nowhere to go over to.
	Room.Pad.Hold(EPadButton::Right);
	REQUIRE(0 < Room.Until([&] { return Room.Game->Paused()->CanChoose(); }, 200));
	Room.Pad.Hold(EPadButton::Right, false);
	CHECK(World->View == View);
	CHECK(Room.Alice()->Place == Alice);
	// Neither a stage nor a base is there to go back to.
	CHECK(Room.Game->Paused()->Chosen() == FClassicPause::ERow::Save);
	Room.Press(EPadButton::Down);
	CHECK(Room.Game->Paused()->Chosen() == FClassicPause::ERow::Options);
	Room.Press(EPadButton::Down);
	CHECK(Room.Game->Paused()->Chosen() == FClassicPause::ERow::Texts);
	Room.Press(EPadButton::Circle);
	REQUIRE(0 < Room.Until([&] { return Room.Game->Paused() == nullptr; }, 200));
	CHECK(World->View[0] == Catch::Approx(View[0]));
	CHECK(Room.Game->Played().Steps < Steps + 10);

	CHECK_FALSE(Room.Saves.Classic().HasAny());
	SaveFirst(Room, false);
	REQUIRE(Room.Saves.Classic().At(0) != nullptr);
	CHECK(Room.Saves.Classic().At(0)->Flags.Bit(ClassicBit::Asked));
	Answer(Room, true);
	REQUIRE(0 < Room.Until([&] { return Room.Game->Paused() == nullptr; }, 200));
	CHECK_FALSE(Room.Game->LeftFor());

	// Over the one before, and then it is left.
	Room.Game->Played().BooksTold = 3;
	SaveFirst(Room, true);
	CHECK(Room.Saves.Classic().At(0)->BooksTold == 3);
	Answer(Room, false);
	REQUIRE(0 < Room.Until([&] { return Room.Game->Title() != nullptr; }, 200));
	CHECK_FALSE(Room.Game->LeftFor());
	CHECK(Room.Windows().Question() == nullptr);

	Room.ToMenu();
	(void)Room.ToList(EItem::Load);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 <= Room.Until([&] { return Room.Game->Title() == nullptr; }, 200));
	CHECK(Room.Game->Played().BooksTold == 3);
	REQUIRE(0 < Room.Until([&] { return Room.Does(AliceDoes::Free); }));
}

TEST_CASE("Behind the original's five places Classic's games find more as those are filled", "[Games][ClassicGame]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	EnterFree(Room);
	FClassicSaves& Saves = Room.Saves.Classic();
	FClassicSave Game = Room.Game->Played();
	for (int32 Place = 0; Place < FClassicSaves::OfOriginal; ++Place) { REQUIRE_FALSE(Saves.Save(Place, Game, FGameSaves::Now())); }
	const auto SavesInto = [&](int32 Place)
	{
		REQUIRE(Pause(Room).Chosen() == FClassicPause::ERow::Save);
		Room.Press(EPadButton::Cross);
		Answer(Room, true);
		const auto Window = [&Room] { return Room.Game->Paused()->Saving(); };
		REQUIRE(0 <= Room.Until([&] { return Window() != nullptr && Window()->CanChoose(); }, 200));
		CHECK(Window()->Place() == Place - 1);
		// It is the last one there is.
		for (int32 Each = 0; Each < 3; ++Each) { Room.Press(EPadButton::Down); }
		CHECK(Window()->Place() == Place);
		Room.Press(EPadButton::Cross);
		constexpr int32 SaysWritten = 0x7C2;
		REQUIRE(0 < Room.Until([&] { return Window()->Line() != nullptr && Window()->Line()->Shown() == SaysWritten; }, 400));
		Room.Press(EPadButton::Cross);
		CHECK(Saves.At(Place) != nullptr);
		Answer(Room, true);
		REQUIRE(0 < Room.Until([&] { return Room.Game->Paused() == nullptr; }, 200));
	};
	SavesInto(5);
	SavesInto(6);

	// To load from there is no empty one behind them; left and right go five places on.
	Room.OpenMenu();
	const Presentation::FClassicSavesWindow& List = Room.ToList(EItem::Load);
	const auto Goes = [&](EPadButton Way)
	{
		Room.Press(Way);
		return List.Place();
	};
	CHECK(List.Place() == 6);
	CHECK(Goes(EPadButton::Down) == 6);
	CHECK(Goes(EPadButton::Left) == 1);
	CHECK(Goes(EPadButton::Left) == 0);
	CHECK(Goes(EPadButton::Right) == 5);
	CHECK(Goes(EPadButton::Right) == 6);
}

TEST_CASE("The Classic options are set from the pause menu", "[Games][ClassicGame]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	EnterFree(Room);
	const auto Opens = [&](FClassicOptions::EPage Page)
	{
		const int32 Took = Room.Until([&]
		{
			const FClassicOptions* const Options = Room.Game->Paused()->Options();
			return Options != nullptr && Options->Shown() == Page && Options->Choice().IsOpen();
		}, 300);
		const FClassicOptions* const Options = Room.Game->Paused()->Options();
		INFO("wants page " << static_cast<int32>(Page) << ", shows " << (Options != nullptr ? static_cast<int32>(Options->Shown()) : -1));
		REQUIRE(0 <= Took);
	};
	using enum FClassicOptions::EPage;
	FClassicFlags& Flags = Room.Game->Played().Flags;
	(void)Pause(Room);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	Opens(First);
	// Every row's words can be read, not the chosen one's alone.
	CHECK(Room.IsWhite(Presentation::ClassicViews::Interface));
	Room.Press(EPadButton::Cross);
	Opens(Game);

	Room.Press(EPadButton::Cross);
	Opens(Difficulty);
	CHECK(Room.Game->Paused()->Options()->Choice().Chosen() == 1);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	Opens(Game);
	CHECK(Flags.Word(ClassicWord::Difficulty) == 2);

	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	Opens(Sound);
	Room.Press(EPadButton::Right);
	CHECK(Room.Game->Options().bMono);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Left);
	Room.Press(EPadButton::Left);
	CHECK(Room.Game->Options().Music == 8);
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Left);
	CHECK(Flags.Word(ClassicWord::EnglishVoices) == 0);
	Room.Press(EPadButton::Circle);
	Opens(Game);

	// It stands where it was left; the box is turned and the page stays.
	CHECK(Room.Game->Paused()->Options()->Choice().Chosen() == 1);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	CHECK(Flags.Word(ClassicWord::Timer) == 0);
	CHECK(Room.Game->Paused()->Options()->Shown() == Game);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	Opens(Colour);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	Opens(Game);
	CHECK(Room.Game->Options().Balloons == 2);
	Room.Press(EPadButton::Circle);
	Opens(First);

	// Two things by one button cannot be taken; the first release's arrangement can.
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	Opens(Buttons);
	Room.Press(EPadButton::Left);
	Room.Press(EPadButton::Cross);
	Opens(Buttons);
	CHECK(Room.Game->Paused()->Options()->Choice().Does() == 0x844);
	CHECK(Flags.Word(ClassicWord::FirstButton) == 2);
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Cross);
	Answer(Room, true);
	Opens(First);
	constexpr std::array FirstRelease{2, 1, 10, 5, 0, 3, 4, 6, 7};
	for (std::size_t Each = 0; Each < FirstRelease.size(); ++Each)
	{
		CHECK(Flags.Word(ClassicWord::FirstButton + static_cast<int32>(Each)) == FirstRelease[Each]);
	}
	// What is struck and held by the strike's button shows that one's picture, as the first lesson names it.
	CHECK(Presentation::ClassicButtons::Icons(Flags, 0) == std::array<uint8, ClassicWord::Buttons>{2, 1, 2, 4, 0, 3, 6, 7, 5});

	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	Opens(Special);
	CHECK(Flags.Word(ClassicWord::FirstSpecial) == 1);
	Room.Press(EPadButton::Cross);
	CHECK(Flags.Word(ClassicWord::FirstSpecial) == 0);
	for (int32 Each = 0; Each < 9; ++Each) { Room.Press(EPadButton::Down); }
	Room.Press(EPadButton::Cross);
	CHECK(Flags.Word(ClassicWord::FirstSpecial + 9) == 1);
	Room.Press(EPadButton::Circle);
	Opens(First);
	Room.Press(EPadButton::Circle);
	REQUIRE(0 < Room.Until([&] { return Room.Game->Paused()->CanChoose(); }, 200));
	// The shared ones are kept for every game, the rest are this one's.
	Room.Step();
	CHECK(Room.Saves.Options().Music == 8);
	CHECK(Room.Saves.Options().bMono);
}

TEST_CASE("The port's own options are set from Classic's menu, page by page", "[Games][ClassicGame][Options]")
{
	struct FWindowOfTest final : IGameWindow
	{
		FWindowShape Shape() const override { return Now; }
		int32 Displays() const override { return 1; }
		std::vector<FWindowSize> Sizes(EWindowMode Mode, int32) const override
		{
			return Mode == EWindowMode::FullScreen ? std::vector<FWindowSize>{{3840, 2160}} : std::vector<FWindowSize>{{1280, 720}, {1920, 1080}};
		}
		FWindowSize Free(int32) const override { return {3840, 2120}; }
		void Take(const FWindowShape& To) override { Now = To; }
		FWindowPace Pace() const override { return Runs; }
		void Take(const FWindowPace& To) override { Runs = To; }

		FWindowPace Runs;
		FWindowShape Now{EWindowMode::FullScreen, {3840, 2160}};
	};
	FRoom Room(EReleaseId::PlayStation4Europe);
	FWindowOfTest Window;
	Room.Game->SetGameWindow(&Window);
	EnterFree(Room);
	const FPortOptions& Port = Room.Game->Options().Port;
	const auto Ports = [&]
	{
		const FClassicOptions* const Options = Room.Game->Paused()->Options();
		return Options != nullptr ? Options->OfPort() : nullptr;
	};
	const auto Choice = [&]() -> const Presentation::FClassicChoice& { return Room.Game->Paused()->Options()->Choice(); };
	const auto Opens = [&](int32 Title)
	{
		INFO("wants the page " << (Title - PortLine::First));
		REQUIRE(0 <= Room.Until([&]
		{
			return Ports() != nullptr && (Ports()->Page() != nullptr ? Ports()->Page()->Title() : 0) == Title && Choice().IsOpen();
		}, 300));
	};
	const auto StandOn = [&](int32 Line)
	{
		const IPortRows& Page = *Ports()->Page();
		INFO("wants the row " << (Line - PortLine::First));
		for (int32 Tries = 0; Tries < Page.Count() && Page.LineOf(Choice().Chosen()) != Line; ++Tries) { Room.Press(EPadButton::Down); }
		REQUIRE(Page.LineOf(Choice().Chosen()) == Line);
	};

	(void)Pause(Room);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 <= Room.Until([&] { return Room.Game->Paused()->Options() != nullptr && Choice().IsOpen(); }, 300));
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Cross);
	Opens(0);
	CHECK(Choice().RowCount() == 5);

	// The window's: a size is to be chosen only in a frame.
	Room.Press(EPadButton::Cross);
	Opens(PortLine::Window);
	StandOn(PortLine::WindowSize);
	Room.Press(EPadButton::Left);
	CHECK(Window.Now.Mode == EWindowMode::FullScreen);
	StandOn(PortLine::WindowMode);
	Room.Press(EPadButton::Left);
	CHECK(Window.Now.Mode == EWindowMode::Windowed);
	StandOn(PortLine::WindowSize);
	const FWindowSize First = Window.Now.Size;
	Room.Press(EPadButton::Left);
	CHECK(Window.Now.Size != First);
	StandOn(PortLine::PausesInBackground);
	const bool bPaused = Port.bPausesInBackground;
	Room.Press(bPaused ? EPadButton::Left : EPadButton::Right);
	CHECK(Port.bPausesInBackground == !bPaused);
	StandOn(PortLine::Defaults);
	Room.Press(EPadButton::Cross);
	CHECK(Port.bPausesInBackground == bPaused);
	CHECK(Window.Now.Mode == EWindowMode::FullScreen);
	Room.Press(EPadButton::Circle);
	Opens(0);
	CHECK(Choice().Chosen() == 0);

	// The keyboard's keys: the next one struck is the control's, and does nothing else, also as the button it has become.
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	Opens(PortLine::Controls);
	StandOn(PortLine::Keyboard);
	Room.Press(EPadButton::Cross);
	Opens(PortLine::Keyboard);
	Room.Press(EPadButton::Circle);
	Opens(PortLine::Controls);
	// A button of the pad for another: the two change places, and it means nothing to the page besides.
	StandOn(PortLine::PadButtons);
	Room.Press(EPadButton::Cross);
	Opens(PortLine::PadButtons);
	StandOn(PortLine::FirstControl + static_cast<int32>(EPadButton::R1));
	Room.Press(EPadButton::Cross);
	REQUIRE(Ports()->WaitsForKey());
	CHECK(Choice().Does() == PortLine::StrikeButtonHelp);
	Room.Pad.StruckButton = EPadButton::Circle;
	Room.Pad.Hold(EPadButton::Circle);
	Room.Step();
	CHECK(Port.PadButtons.For(EPadButton::R1) == EPadButton::Circle);
	CHECK(Port.PadButtons.For(EPadButton::Circle) == EPadButton::R1);
	CHECK_FALSE(Ports()->WaitsForKey());
	Room.Pad = {};
	Room.Step();
	Room.Step();
	CHECK(Ports()->Page()->Title() == PortLine::PadButtons);
	StandOn(PortLine::Defaults);
	Room.Press(EPadButton::Cross);
	CHECK(Port.PadButtons == FPadButtons());
	Room.Press(EPadButton::Circle);
	Opens(PortLine::Controls);
	StandOn(PortLine::Keyboard);
	Room.Press(EPadButton::Cross);
	Opens(PortLine::Keyboard);
	const std::size_t Jump = PadControl::Of(EPadButton::Cross);
	StandOn(PortLine::FirstControl + static_cast<int32>(Jump));
	Room.Press(EPadButton::Cross);
	REQUIRE(Ports()->WaitsForKey());
	CHECK(Choice().Does() == PortLine::StrikeKeyHelp);
	const FKeyNumber Struck = FKeyBindings::Usual().Keys[PadControl::Of(EPadButton::Square)][0];
	Room.Pad.Struck = Struck;
	Room.Step();
	CHECK(Port.Keys.Keys[Jump][0] == Struck);
	CHECK_FALSE(Ports()->WaitsForKey());
	Room.Pad = {};
	Room.Pad.Hold(EPadButton::Cross);
	for (int32 Steps = 0; Steps < 5; ++Steps) { Room.Step(); }
	CHECK_FALSE(Ports()->WaitsForKey());
	Room.Pad = {};
	Room.Step();
	Room.Step();
	Room.Press(EPadButton::Cross);
	REQUIRE(Ports()->WaitsForKey());
	Room.Press(EPadButton::Circle);
	CHECK_FALSE(Ports()->WaitsForKey());
	REQUIRE(Ports()->Page() != nullptr);
	CHECK(Ports()->Page()->Title() == PortLine::Keyboard);
	StandOn(PortLine::Defaults);
	Room.Press(EPadButton::Cross);
	CHECK(Port.Keys == FKeyBindings::Usual());
	Room.Press(EPadButton::Circle);
	Opens(PortLine::Controls);
	CHECK(Ports()->Page()->LineOf(Choice().Chosen()) == PortLine::Keyboard);

	// The button that takes is another at once.
	StandOn(PortLine::TakesBy);
	REQUIRE(Port.CrossTakes == true);
	Room.Press(EPadButton::Left);
	REQUIRE(Port.CrossTakes == false);
	Room.Press(EPadButton::Cross);
	Opens(0);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Circle);
	Opens(PortLine::Enhancements);

	// Two rows more under Custom, and none of them once all is set back.
	const std::size_t Usual = Choice().RowCount();
	StandOn(PortLine::Style);
	for (int32 Each = 0; Each < static_cast<int32>(EStylePreset::Count); ++Each) { Room.Press(EPadButton::Right); }
	CHECK(Port.Style == EStylePreset::Custom);
	CHECK(Choice().RowCount() == Usual + 2);
	StandOn(PortLine::Fixes);
	for (int32 Each = 0; Each < static_cast<int32>(EFixesPreset::Count); ++Each) { Room.Press(EPadButton::Right); }
	CHECK(Port.Fixes == EFixesPreset::Custom);
	CHECK(Choice().RowCount() == Usual + 3);

	// The list of the fixes warns first; no goes back to where it was asked from.
	const auto Answered = [&](bool bYes)
	{
		REQUIRE(0 <= Room.Until([&] { return Ports()->Question() != nullptr && Ports()->Question()->IsOpen()
			&& Ports()->Question()->Chosen() != Presentation::FClassicYesNo::EChoice::Neither; }, 200));
		CHECK(Ports()->Question()->Message() == PortLine::AsksToTellAhead);
		CHECK(Ports()->Question()->Chosen() == Presentation::FClassicYesNo::EChoice::No);
		if (bYes) { Room.Press(EPadButton::Up); }
		Room.Press(EPadButton::Circle);
	};
	StandOn(PortLine::FixList);
	Room.Press(EPadButton::Circle);
	Answered(false);
	Opens(PortLine::Enhancements);
	StandOn(PortLine::FixList);
	Room.Press(EPadButton::Circle);
	Answered(true);
	Opens(PortLine::FixList);
	CHECK(Choice().RowCount() == static_cast<std::size_t>(EPortFix::Count) + 1);
	StandOn(PortLine::NameOf(EPortFix::RadarReturns));
	const bool bMends = Port.Mends(EPortFix::RadarReturns);
	Room.Press(bMends ? EPadButton::Left : EPadButton::Right);
	CHECK(Port.Mends(EPortFix::RadarReturns) == !bMends);
	Room.Press(EPadButton::Cross);
	Opens(PortLine::Enhancements);
	StandOn(PortLine::Defaults);
	Room.Press(EPadButton::Circle);
	CHECK(Choice().RowCount() == Usual);
	CHECK(Choice().Chosen() == static_cast<int32>(Usual) - 1);
	CHECK(Port.Style == FPortOptions().Style);

	// All the way out, and they are kept.
	Room.Press(EPadButton::Cross);
	Opens(0);
	CHECK(Choice().Chosen() == 2);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 <= Room.Until([&] { return Ports() == nullptr && Choice().IsOpen(); }, 300));
	CHECK(Choice().Chosen() == 3);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 < Room.Until([&] { return Room.Game->Paused()->CanChoose(); }, 200));
	Room.Step();
	CHECK(Room.Saves.Options().Port.CrossTakes == false);
}

TEST_CASE("Classic's title bears the port's mark too, and its port's options have the page of the updates", "[Games][ClassicGame][Options][Updates]")
{
	Tests::FTestWeb Web;
	FUpdateCheck Check(&Web, "0.1.0", [](const std::string&) {});
	{
		FRoom Room(EReleaseId::PlayStation4Europe);
		Room.Game->SetGameUpdates(&Check);
		Room.OpenMenu();
		constexpr int32 View = FClassicTitle::View;
		CHECK(0 <= Room.Until([&] { return 0 < Tests::CountTexts(Room.Frame, View, "0.1.0", EGameFont::A, EReleaseId::PlayStation4Europe); }, 60));
		// Over it lies what the menu goes dark by as an item is taken.
		CHECK(std::holds_alternative<Presentation::FSpriteDrawItem>(Room.Frame.Views()[View].Items.back()));
	}

	FRoom Room(EReleaseId::PlayStation4Europe);
	Room.Game->SetGameUpdates(&Check);
	EnterFree(Room);
	(void)Pause(Room);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	const auto Choice = [&]() -> const Presentation::FClassicChoice& { return Room.Game->Paused()->Options()->Choice(); };
	REQUIRE(0 <= Room.Until([&] { return Room.Game->Paused()->Options() != nullptr && Choice().IsOpen(); }, 300));
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Cross);
	const auto Ports = [&]
	{
		const Presentation::FClassicOptions* const Options = Room.Game->Paused()->Options();
		return Options != nullptr ? Options->OfPort() : nullptr;
	};
	REQUIRE(0 <= Room.Until([&] { return Ports() != nullptr && Ports()->Page() == nullptr && Choice().IsOpen(); }, 300));
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 <= Room.Until([&] { return Ports()->Page() != nullptr && Choice().IsOpen(); }, 300));
	CHECK(Ports()->Page()->Title() == PortLine::Updates);
	CHECK(Choice().RowCount() == 3);
	Room.Press(EPadButton::Cross);
	CHECK(Web.Asked.size() == 1);
	Web.Answer = {200, "{\"tag_name\": \"v0.2.0\"}"};
	Check.Follow();
	Room.Press(EPadButton::Cross);
	CHECK(Web.Opened.size() == 1);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Left);
	CHECK_FALSE(Room.Game->Options().Port.bAsksForUpdates);
}

TEST_CASE("RetroAchievements is signed in to among Classic's port options, its achievements are listed there, and it is signed out of", "[Games][ClassicGame][Options][Achievements]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	Tests::FAchievementServer Server;
	FAchievements Achievements(Server, "1.2.3", Room.Folder.Path / "RetroAchievements", [](const std::string&) {});
	FPlayersTyping Typed;
	Room.Game->SetGameAchievements(&Achievements, &Typed);
	EnterFree(Room);
	(void)Pause(Room);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	const auto Choice = [&]() -> const Presentation::FClassicChoice& { return Room.Game->Paused()->Options()->Choice(); };
	const auto Ports = [&] { return Room.Game->Paused()->Options() != nullptr ? Room.Game->Paused()->Options()->OfPort() : nullptr; };
	REQUIRE(0 <= Room.Until([&] { return Room.Game->Paused()->Options() != nullptr && Choice().IsOpen(); }, 300));
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 <= Room.Until([&] { return Ports() != nullptr && Choice().IsOpen(); }, 300));
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 <= Room.Until([&] { return Ports()->Page() != nullptr && Choice().IsOpen(); }, 300));
	const IPortRows* Page = Ports()->Page();
	CHECK(Page->Title() == PortLine::Achievements);
	REQUIRE(Choice().RowCount() == 3);
	const auto Shows = [&](int32 Row) { return std::string(PortLineIn(ELanguage::English, Page->Value(Row).Line)); };
	// What is typed goes to the row, until it is done; given up, it is as it was.
	const auto Type = [&](std::string_view Text, ETypingEnd How)
	{
		Room.Press(EPadButton::Cross);
		REQUIRE(Typed.IsAsked());
		CHECK(Ports()->IsTypedInto());
		Typed.Add(Text);
		Room.Step();
		Typed.Close(How);
		Room.Step();
		Room.Step();
		CHECK_FALSE(Typed.IsAsked());
		CHECK_FALSE(Ports()->IsTypedInto());
	};
	Room.Press(EPadButton::Cross);
	REQUIRE(Typed.IsAsked());
	CHECK_FALSE(Typed.IsSecret());
	Typed.Add("Ing");
	Room.Step();
	CHECK(Shows(0) == "Ing_");
	CHECK(Page->HelpOf(0) == PortLine::TypingHelp);
	Room.Press(EPadButton::Circle);
	CHECK_FALSE(Typed.IsAsked());
	CHECK(Page->Value(0).Line <= 0);
	CHECK(Choice().Chosen() == 0);
	CHECK(Ports()->Page() != nullptr);
	Type("Ingway", ETypingEnd::Done);
	CHECK(Shows(0) == "Ingway");
	REQUIRE(Choice().Chosen() == 1);
	Type("Psalm", ETypingEnd::Done);
	CHECK(Shows(1) == "*****");
	REQUIRE(Choice().Chosen() == 2);

	const auto Answered = [&]
	{
		for (int32 Each = 0; Each < 8; ++Each) { Achievements.Update(0.1); }
		Room.Step();
	};
	Room.Press(EPadButton::Cross);
	CHECK(Page->Value(2).Line == PortLine::SigningIn);
	Answered();
	CHECK(Page->Value(2).Line == PortLine::SignInFailed);
	CHECK(Page->HelpOf(2) == PortLine::SignInRefused);
	CHECK(Shows(0) == "Ingway");
	CHECK(Page->Value(1).Line <= 0);
	Room.Press(EPadButton::Up);
	Type("Psalms", ETypingEnd::Done);
	Room.Press(EPadButton::Cross);
	Answered();
	REQUIRE(0 <= Room.Until([&] { return Choice().IsOpen(); }, 60));
	Page = Ports()->Page();
	REQUIRE(Choice().RowCount() == 8);
	CHECK(Shows(0) == "Ingway");
	CHECK(Shows(1) == "1 / 5");
	CHECK(PortLineIn(ELanguage::English, Page->LineOf(2)) == "First Steps");
	CHECK(PortLineIn(ELanguage::English, Page->HelpOf(2)) == "Begin a battle.\nPoints: 1");
	CHECK(std::string(PortLineIn(ELanguage::English, Page->HelpOf(6))).ends_with("Unlocked"));
	// None of them is to be taken; to the side the list goes on by a page.
	Room.Press(EPadButton::Cross);
	CHECK(Ports()->Question() == nullptr);
	Room.Press(EPadButton::Right);
	REQUIRE(Choice().Chosen() == 7);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 <= Room.Until([&] { return Ports()->Question() != nullptr && Ports()->Question()->IsOpen()
		&& Ports()->Question()->Chosen() != Presentation::FClassicYesNo::EChoice::Neither; }, 200));
	CHECK(Ports()->Question()->Message() == PortLine::AsksToSignOut);
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 <= Room.Until([&] { return Ports()->Page() != nullptr && Choice().IsOpen() && Choice().RowCount() == 3; }, 300));
	CHECK(Achievements.Status().State == EAchievementsState::SignedOut);
}

TEST_CASE("Classic's trophies are listed among the port's options, and let go of there", "[Games][ClassicGame][Options][Trophies]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	(void)Room.Saves.EarnTrophies(FTrophySet().set(1).set(35), EArchiveSet::Classic);
	(void)Room.Saves.EarnTrophies(FTrophySet().set(2), EArchiveSet::Refined);
	EnterFree(Room);
	const auto Choice = [&]() -> const Presentation::FClassicChoice& { return Room.Game->Paused()->Options()->Choice(); };
	const auto Ports = [&] { return Room.Game->Paused()->Options() != nullptr ? Room.Game->Paused()->Options()->OfPort() : nullptr; };
	const auto Words = [](int32 Line) { return std::string(PortLineIn(ELanguage::English, Line)); };
	const auto Comes = [&](std::string_view Title)
	{
		INFO(Title);
		REQUIRE(0 <= Room.Until([&]
		{
			return Ports() != nullptr && (Ports()->Page() != nullptr ? Words(Ports()->Page()->Title()) : std::string()) == Title && Choice().IsOpen();
		}, 300));
	};
	(void)Pause(Room);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 <= Room.Until([&] { return Room.Game->Paused()->Options() != nullptr && Choice().IsOpen(); }, 300));
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Cross);
	Comes("");
	Room.Press(EPadButton::Up);
	Room.Press(EPadButton::Cross);
	Comes("Trophies  2/48");
	const auto Says = [&] { return Words(Choice().Does()); };
	CHECK(Choice().RowCount() == 49);
	CHECK(Words(Ports()->Page()->LineOf(0)).ends_with(" (Classic)"));
	CHECK(Says().ends_with("\nNot Yet Earned"));
	Room.Press(EPadButton::Down);
	CHECK(Says().starts_with("Bronze: "));
	CHECK(Says().ends_with(std::to_string(FGameSaves::Now().Day)));
	// To the side it goes on by as many as are seen, and no farther than its ends.
	Room.Press(EPadButton::Right);
	CHECK(Choice().Chosen() == 8);
	Room.Press(EPadButton::Left);
	Room.Press(EPadButton::Left);
	CHECK(Choice().Chosen() == 0);
	// A trophy is not to be taken.
	Room.Press(EPadButton::Cross);
	CHECK(Choice().IsOpen());
	CHECK(Ports()->Question() == nullptr);

	const auto Answers = [&](bool bYes)
	{
		REQUIRE(0 <= Room.Until([&] { return Ports()->Question() != nullptr && Ports()->Question()->IsOpen()
			&& Ports()->Question()->Chosen() != Presentation::FClassicYesNo::EChoice::Neither; }, 200));
		CHECK(Ports()->Question()->Message() == PortLine::AsksToForgetClassic);
		CHECK(Ports()->Question()->Chosen() == Presentation::FClassicYesNo::EChoice::No);
		if (bYes) { Room.Press(EPadButton::Up); }
		Room.Press(EPadButton::Cross);
	};
	Room.Press(EPadButton::Up);
	REQUIRE(Choice().Chosen() == 48);
	Room.Press(EPadButton::Cross);
	Answers(false);
	Comes("Trophies  2/48");
	CHECK(Choice().Chosen() == 48);
	Room.Press(EPadButton::Cross);
	Answers(true);
	Comes("Trophies  0/48");
	CHECK(Choice().Chosen() == 48);
	CHECK(Room.Saves.Trophies(EArchiveSet::Classic).Count() == 0);
	CHECK(FGameSaves(Room.Folder.Path).Trophies(EArchiveSet::Classic).Count() == 0);
	CHECK(Room.Saves.Trophies(EArchiveSet::Refined).Count() == 1);
	Room.Press(EPadButton::Circle);
	Comes("");
	CHECK(Choice().Chosen() == 4);
}

TEST_CASE("The texts that were found are read from the pause menu", "[Games][ClassicGame]")
{
	FRoom Room(EReleaseId::PlayStation4Europe);
	EnterFree(Room);
	// The third leaf's third text, which has two pages, and the last of the fourth, which has no pages.
	constexpr int32 ThirdLeafFound = 0x2D5 - 0x275, FourthLeafFound = 0x27E - 0x275;
	FClassicFlags& Flags = Room.Game->Played().Flags;
	for (const int32 Bit : {ThirdLeafFound + 2, FourthLeafFound + 33}) { Flags.SetBit(Bit, true); }
	(void)Pause(Room);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Down);
	Room.Press(EPadButton::Cross);
	const auto Texts = [&] { return Room.Game->Paused()->Texts(); };
	REQUIRE(0 <= Room.Until([&] { return Texts() != nullptr; }, 100));
	for (const EPadButton Button : {EPadButton::Right, EPadButton::Right, EPadButton::Down, EPadButton::Down}) { Room.Press(Button); }
	CHECK(Texts()->Leaf() == 2);
	CHECK(Texts()->Text() == 2);
	CHECK(Texts()->IsFound(2));
	CHECK_FALSE(Texts()->IsFound(1));
	REQUIRE(Texts()->PageCount() == 2);
	// The page, its leaves' signs, the title and the bar lie over the room, the lines' numbers over them.
	CHECK(8 <= Room.Sprites(Presentation::ClassicViews::ArchiveTable));
	CHECK(24 <= Room.Sprites(Presentation::ClassicViews::ArchiveFront));
	const std::size_t Drawn = Room.Drawn;
	// Looked at, but not to its end.
	Room.Press(EPadButton::Down);
	CHECK(Room.Drawn < Drawn);
	Room.Press(EPadButton::Up);
	CHECK_FALSE(Texts()->IsRead(2));
	Room.Press(EPadButton::R1);
	CHECK(Texts()->Page() == 1);
	CHECK(Texts()->IsRead(2));
	Room.Press(EPadButton::R1);
	CHECK(Texts()->Page() == 1);
	Room.Press(EPadButton::L1);
	CHECK(Texts()->Page() == 0);
	Room.Press(EPadButton::R1);
	Room.Press(EPadButton::Down);
	CHECK(Texts()->Page() == 0);

	// Over the top to the last; one without pages has been read once it is left.
	Room.Press(EPadButton::Right);
	CHECK(Texts()->Leaf() == 3);
	for (int32 Each = 0; Each < 4; ++Each) { Room.Press(EPadButton::Up); }
	CHECK(Texts()->Text() == 33);
	CHECK(Texts()->PageCount() == 1);
	CHECK_FALSE(Texts()->IsRead(33));
	Room.Press(EPadButton::Down);
	CHECK(Texts()->Text() == 0);
	CHECK(Texts()->IsRead(33));
	for (int32 Each = 0; Each < 2; ++Each) { Room.Press(EPadButton::Right); }
	CHECK(Texts()->Leaf() == 0);
	Room.Press(EPadButton::Circle);
	CHECK(0 <= Room.Until([&] { return Texts() == nullptr && Room.Game->Paused()->CanChoose(); }, 100));
}

TEST_CASE("The archive of texts sounds as the menu about it does, or is as silent as the original's", "[Games][ClassicGame][Options]")
{
	for (const EFixesPreset Fixes : {EFixesPreset::PortEnhancements, EFixesPreset::Original})
	{
		const bool bSounds = Fixes == EFixesPreset::PortEnhancements;
		CAPTURE(bSounds);
		FPortOptions Port;
		Port.Fixes = Fixes;
		FRoom Room(EReleaseId::PlayStation4Europe, Port);
		EnterFree(Room);
		(void)Pause(Room);
		Room.Press(EPadButton::Down);
		Room.Press(EPadButton::Down);
		Room.Press(EPadButton::Cross);
		REQUIRE(0 <= Room.Until([&] { return Room.Game->Paused()->Texts() != nullptr; }, 100));
		// Another line, another leaf; and there the page of the third text, which has two.
		for (const EPadButton Button : {EPadButton::Up, EPadButton::Down, EPadButton::Right, EPadButton::Right, EPadButton::Down, EPadButton::Down, EPadButton::R1})
		{
			Quieten(Room);
			Room.Press(Button);
			CHECK(IsHeard(Room, Presentation::ClassicSounds::Move) == bSounds);
		}
		// After the last page there is none.
		Quieten(Room);
		Room.Press(EPadButton::R1);
		CHECK_FALSE(IsHeard(Room, Presentation::ClassicSounds::Move));
		Room.Press(EPadButton::Circle);
		CHECK(IsHeard(Room, Presentation::ClassicSounds::Cancel) == bSounds);
	}
}

TEST_CASE("The story's archive sounds as it is gone over, taken from and left, or is as silent as the original's", "[Games][ClassicGame][Options]")
{
	using namespace Presentation;
	for (const EFixesPreset Fixes : {EFixesPreset::PortEnhancements, EFixesPreset::Original})
	{
		const bool bSounds = Fixes == EFixesPreset::PortEnhancements;
		CAPTURE(bSounds);
		FPortOptions Port;
		Port.Fixes = Fixes;
		FRoom Room(EReleaseId::PlayStation4Europe, Port);
		// The table's first scene, in the last of the books' columns.
		constexpr int32 LastBook = 4;
		FClassicFlags& Flags = Room.Game->Played().Flags;
		Flags.Tell(LastBook, 1, 2);
		Room.Game->Played().KeptFlags = Flags;
		EnterFree(Room);
		(void)Pause(Room);
		Room.Press(EPadButton::Up);
		REQUIRE(Room.Game->Paused()->Chosen() == FClassicPause::ERow::Archive);
		Room.Press(EPadButton::Cross);
		const auto Table = [&] { return Room.Game->Paused()->Archive(); };
		const auto CanChoose = [&] { return Table() != nullptr && Table()->CanChoose(); };
		REQUIRE(0 < Room.Until(CanChoose, 300));
		const auto Sounds = [&](EPadButton Button, int32 Number)
		{
			Quieten(Room);
			Room.Press(Button);
			return IsHeard(Room, Number);
		};
		// Before the first column there is none.
		CHECK_FALSE(Sounds(EPadButton::Left, ClassicSounds::Move));
		for (const EPadButton Button : {EPadButton::Down, EPadButton::Up, EPadButton::Right, EPadButton::Right, EPadButton::Right, EPadButton::Right})
		{
			CHECK(Sounds(Button, ClassicSounds::Move) == bSounds);
		}
		REQUIRE(Table()->Told() != 0);
		CHECK(Sounds(EPadButton::Cross, ClassicSounds::Take) == bSounds);
		// What it asks is heard either way.
		REQUIRE(0 <= Room.Until([&] { return Table()->How() != nullptr && Table()->How()->IsOpen(); }, 100));
		CHECK(Sounds(EPadButton::Circle, ClassicSounds::Cancel));
		REQUIRE(0 <= Room.Until(CanChoose, 100));
		CHECK(Sounds(EPadButton::Circle, ClassicSounds::Cancel) == bSounds);
		CHECK(0 < Room.Until([&] { return Room.Game->Paused()->CanChoose(); }, 300));
	}
}

TEST_CASE("The Classic title and its pause menu are in both programs", "[Games][ClassicGame]")
{
	const auto Id = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	FRoom Room(Id);
	Room.OpenMenu();
	CHECK(3 <= Room.Drawn);
	EnterFree(Room);
	(void)Pause(Room);
	CHECK(10 < Room.Drawn);
	Room.Press(EPadButton::Up);
	CHECK(Room.Game->Paused()->Chosen() == FClassicPause::ERow::Archive);
	Room.Press(EPadButton::Cross);
	REQUIRE(0 < Room.Until([&] { return Room.Game->Paused()->Archive() != nullptr && Room.Game->Paused()->Archive()->CanChoose(); }, 300));
	Room.Press(EPadButton::Circle);
	REQUIRE(0 < Room.Until([&] { return Room.Game->Paused()->CanChoose(); }, 300));
}

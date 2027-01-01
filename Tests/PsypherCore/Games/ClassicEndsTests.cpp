#include "Games/ClassicChapter.h"
#include "Presentation/Classic/ClassicCockpit.h"
#include "Presentation/Classic/ClassicQuestion.h"
#include "Simulation/Objects/Attic.h"

#include "Support/ClassicBook.h"

#include <array>

using namespace Psypher;
using namespace Psypher::Simulation;
using namespace Psypher::Tests;

namespace
{
	using Presentation::FClassicStaffRoll;
	using Presentation::FClassicYesNo;

	/** What is asked as a book ends, and after the last of them. */
	constexpr int32 AsksToSave = 0x7CD, AsksToGoOn = 0x7FB;
	constexpr int32 CorneliussBook = 1;

	/** A book of a game that has come so far, from the room on. */
	struct FEnds : FBook
	{
		FClassicFlags& Flags() { return Game->Played().Flags; }
		int32 Word(int32 Number) const { return Game->Played().Flags.Word(Number); }
		bool Holds(int32 What) const { return Game->Holding().IsHeldBack(What); }
		bool Asks(int32 Message) const { return AsksYes() && Windows().Question()->Message() == Message && Windows().Question()->IsOpen(); }

		void ComeIn()
		{
			Flags().SetBit(ClassicBit::Asked, true);
			Game->Played().KeptFlags = Flags();
			Enter(false);
			REQUIRE(0 < Until([&] { return Does(AliceDoes::Free); }));
		}

		/** The five have been told, the last of their battles are at one of them, and who was sent so far. */
		void ComeToLast(int32 Won, const std::array<int32, 5>& Sent, const FClassicPlayerKept& Them)
		{
			for (int32 Each = 0; Each < FClassicSave::Characters; ++Each) { Game->Played().Of(Each, EWhen::Last).Her = Them; }
			Game->Played().BooksTold = FClassicSave::Characters;
			Flags().SetWord(ClassicWord::BattlesWon, Won);
			for (int32 Battle = 0; Battle < ClassicWord::Battles; ++Battle) { Flags().SetWord(ClassicWord::FirstSent + Battle, Sent[static_cast<std::size_t>(Battle)]); }
			// It has offered to be saved already.
			Flags().SetWord(2, 1);
			ComeIn();
			Game->OpenBook(AtticBooks::LastBattles);
		}

		/** The scenes up to where somebody is played, or the names go by, are passed over. */
		void PassOver()
		{
			const auto Open = [&] { return Game->Stage().Question() != nullptr && Game->Stage().Question()->IsOpen(); };
			REQUIRE(0 <= Until([&] { return Game->Stage().Playing() != nullptr && Game->Stage().Playing()->IsPlaying(); }));
			Press(EPadButton::Options);
			REQUIRE(0 < Until(Open, 200));
			Press(EPadButton::Down);
			Press(EPadButton::Down);
			REQUIRE(Game->Stage().Question()->Chosen() == 2);
			Press(EPadButton::Cross);
		}

		void Answers(bool bYes)
		{
			if (!bYes) { Press(EPadButton::Down); }
			Press(EPadButton::Cross);
		}
	};
}

TEST_CASE("A Classic book that begins opens with what it tells of", "[Games][ClassicGame][ClassicEnds]")
{
	FEnds Book;
	Book.ComeIn();
	CHECK_FALSE(Book.Game->TellsStory());
	Book.Game->OpenBook(GwendolynsBook);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Prologue() != nullptr && Book.Game->Prologue()->HasBegun(); }, 600));
	CHECK_FALSE(Book.Game->Stage().IsDark());
	CHECK(Book.Game->TellsStory());
	Book.Step();
	CHECK(0 < Book.Sprites(Presentation::ClassicViews::Plate));
	// For a moment it cannot be left; and the game is not paused by the same button.
	Book.Press(EPadButton::Options);
	for (int32 Each = 0; Each < 30; ++Each) { Book.Step(); }
	REQUIRE(Book.Game->Prologue() != nullptr);
	CHECK(Book.Game->Plays() == nullptr);
	CHECK(Book.Game->Paused() == nullptr);
	Book.Press(EPadButton::Options);
	REQUIRE(0 <= Book.Until([&] { return Book.Game->Plays() != nullptr; }, 60));
	CHECK(Book.Game->Prologue() == nullptr);
	REQUIRE(0 <= Book.Until([&] { return Book.Game->Stage().TellsStory(); }, 600));
	CHECK(Book.Game->TellsStory());
	CHECK(Book.Plays().PlaysBook() == GwendolynsBook);
}

TEST_CASE("A Classic book's end leads back to the room, where the next one lies", "[Games][ClassicGame][ClassicEnds]")
{
	FEnds Book;
	// The stage of the book's last battle is among those of a zone nobody comes to.
	constexpr int32 LastStage = 12;
	FClassicPlayerKept Her = Strong();
	Her.Life = 9999;
	Her.LifeLevel = Her.StrengthLevel = 99;
	Book.Keep(GwendolynsBook, "Z_AREA01.ZLD", LastStage, Her, 7, 5);
	Book.Flags().SetBit(ClassicBit::Maps + ClassicBit::MapsOfBook + 6, true);
	Book.Game->OpenBook(GwendolynsBook);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Plays() != nullptr && Book.IsFighting(); }));
	Book.Fight([](const FClassicCharacter& Foe) { return Foe.AsFoe() != nullptr && Foe.AsFoe()->bBoss; });
	Book.PassOver();
	REQUIRE(0 < Book.Until([&] { return Book.Asks(AsksToSave); }));

	const FClassicSave& Played = Book.Game->Played();
	CHECK(Played.BooksTold == 1);
	CHECK(Played.Flags.Bit(ClassicBit::FirstBookTold));
	CHECK_FALSE(Played.Flags.Bit(ClassicBit::Maps + ClassicBit::MapsOfBook + 6));
	CHECK(Book.Word(ClassicWord::FirstChapter) == 0);
	CHECK(Book.Word(ClassicWord::FarthestChapter) == 7);
	CHECK(Played.KeptFlags.Bit(ClassicBit::FirstBookTold));
	// What she is stays with her, but neither where she was nor what she might begin again.
	REQUIRE(Played.Of(GwendolynsBook, EWhen::Last).Her.has_value());
	CHECK(60 <= Played.Of(GwendolynsBook, EWhen::Last).Her->StrengthLevel);
	CHECK(Played.Of(GwendolynsBook, EWhen::Last).At.File.empty());
	CHECK_FALSE(Played.Of(GwendolynsBook, EWhen::BeforeBattle).Her.has_value());
	CHECK(Book.Holds(ClassicHeld::Pause));
	// Her tale is told: a trophy of Classic's own, and none of Refined's.
	const FTrophyRecord& Earned = Book.Saves.Trophies(EArchiveSet::Classic);
	CHECK(Earned.When(Trophy::FirstTale + Trophy::TaleParts - 1));
	CHECK_FALSE(Earned.When(Trophy::FirstTale + 2 * Trophy::TaleParts - 1));
	CHECK_FALSE(Earned.When(Trophy::Armageddon));
	CHECK(Book.Saves.Trophies().Count() == 0);

	Book.Answers(false);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Plays() == nullptr; }, 600));
	REQUIRE(0 < Book.Until([&] { return Book.Does(AliceDoes::Free); }));
	CHECK_FALSE(Book.Holds(ClassicHeld::Pause));
	// The room has two books now; hers begins anew.
	const auto Shows = [&](int32 Which) { return [&Book, Which] { return Book.Windows().BookPlate() != nullptr && Book.Windows().BookPlate()->Book() == Which; }; };
	Book.Pad.Hold(EPadButton::Right);
	REQUIRE(0 <= Book.Until(Shows(GwendolynsBook)));
	REQUIRE(0 <= Book.Until(Shows(CorneliussBook)));
	Book.Pad = {};
	Book.Game->OpenBook(GwendolynsBook);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Prologue() != nullptr; }, 600));
}

TEST_CASE("Classic's scenes passed over, the battle after them is fought where it lies", "[Games][ClassicGame][ClassicEnds]")
{
	// The last stage of the first chapter, whose dragon comes with a scene.
	constexpr int32 Valley = 13;
	FEnds Book;
	Book.Keep(GwendolynsBook, "A1_3S.ZLD", 12, Strong(), 1, 3);
	Book.Game->OpenBook(GwendolynsBook);
	Book.PassOver();
	REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
	const FClassicWorld& World = *Book.Game->Stage().World();
	CHECK(World.Area == Valley);
	CHECK(World.bHasGround);
	CHECK(Book.Word(ClassicWord::FirstArea) == Valley);
}

TEST_CASE("Who is sent to Classic's last battles is chosen, and chosen anew by those who fall", "[Games][ClassicGame][ClassicEnds]")
{
	FEnds Book;
	Book.ComeToLast(0, {-1, -1, -1, -1, -1}, Weak());
	const auto CanChoose = [&] { return Book.Game->Sending() != nullptr && Book.Game->Sending()->CanChoose(); };
	REQUIRE(0 < Book.Until(CanChoose));
	CHECK(Book.Plays().IsLate());
	CHECK(Book.Game->Sending()->StandsOn() == GwendolynsBook);
	Book.Press(EPadButton::Up);
	CHECK(Book.Game->Sending()->StandsOn() == 4);
	Book.Press(EPadButton::Down);
	Book.Press(EPadButton::Down);
	REQUIRE(Book.Game->Sending()->StandsOn() == CorneliussBook);
	const auto Send = [&]
	{
		Book.Press(EPadButton::Cross);
		REQUIRE(0 < Book.Until([&] { return Book.Game->Sending()->Question() != nullptr && Book.Game->Sending()->Question()->IsOpen(); }, 200));
		CHECK(Book.Game->Sending()->Question()->Message() == 0x482 + CorneliussBook);
	};
	Send();
	Book.Answers(false);
	REQUIRE(0 < Book.Until(CanChoose, 200));
	CHECK(Book.Word(ClassicWord::FirstSent) == -1);
	Send();
	Book.Press(EPadButton::Up);
	Book.Press(EPadButton::Cross);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Sending() == nullptr; }, 600));
	CHECK(Book.Word(ClassicWord::FirstSent) == CorneliussBook);
	CHECK(Book.Game->Played().KeptFlags.Word(ClassicWord::FirstSent) == CorneliussBook);
	CHECK(Book.Plays().PlaysWhom() == CorneliussBook);

	Book.PassOver();
	REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
	constexpr uint16 Cornelius = 0x16;
	CHECK(Book.Her()->Character() == Cornelius);
	CHECK(Book.Plays().PlaysBook() == AtticBooks::LastBattles);
	// Made well as it begins, whatever was kept of them.
	CHECK(Book.Her()->Life() == Book.Her()->MostLife());
	CHECK(Book.Holds(ClassicHeld::Radar));
	CHECK(Book.Holds(ClassicHeld::ZoneMap));
	CHECK(0 <= Book.Until([&] { return 0 < Book.Plays().Cockpit()->BossGauge().Length(0); }, 600));
	CHECK_FALSE(Book.Plays().HasHome());
	CHECK_FALSE(Book.Plays().HasBattle());
	const int32 Steps = Book.Word(ClassicWord::BattlesSteps);
	Book.Step();
	CHECK(Book.Word(ClassicWord::BattlesSteps) == Steps + 1);

	REQUIRE(0 < Book.Until([&] { return !Book.ReadsTip() && Book.Her() != nullptr && Book.Her()->IsDead(); }, 20000));
	REQUIRE(0 < Book.Until([&] { return !Book.ReadsTip() && CanChoose(); }, 3000));
	CHECK(Book.Word(ClassicWord::FirstSent) == -1);
	CHECK(Book.Word(ClassicWord::BattlesWon) == 0);
	// The radar is there again.
	CHECK_FALSE(Book.Holds(ClassicHeld::Radar));
	CHECK(Book.Game->Played().Of(CorneliussBook, EWhen::Last).Her->Life == 1);
}

TEST_CASE("Won by the one it was meant for, one of Classic's last battles earns a trophy", "[Games][ClassicGame][ClassicEnds]")
{
	// The second of them, by Oswald.
	constexpr int32 Oswald = 3, Battle = 2;
	FEnds Book;
	FClassicPlayerKept Them = Strong();
	Them.Life = 9999;
	Them.LifeLevel = Them.StrengthLevel = 98;
	Book.ComeToLast(Battle - 1, {1, -1, -1, -1, -1}, Them);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Sending() != nullptr && Book.Game->Sending()->CanChoose(); }));
	while (Book.Game->Sending()->StandsOn() != Oswald) { Book.Press(EPadButton::Down); }
	Book.Press(EPadButton::Cross);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Sending()->Question() != nullptr && Book.Game->Sending()->Question()->IsOpen(); }, 200));
	if (Book.Game->Sending()->Question()->Chosen() != FClassicYesNo::EChoice::Yes) { Book.Press(EPadButton::Up); }
	Book.Press(EPadButton::Cross);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Sending() == nullptr; }, 600));
	Book.PassOver();
	REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
	CHECK(Book.Game->Stage().World()->Area != 0);
	const auto Won = [&] { return Book.Word(ClassicWord::BattlesWon) == Battle; };
	for (int32 Turns = 0; Turns < 60 && !Won(); ++Turns)
	{
		if (Book.ReadsTip()) { continue; }
		for (const auto& Each : Book.Game->Stage().World()->Actors())
		{
			const FClassicFoe* const Foe = Each->AsCharacter() != nullptr ? Each->AsCharacter()->AsFoe() : nullptr;
			if (Foe != nullptr && Foe->WhoseSide() == EClassicTeam::Foe) { const_cast<FClassicFoe*>(Foe)->HaveLife(Foe->MostLife(), 0); }
		}
		(void)Book.Until(Won, 60);
	}
	REQUIRE(Won());
	Book.Step();
	const FTrophyRecord& Earned = Book.Saves.Trophies(EArchiveSet::Classic);
	CHECK(Earned.When(Trophy::Beast + Battle - 1));
	CHECK(Earned.Count() == 1);
}

TEST_CASE("Nobody is sent to two of Classic's last battles", "[Games][ClassicGame][ClassicEnds]")
{
	FEnds Book;
	Book.ComeToLast(1, {GwendolynsBook, -1, -1, -1, -1}, Strong());
	REQUIRE(0 < Book.Until([&] { return Book.Game->Sending() != nullptr && Book.Game->Sending()->CanChoose(); }));
	CHECK(Book.Word(ClassicWord::Chapter) == 2);
	Book.Press(EPadButton::Cross);
	CHECK(Book.Game->Sending()->Question() == nullptr);
	CHECK(Book.Game->Sending()->CanChoose());
	// The guard's button of whoever is played is told of once they are sent.
	CHECK(Book.Plays().PlaysWhom() == GwendolynsBook);
}

TEST_CASE("Classic's last book ends in the room when the wrong ones were sent", "[Games][ClassicGame][ClassicEnds]")
{
	FEnds Book;
	Book.ComeToLast(5, {0, 1, 2, 3, 4}, Strong());
	Book.PassOver();
	// What was found last is read; left, it is asked.
	constexpr int32 SaysFound = 0x3CA + 29;
	REQUIRE(0 < Book.Until([&] { return Book.Windows().Line() != nullptr && Book.Windows().Line()->Shown() == SaysFound; }));
	REQUIRE(0 < Book.Until([&] { return 0 < Book.Sprites(Presentation::ClassicViews::ArchiveTable); }, 600));
	for (int32 Each = 0; Each < 240; ++Each) { Book.Step(); }
	CHECK(0 < Book.Sprites(Presentation::ClassicViews::ArchiveTable));
	// The line that told of it is not seen over the text, and has the rest of its time after it.
	CHECK(Book.Windows().Line() != nullptr);
	CHECK(Book.Windows().Question() == nullptr);
	Book.Press(EPadButton::Circle);
	REQUIRE(0 < Book.Until([&] { return Book.Asks(AsksToSave); }, 600));
	CHECK(Book.Word(ClassicWord::BattlesWon) == 6);
	CHECK_FALSE(Book.Flags().Bit(ClassicBit::RightOrder));
	Book.Answers(false);
	REQUIRE(0 < Book.Until([&] { return Book.Saves.Trophies(EArchiveSet::Classic).Count() != 0; }, 600));
	CHECK(Book.Saves.Trophies(EArchiveSet::Classic).Count() == 1);
	CHECK(Book.Saves.Trophies(EArchiveSet::Classic).When(Trophy::Armageddon));
	REQUIRE(0 < Book.Until([&] { return Book.Game->Plays() == nullptr; }, 600));
	REQUIRE(0 < Book.Until([&] { return Book.Does(AliceDoes::Free); }));
	// Opened again it is begun anew.
	Book.Game->OpenBook(AtticBooks::LastBattles);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Plays() != nullptr; }, 600));
	CHECK(Book.Word(ClassicWord::BattlesWon) == -1);
	CHECK(Book.Word(ClassicWord::FirstSent) == -1);
}

TEST_CASE("Classic's staff roll goes by after the right end, and the title comes after it", "[Games][ClassicGame][ClassicEnds]")
{
	const bool bLeaves = GENERATE(true, false);
	FEnds Book;
	Book.ComeToLast(5, {1, 3, 2, 4, 0}, Strong());
	Book.PassOver();
	const auto Roll = [&] { return Book.Game->StaffRoll(); };
	REQUIRE(0 < Book.Until([&] { return Roll() != nullptr; }, 6000));
	CHECK(Book.Game->Played().BooksTold == FClassicSave::Books - 1);
	CHECK(Book.Flags().Bit(ClassicBit::AllBooks));
	CHECK(Book.Flags().Bit(ClassicBit::RightOrder));
	CHECK(Book.Plays().PlaysBook() == AtticBooks::Endings);
	for (int32 Each = 0; Each < 60; ++Each) { Book.Step(); }
	REQUIRE(Roll() != nullptr);
	CHECK(0 < Book.Sprites(Presentation::ClassicViews::Lines));
	CHECK(Roll()->Holds());
	CHECK_FALSE(Book.Game->Stage().IsDark());
	if (bLeaves)
	{
		Book.Press(EPadButton::Options);
		CHECK(Book.Game->Stage().Question() == nullptr);
		REQUIRE(0 < Book.Until([&] { return Roll() == nullptr; }, 200));
	}
	else
	{
		REQUIRE(0 < Book.Until([&] { return Roll()->Tells() == FClassicStaffRoll::ETells::NamesOver; }, 60000));
		REQUIRE(0 < Book.Until([&] { return Roll()->Tells() == FClassicStaffRoll::ETells::Stands; }, 4000));
		// What comes after it is played, though all before it was passed over; and has the last word go.
		REQUIRE(0 < Book.Until([&] { return Book.Game->Stage().Playing() != nullptr && Book.Game->Stage().Playing()->IsPlaying(); }, 600));
		REQUIRE(0 < Book.Until([&] { return Roll() == nullptr; }, 30000));
	}
	REQUIRE(0 < Book.Until([&] { return Book.Asks(AsksToSave); }, 30000));
	CHECK(Book.Word(ClassicWord::BattlesWon) == 6);
	const FTrophyRecord& Earned = Book.Saves.Trophies(EArchiveSet::Classic);
	CHECK(Earned.When(Trophy::Armageddon));
	CHECK(Earned.When(Trophy::Rebirth));
	CHECK_FALSE(Earned.When(Trophy::Future));
	CHECK_FALSE(Earned.When(ClassicTrophy::LastBook));
	// The coin is given in what comes after the names.
	CHECK(Earned.When(Trophy::Coin).has_value() == !bLeaves);
	Book.Answers(true);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Offered() != nullptr && Book.Game->Offered()->CanChoose(); }, 200));
	Book.Press(EPadButton::Circle);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Offered()->Question() != nullptr && Book.Game->Offered()->Question()->IsOpen(); }, 200));
	if (Book.Game->Offered()->Question()->Chosen() != FClassicYesNo::EChoice::Yes) { Book.Press(EPadButton::Up); }
	Book.Press(EPadButton::Cross);
	REQUIRE(0 < Book.Until([&] { return Book.Asks(AsksToGoOn); }, 200));
	Book.Answers(bLeaves);
	// Whether the game goes on or not, its own title comes.
	REQUIRE(0 < Book.Until([&] { return Book.Game->Title() != nullptr; }, 200));
	CHECK_FALSE(Book.Game->LeftFor());
	// Each of the last battles has been saved on its own, to go on with in the room.
	const auto Kept = Book.Saves.Classic().Latest();
	REQUIRE_FALSE(Kept.empty());
	CHECK(Kept.front().As == ESavedAs::OnItsOwn);
	CHECK(Kept.front().Game->Flags.Word(ClassicWord::BattlesWon) == 6);
	CHECK_FALSE(Book.Saves.Classic().Aside(Kept.front().Number).Book);
	CHECK(Book.Game->Plays() == nullptr);
	CHECK(Book.Game->Interface().Question() == nullptr);
}

TEST_CASE("What Classic's last books ask of all that was seen is remembered", "[Simulation][ClassicEnds]")
{
	FClassicFlags Flags;
	CHECK_FALSE(Flags.TellRightOrder());
	constexpr std::array<int32, ClassicWord::Battles> Meant{1, 3, 2, 4, 0};
	for (std::size_t Battle = 0; Battle < Meant.size(); ++Battle) { Flags.SetWord(ClassicWord::FirstSent + static_cast<int32>(Battle), Meant[Battle]); }
	CHECK(Flags.AreSentInOrder());
	CHECK_FALSE(Flags.Bit(ClassicBit::RightOrder));
	CHECK(Flags.TellRightOrder());
	CHECK(Flags.Bit(ClassicBit::RightOrder));

	for (int32 Scene = 0; Scene < ClassicBit::LastScenesCount; ++Scene)
	{
		CHECK_FALSE(Flags.TellAllSeen());
		Flags.SetBit(ClassicBit::LastScenes + Scene, true);
	}
	CHECK(Flags.TellAllSeen());
	CHECK(Flags.Bit(ClassicBit::Ended));
	Flags.SetBit(ClassicBit::LastScenes, false);
	CHECK(Flags.TellAllSeen());

	CHECK_FALSE(Flags.HasAllTexts());
	for (int32 Text = ClassicBit::FirstText; Text <= ClassicBit::LastText; ++Text) { Flags.SetBit(Text, Text != ClassicBit::NoText); }
	CHECK(Flags.HasAllTexts());

	// The last of all has no words of its own: the ones after the sixth book's are another's.
	Flags.Tell(0, 3, 4);
	Flags.Tell(AtticBooks::Endings, 1, 2);
	CHECK(Flags.Word(ClassicWord::Chapter) == 1);
	CHECK(Flags.Word(ClassicWord::FirstAct) == 4);
	CHECK(Flags.Word(ClassicWord::FarthestAct) == 4);
	Flags.BeginAnew(0);
	CHECK(Flags.Word(ClassicWord::FirstAct) == 0);
	CHECK(Flags.Word(ClassicWord::FarthestAct) == 4);
}

#include "Games/ClassicChapter.h"
#include "Presentation/Classic/ClassicBookPlate.h"
#include "Presentation/Classic/ClassicCockpit.h"
#include "Presentation/Classic/ClassicStatusBoard.h"
#include "Simulation/Classic/ClassicItemActors.h"

#include "Support/ClassicBook.h"

#include <algorithm>
#include <cmath>

using namespace Psypher;
using namespace Psypher::Simulation;
using namespace Psypher::Tests;

namespace
{
	/** The first zone in which she fights, of the first chapter. */
	constexpr std::string_view FirstBattles = "A1_3S.ZLD";
	/** What its first stage says as it begins, among the interface's words. */
	constexpr int32 FirstStagesLine = 0x42E;
	constexpr int32 LayerOfHers = 5;
}

TEST_CASE("A Classic battle is fought, won and reckoned, and a door leads on to the next", "[Games][ClassicGame][ClassicChapter]")
{
	FBook Book;
	Book.Open(FirstBattles, 1, Strong(), 1, 3);
	REQUIRE(Book.Plays().PlaysBook() == GwendolynsBook);
	REQUIRE(Book.Stage() == 1);
	REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
	CHECK(Book.Her()->StrengthLevel() == 60);
	CHECK(Book.Her()->Picture.Sprite.DisplayList == Book.Game->Stage().World()->GroundLayer + LayerOfHers);
	REQUIRE(Book.Windows().Line() != nullptr);
	CHECK(Book.Windows().Line()->Shown() == FirstStagesLine);
	// The time it takes counts from here on, and is told once the battle's own clock begins.
	const auto Clock = [&Book] { return Book.Plays().Cockpit()->BattleClock().Text(); };
	CHECK(Clock().empty());
	REQUIRE(0 < Book.Until([&] { return Book.Plays().Round()->Left() == 3; }));
	CHECK(Clock().starts_with("00:00:"));
	CHECK(Book.Plays().HasBattle());
	CHECK_FALSE(Book.Plays().HasHome());
	CHECK(Book.Game->Played().Flags.Word(ClassicWord::Chapter) == 1);
	CHECK(Book.Game->Played().Flags.Word(ClassicWord::Act) == 3);

	// What is seen of the area is 800 by 448 about the view's middle, as the zoom has it, whatever the screen.
	const FClassicWorld& World = *Book.Game->Stage().World();
	REQUIRE(World.IsOutOfSight);
	const auto IsUnseen = [&World](float X, float Y)
	{
		const std::array<float, 2> At{X / World.Zoom + World.View[0], Y / World.Zoom + World.View[1]};
		return World.IsOutOfSight({At[0] - 1.0f, At[1] - 1.0f, At[0] + 1.0f, At[1] + 1.0f});
	};
	CHECK_FALSE(IsUnseen(0.0f, 0.0f));
	for (const float Way : {-1.0f, 1.0f})
	{
		CHECK_FALSE(IsUnseen(Way * 395.0f, 0.0f));
		CHECK(IsUnseen(Way * 405.0f, 0.0f));
		CHECK_FALSE(IsUnseen(0.0f, Way * 219.0f));
		CHECK(IsUnseen(0.0f, Way * 229.0f));
	}

	using EFigures = Presentation::FClassicHerGauge::EFigures;
	REQUIRE(Book.Plays().Cockpit() != nullptr);
	const Presentation::FClassicHerGauge& Gauge = Book.Plays().Cockpit()->HerGauge();
	CHECK(Gauge.Says(EFigures::StrengthLevel).Text() == "61");
	CHECK(std::stoi(Gauge.Says(EFigures::Life).Text()) == Book.Her()->Life());

	const FClassicZone& Zone = Book.Plays().Walk()->Zone();
	const FZoneDoor& Door = Zone.Find(1)->Doors.front();
	REQUIRE(Door.To.has_value());
	REQUIRE(Door.To->Stage == 2);

	Book.Fight();
	CHECK(Book.bChained);
	CHECK(Book.bRose);
	CHECK(Book.bTold);
	// Her steps and her blade are heard as her drawing goes on, and what it meets.
	constexpr int64 StepOfHers = 3, Blade = 0x35, FirstSwing = 0x39, Death = 0xF8;
	for (const int64 Sound : {StepOfHers, Blade, FirstSwing}) { CHECK(Book.Heard.contains(Sound)); }
	for (const int64 Each : Book.Heard) { UNSCOPED_INFO(Each); }
	CHECK(Book.Heard.contains(Death));
	REQUIRE(Book.Plays().Score().has_value());
	const FClassicScore Score = *Book.Plays().Score();
	CHECK(Score.FromBefore == 0);
	CHECK(0 < Score.ForTime);
	CHECK(0 < Score.ForWounds);
	CHECK(Score.Whole == Score.ForTime + Score.ForWounds);
	CHECK_FALSE(Book.Plays().HasBattle());
	FClassicZonePlace Now;
	Book.Plays().Walk()->Keep(Now);
	CHECK(Now.Won == 1u << 1);
	CHECK(Now.Best == (Score.Rank == 0 ? Now.Won : 0u));
	// What its rank brings has come in one chest of the battle's.
	Book.Step();
	const FZoneStage& Fought = *Book.Plays().Walk()->Zone().Find(1);
	const bool bBrings = std::ranges::any_of(Fought.Rewards, [&](const FZoneStage::FReward& Each)
	{
		return Each.IsGivenAt(Score.Rank) && 0 < Each.Item && 0 < Each.Count;
	});
	const auto Chests = std::ranges::count_if(Book.Game->Stage().World()->Actors(), [](const auto& Each)
	{
		const FClassicCharacter* Is = Each->AsCharacter();
		return Is != nullptr && Is->IsChest() && static_cast<const FClassicChest*>(Is)->IsWon();
	});
	CHECK(bBrings);
	CHECK(Chests == 1);
	const int32 Life = Book.Her()->Life();

	const uint32 Entries = Book.Game->Entries();
	REQUIRE(0 <= Book.Until([&] { return Book.GoesTo(Door.X, 10.0f); }));
	// The way up held shows the map; taken, she goes.
	Book.Pad = {};
	Book.Pad.Hold(EPadButton::Up);
	for (int32 Each = 0; Each < 30; ++Each) { Book.Step(); }
	CHECK(Book.Plays().Walk()->ShowsMap());
	Book.Press(EPadButton::Cross);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Entries() != Entries; }, 600));
	Book.Pad = {};
	CHECK(Book.Stage() == 2);
	REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
	CHECK(Book.Her()->Life() == Life);
	REQUIRE(0 < Book.Until([&] { return Book.Plays().Round()->Left() == 2; }));
	CHECK(Book.Plays().HasBattle());
	// The one behind her stays won.
	CHECK(Book.Plays().Walk()->IsWon(*Book.Plays().Walk()->Zone().Find(1)));

	// As she went on her game was saved on its own: from the title she is back on the stage she had won, and stays there.
	const FClassicSaves& Saves = Book.Saves.Classic();
	REQUIRE(Saves.Latest().size() == 1);
	CHECK(Saves.Latest().front().As == ESavedAs::OnItsOwn);
	CHECK(Saves.Aside(Saves.Latest().front().Number).Book == GwendolynsBook);
	Book.OpenMenu();
	(void)Book.ToList(Presentation::FClassicTitle::EItem::Continue);
	Book.Press(EPadButton::Cross);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Plays() != nullptr && Book.Her() != nullptr && Book.IsClear(); }));
	CHECK(Book.Stage() == 1);
	CHECK(Book.IsWon());
	CHECK(Book.Her()->Life() == Life);
	const uint32 Come = Book.Game->Entries();
	for (int32 Each = 0; Each < 300; ++Each) { Book.Step(); }
	CHECK(Book.Game->Entries() == Come);
	CHECK(Saves.Latest().size() == 1);
}

TEST_CASE("Her gauge tells how much of the next level of her life and of her strength she has", "[Games][ClassicGame][ClassicChapter]")
{
	// The second level of either is reached at 60, the third at 190, the fourth at 340.
	FClassicPlayerKept Her;
	Her.Life = 10;
	Her.LifeLevel = 1;
	Her.LifeExperience = 125;
	Her.StrengthLevel = 2;
	Her.Experience = 220;
	FBook Book;
	Book.Open(FirstBattles, 1, Her, 1, 3);
	REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
	using Presentation::FClassicHerGauge;
	const FClassicHerGauge& Gauge = Book.Plays().Cockpit()->HerGauge();
	CHECK(Gauge.Says(FClassicHerGauge::LifeLevel).Text() == "2");
	CHECK(Gauge.Says(FClassicHerGauge::StrengthLevel).Text() == "3");
	CHECK(std::abs(Gauge.FullOf(FClassicHerGauge::LifeLevelBar) - 0.5f) < 0.001f);
	CHECK(std::abs(Gauge.FullOf(FClassicHerGauge::StrengthLevelBar) - 0.2f) < 0.001f);
}

TEST_CASE("Where a Classic battle was won others are there now and then as she comes again", "[Games][ClassicGame][ClassicChapter]")
{
	FBook Book;
	Book.Game->Played().Of(GwendolynsBook, EWhen::Last).At.Won = ~0u;
	Book.Open(FirstBattles, 1, Strong(), 1, 3);
	int32 Quiet = 0, Met = 0;
	for (int32 Times = 0; Times < 12 && (Quiet == 0 || Met == 0); ++Times)
	{
		REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
		REQUIRE(Book.IsWon());
		++(Book.Plays().Round()->Left() == 0 ? Quiet : Met);
		// Nothing keeps her there, whoever is about.
		const uint32 Entries = Book.Game->Entries();
		REQUIRE(0 <= Book.Until([&] { return Book.GoesTo(Book.Plays().Walk()->Now().Doors.front().X, 10.0f); }));
		Book.Pad = {};
		Book.Pad.Hold(EPadButton::Up);
		for (int32 Each = 0; Each < 30; ++Each) { Book.Step(); }
		Book.Press(EPadButton::Cross);
		REQUIRE(0 < Book.Until([&] { return Book.Game->Entries() != Entries; }, 600));
		Book.Pad = {};
	}
	CHECK(0 < Quiet);
	CHECK(0 < Met);
}

TEST_CASE("The Classic books of the others are played by whose they are", "[Games][ClassicGame][ClassicChapter]")
{
	struct FTheirs { int32 Book; std::string_view File; uint16 Character; };
	for (const auto& [Number, File, Character] : {FTheirs{1, "B1_3S.ZLD", 0x16}, FTheirs{2, "C1_3S.ZLD", 0x1F}, FTheirs{3, "D1_3S.ZLD", 0x37}, FTheirs{4, "E1_3S.ZLD", 0x42}})
	{
		INFO(File);
		FBook Book;
		Book.Keep(Number, File, 1, Strong(), 1, 3);
		Book.Game->OpenBook(Number);
		REQUIRE(0 < Book.Until([&] { return Book.Game->Plays() != nullptr; }));
		REQUIRE(Book.Plays().PlaysBook() == Number);
		REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
		CHECK(Book.Her()->Character() == Character);
		CHECK(Book.Her()->Picture.Sprite.Set != nullptr);
		REQUIRE(0 < Book.Until([&] { return 0 < Book.Plays().Round()->Left(); }));
		Book.Fight();
		CHECK(Book.bTold);
	}
}

TEST_CASE("Fallen in a Classic battle she stands before it once more", "[Games][ClassicGame][ClassicChapter]")
{
	FBook Book;
	Book.Open(FirstBattles, 1, Weak(), 1, 3);
	REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
	for (int32 Falls = 0; Falls < 2; ++Falls)
	{
		// Hardly alive, she has a little of her life again.
		CHECK(Book.Her()->Life() == Book.Her()->MostLife() * 3 / 10);
		const uint32 Entries = Book.Game->Entries();
		REQUIRE(0 < Book.Until([&] { return !Book.ReadsTip() && Book.Her() != nullptr && Book.Her()->IsDead(); }, 12000));
		if (Falls == 0)
		{
			// The first time it is explained in the dark, and she waits there until it was read.
			REQUIRE(0 < Book.Until([&] { return Book.Plays().FirstTold().Line() != nullptr; }, 600));
			CHECK(Book.Plays().FirstTold().Line()->Shown() == 10);
			CHECK(Book.Plays().HoldsPad());
			for (int32 Each = 0; Each < 100; ++Each) { Book.Step(); }
			CHECK(Book.Game->Entries() == Entries);
			Book.Press(EPadButton::Options);
			CHECK(Book.Game->Paused() == nullptr);
			Book.Press(EPadButton::Cross);
		}
		REQUIRE(0 < Book.Until([&] { return Book.Game->Entries() != Entries; }));
		CHECK(Book.Stage() == 1);
		CHECK_FALSE(Book.IsWon());
		REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
		REQUIRE(0 < Book.Until([&] { return Book.Plays().Round()->Left() == 3; }));
	}
}

TEST_CASE("A Classic battle is begun again from the pause menu", "[Games][ClassicGame][ClassicChapter]")
{
	using Presentation::FClassicPause;
	FBook Book;
	Book.Open(FirstBattles, 1, Strong(), 1, 3);
	REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
	// The picture is seen through water yet: until that is gone nothing is opened.
	CHECK_FALSE(Book.IsClear());
	for (const EPadButton Button : {EPadButton::Options, EPadButton::Triangle, EPadButton::R2, EPadButton::L2}) { Book.Press(Button); }
	CHECK(Book.Game->Paused() == nullptr);
	CHECK(Book.Game->Board() == nullptr);
	CHECK(Book.Her()->Ring().IsShut());
	CHECK(Book.Her()->SpellRing().IsShut());
	REQUIRE(0 < Book.Until([&] { return Book.IsClear(); }, 200));
	const int32 Taken = Book.Plays().Round()->StepsTaken();
	CHECK(59 <= Taken);
	CHECK(Taken <= 62);
	Book.Press(EPadButton::Options);
	REQUIRE(Book.Game->Paused() != nullptr);
	REQUIRE(0 <= Book.Until([&] { return Book.Game->Paused()->CanChoose(); }, 200));
	// The clock stands.
	CHECK(Book.Plays().Round()->StepsTaken() <= Taken + 1);
	REQUIRE(Book.Game->Paused()->Chosen() == FClassicPause::ERow::Again);
	const uint32 Entries = Book.Game->Entries();
	Book.Press(EPadButton::Cross);
	REQUIRE(0 <= Book.Until([&] { return Book.Game->Paused() != nullptr && Book.Game->Paused()->Question() != nullptr && Book.Game->Paused()->Question()->IsOpen(); }, 200));
	if (Book.Game->Paused()->Question()->Chosen() != Presentation::FClassicYesNo::EChoice::Yes) { Book.Press(EPadButton::Up); }
	Book.Press(EPadButton::Cross);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Entries() != Entries; }, 600));
	REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
	CHECK(Book.Plays().Round()->StepsTaken() < 5);
}

TEST_CASE("How she stands is told on a board of its own, in play and in the pause menu", "[Games][ClassicGame][ClassicChapter]")
{
	constexpr uint16 Apple = 1, Ring = 76;
	constexpr int32 SlidesFor = 34;
	constexpr uint32 BoardView = 0x2F, FiguresView = 0x30, WornView = 0x37;
	FBook Book;
	FClassicPlayerKept Kept = Strong();
	REQUIRE(Kept.Bags.Add(8));
	FClassicCarried Worn = *FClassicCarried::Of(Ring);
	Worn.bWorn = true;
	REQUIRE(Kept.Bags.Put(*FClassicCarried::Of(Apple)));
	REQUIRE(Kept.Bags.Put(Worn));
	Kept.Purse.Set(2, 7);
	Kept.LifeLevel = 98;
	Book.Open(FirstBattles, 1, Kept, 1, 3);
	REQUIRE(0 < Book.Until([&] { return Book.IsFighting() && Book.IsClear(); }));
	const auto Board = [&] { return Book.Game->Board(); };
	const auto Played = [&] { return Book.Game->Played().StepsOf[GwendolynsBook]; };
	CHECK(0 < Played());
	CHECK(Book.Game->Played().KeptFlags.Word(ClassicWord::FirstArea + GwendolynsBook) != 0);

	Book.Press(EPadButton::L2);
	REQUIRE(Board() != nullptr);
	REQUIRE(0 < Book.Until([&] { return Board()->HoldsAll(); }, 4));
	const int32 Fought = Book.Plays().Round()->StepsTaken();
	const uint64 Before = Played();
	const float At = Book.Her()->Place[0];
	Book.Pad.Hold(EPadButton::Right);
	CHECK(0 < Book.Until([&] { return Board()->IsOpen(); }, SlidesFor));
	for (int32 Each = 0; Each < 30; ++Each) { Book.Step(); }
	Book.Pad = {};
	// All stands but the time she is played.
	CHECK(Book.Plays().Round()->StepsTaken() == Fought);
	CHECK(Book.Her()->Place[0] == At);
	CHECK(Before + 30 < Played());

	const std::vector<std::string> Told = Board()->Told();
	REQUIRE(Told.size() == 21);
	CHECK(Told[0] == "99");
	CHECK(Told[1] == Presentation::ClassicNumberText("%04d/", Book.Her()->Life()) + Presentation::ClassicNumberText("%04d", Book.Her()->MostLife()));
	// At the last level nothing is left to learn.
	CHECK(Told[2] == "-----");
	CHECK(Told[4] == "61");
	CHECK(Told[6] == Presentation::ClassicNumberText("%05d", *Book.Her()->LeftToLearn(false)));
	CHECK(Told[9] == Presentation::ClassicTimeText(Played(), 2));
	CHECK(Told[10] == Presentation::ClassicNumberText("%06dG", 7 * FClassicPurse::WorthOf(2)));
	CHECK(Told[16] == "*007");
	CHECK_FALSE(Board()->Wears().empty());
	// The ground, her name, five coins and she herself; and what she wears.
	CHECK(8 <= Book.Sprites(BoardView));
	CHECK(100 < Book.Sprites(FiguresView));
	CHECK(1 <= Book.Sprites(WornView));

	Book.Press(EPadButton::Circle);
	CHECK(0 < Book.Until([&] { return Board() == nullptr; }, SlidesFor));
	for (int32 Each = 0; Each < 10; ++Each) { Book.Step(); }
	CHECK(Fought < Book.Plays().Round()->StepsTaken());

	Book.Press(EPadButton::Options);
	REQUIRE(Book.Game->Paused() != nullptr);
	REQUIRE(0 <= Book.Until([&] { return Book.Game->Paused()->CanChoose(); }, 200));
	const uint64 Paused = Played();
	for (int32 Each = 0; Each < 10; ++Each) { Book.Step(); }
	CHECK(Played() == Paused);
	Book.Press(EPadButton::TouchPad);
	REQUIRE(Book.Game->Paused()->Board() != nullptr);
	CHECK(0 < Book.Until([&] { return Book.Game->Paused()->Board()->IsOpen(); }, SlidesFor));
	CHECK(Paused < Played());
	Book.Press(EPadButton::TouchPad);
	CHECK(0 < Book.Until([&] { return Book.Game->Paused()->CanChoose(); }, SlidesFor));
	CHECK(Book.Game->Paused()->Board() == nullptr);
}

TEST_CASE("The plate of a book tells how far its character has come and where", "[Games][ClassicGame][ClassicChapter]")
{
	using Presentation::FClassicBookPlate;
	FBook Book;
	FClassicPlayerKept Kept = Strong();
	Kept.LifeLevel = 11;
	Kept.Purse.Set(0, 3);
	FClassicSave& Game = Book.Game->Played();
	constexpr int32 Chapter = 2, Act = 3, Area = 4;
	const bool bBegun = GENERATE(true, false);
	if (bBegun)
	{
		Game.KeptFlags.Tell(GwendolynsBook, Chapter, Act);
		Game.KeptFlags.SetWord(ClassicWord::FirstArea + GwendolynsBook, Area);
		Game.StepsOf[GwendolynsBook] = 60 * 60 * 60 * 2;
	}
	Book.Keep(GwendolynsBook, FirstBattles, 1, Kept, Chapter, Act);
	Book.Pad.Hold(EPadButton::Right);
	REQUIRE(0 < Book.Until([&] { return Book.Windows().BookPlate() != nullptr; }));
	const FClassicBookPlate& Plate = *Book.Windows().BookPlate();
	CHECK(Plate.Numbers() == std::vector<std::string>{"12", "61", Presentation::ClassicNumberText("%06dG", 3 * FClassicPurse::WorthOf(0)),
		bBegun ? "02:00:07" : "00:00:00"});
	const std::array<int32, 2> Lines = bBegun ? std::array<int32, 2>{0x4B2, 0x4E0} : std::array<int32, 2>{0, 0};
	CHECK(Plate.LinesTold() == Lines);

	CHECK(FClassicBookPlate::AreaLine(Area, 1) == 0x84C);
	CHECK(FClassicBookPlate::AreaLine(Area, 4) == 0x84C);
	CHECK(FClassicBookPlate::AreaLine(9, 0) == 0);
	CHECK(FClassicBookPlate::AreaLine(0x13, 0) == 0x4EE);
	CHECK(FClassicBookPlate::AreaLine(0x1F, 0) == 0x4EF);
	CHECK(FClassicBookPlate::AreaLine(0x2D, 0) == 0x4F8);
}

TEST_CASE("From home the Classic game's world map leads on, or back", "[Games][ClassicGame][ClassicChapter]")
{
	const bool bGoes = GENERATE(true, false);
	FBook Book;
	// The first chapter's home and the way out of it.
	Book.Open("A1_1H.ZLD", 2, Strong(), 1, 1);
	const auto Map = [&] { return Book.Plays().WorldMap(); };
	REQUIRE(0 < Book.Until([&] { return Map() != nullptr && Map()->CanChoose(); }, 600));
	constexpr int32 Goal = 3;
	CHECK(Map()->StandsOn() == Goal);
	CHECK(Map()->IsOpen());
	CHECK(10 < Book.Drawn);
	// Nobody fights here.
	CHECK(Book.Plays().IsPeaceful());
	// Nowhere else can she go yet.
	Book.Press(EPadButton::Up);
	CHECK(Map()->StandsOn() == 2);
	CHECK_FALSE(Map()->IsOpen());
	Book.Press(EPadButton::Cross);
	for (int32 Each = 0; Each < 60; ++Each) { Book.Step(); }
	CHECK(Map()->CanChoose());
	Book.Press(EPadButton::Left);
	Book.Press(EPadButton::Down);
	Book.Press(EPadButton::Down);
	REQUIRE(Map()->StandsOn() == Goal);
	const uint32 Entries = Book.Game->Entries();
	if (!bGoes)
	{
		Book.Press(EPadButton::Circle);
		REQUIRE(0 <= Book.Until([&] { return Map()->Question() != nullptr && Map()->Question()->IsOpen(); }, 200));
		if (Map()->Question()->Chosen() != Presentation::FClassicYesNo::EChoice::Yes) { Book.Press(EPadButton::Up); }
		Book.Press(EPadButton::Cross);
		REQUIRE(0 < Book.Until([&] { return Book.Game->Entries() != Entries; }, 600));
		CHECK(Book.Stage() == 1);
		CHECK(Book.Plays().IsPeaceful());
		return;
	}
	// From near she can still go back.
	Book.Press(EPadButton::Cross);
	REQUIRE(0 < Book.Until([&] { return Map()->IsNear(); }, 200));
	Book.Press(EPadButton::Circle);
	REQUIRE(Map()->CanChoose());
	for (int32 Each = 0; Each < 60; ++Each) { Book.Step(); }
	Book.Press(EPadButton::Cross);
	REQUIRE(0 < Book.Until([&] { return Map()->IsNear(); }, 200));
	Book.Press(EPadButton::Cross);
	// The chapter's next scenes.
	REQUIRE(0 < Book.Until([&] { return Book.Game->Stage().TellsStory(); }, 600));
	CHECK(Map() == nullptr);
}

TEST_CASE("Between two chapters the Classic game offers to be saved", "[Games][ClassicGame][ClassicChapter]")
{
	const bool bSaves = GENERATE(true, false);
	FBook Book;
	Book.Open("SAVEZONE.ZLD", std::nullopt, Strong(), 1, 1);
	constexpr int32 SaysWritten = 0x7C2;
	REQUIRE(0 < Book.Until([&] { return Book.AsksYes(); }));
	if (!bSaves) { Book.Press(EPadButton::Down); }
	Book.Press(EPadButton::Cross);
	const uint32 Entries = Book.Game->Entries();
	if (bSaves)
	{
		const auto Window = [&] { return Book.Game->Offered(); };
		REQUIRE(0 <= Book.Until([&] { return Window() != nullptr && Window()->CanChoose(); }, 200));
		Book.Press(EPadButton::Cross);
		REQUIRE(0 < Book.Until([&] { return Window()->Line() != nullptr && Window()->Line()->Shown() == SaysWritten; }, 400));
		Book.Press(EPadButton::Cross);
	}
	// On into the first chapter, by its card.
	REQUIRE(0 < Book.Until([&] { return Book.Game->Offered() == nullptr && Book.Game->Entries() != Entries; }, 600));
	REQUIRE(0 < Book.Until([&] { return Book.Game->Stage().Cover() != nullptr; }, 600));
	// Her home is where its script has it, not in the area of the stage before it.
	REQUIRE(0 < Book.Until([&] { return Book.Find("brigand") != nullptr; }, 600));
	constexpr float SellerAt = 5000.0f;
	CHECK(SellerAt < Book.Game->Stage().World()->Width);
	// The prologue is behind her: that is told of over the game.
	const FTrophyRecord& Earned = Book.Saves.Trophies(EArchiveSet::Classic);
	CHECK(Earned.Count() == 1);
	CHECK(Earned.When(Trophy::FirstTale));
	CHECK(0 <= Book.Until([&] { return Book.Game->Telling().Told() == Trophy::FirstTale; }, 60));
	CHECK(Book.Game->Telling().Waits().empty());
	const FClassicSave* const Saved = Book.Saves.Classic().At(0);
	REQUIRE((Saved != nullptr) == bSaves);
	// She has come to another zone, and has been saved there on her own.
	REQUIRE(0 <= Book.Until([&] { return !Book.Saves.Classic().Latest().empty() && Book.Saves.Classic().Latest().front().As == ESavedAs::OnItsOwn; }));
	CHECK(Book.Saves.Classic().Latest().front().Game->Of(GwendolynsBook, EWhen::Last).At.File == "A1_1H.ZLD");
	// It begins the chapter, and stays though nothing is won before the next.
	const std::size_t Kept = Book.Saves.Classic().Latest().size();
	REQUIRE_FALSE(Book.Saves.Classic().SaveOnItsOwn(Book.Game->Played(), GwendolynsBook, FGameSaves::Now(), false));
	CHECK(Book.Saves.Classic().Latest().size() == Kept + 1);
	if (!bSaves) { return; }
	const FClassicKept& Last = Saved->Of(GwendolynsBook, EWhen::Last);
	REQUIRE(Last.Her.has_value());
	CHECK(Last.Her->StrengthLevel == 60);
	CHECK(Last.At.File == "SAVEZONE.ZLD");
	CHECK(Last.Chapter == 1);
}

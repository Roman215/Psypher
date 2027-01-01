#include "Presentation/Interface/InterfaceLines.h"
#include "Simulation/Interface/Lessons.h"
#include "Simulation/Interface/PauseMenu.h"
#include "Simulation/Interface/PlayerPanel.h"
#include "Simulation/Interface/SkillScreen.h"
#include "Simulation/Interface/Tips.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Player/Skills.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

using namespace Psypher;
using namespace Psypher::Tests;
using Presentation::FLineFilling;

namespace
{
	/** The menu's view, and the foot's where each item is told. */
	constexpr int32 MenuView = 61, FootView = 62;
	/** The items' help lines, in their order. */
	constexpr std::size_t FirstHelpLine = 0x44;
	/** The first item's animations, and how far apart the items' are: coming in, resting, under the cursor; a barred one
	 * resting. */
	constexpr int32 FirstItem = 0x145, ItemAnimations = 13;
	constexpr int32 Resting = 1, Under = 4, BarredResting = 7;
	/** The list's step while it is gone over. */
	constexpr uint16 ChoosingStep = 1;

	std::size_t SpritesIn(const FPlay& Play, int32 View)
	{
		const auto& Items = Play.Frame.Views()[static_cast<std::size_t>(View)].Items;
		return static_cast<std::size_t>(std::ranges::count_if(Items, [](const Presentation::FDisplayItem& Item)
		{
			return std::holds_alternative<Presentation::FSpriteDrawItem>(Item);
		}));
	}

	int32 Shows(const FPauseMenu& Menu, int32 Item) { return Menu.Item(Item).Picture().Playing() - FirstItem - ItemAnimations * Item; }

	bool Choosing(const FPauseMenu& Menu) { return Menu.Running() && Menu.Sequence.Steps()[1] == ChoosingStep; }

	bool Told(const FPlay& Play, int32 Item)
	{
		return Play.Shown(FootView, Play.Lines[FirstHelpLine + static_cast<std::size_t>(Item)], EGameFont::B) == 1;
	}

	/** A line of the game's written once in a simple menu's view (font A), or at the foot (B). */
	bool Written(const FPlay& Play, std::size_t Line) { return Play.Shown(MenuView, Play.Lines[Line], EGameFont::A) == 1; }
	bool AtFoot(const FPlay& Play, std::size_t Line) { return Play.Shown(FootView, Play.Lines[Line], EGameFont::B) == 1; }

	/** The pause menu's list gone down to an item, which is taken. */
	void Take(FPlay& Play, int32 Item)
	{
		const FPauseMenu& Menu = Play.Screens().Pause;
		REQUIRE(Play.Until([&] { return Choosing(Menu); }));
		for (int32 Presses = 0; Presses < FPauseMenu::ItemCount && Menu.Choice() != Item; ++Presses)
		{
			Play.Tap(ELogicalInput::MenuDown);
		}
		REQUIRE(Menu.Choice() == Item);
		Play.Tap(ELogicalInput::MenuConfirm);
	}
}

TEST_CASE("The pause menu takes what stands over the stage away while it is up; her ring leaves her gauges", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1200.0f);
	constexpr int32 NumbersView = 44, StageView = 46, GaugesView = 49, Mulberry = 47;
	const std::array<float, 2> Place = Play.Player().Body.Motion.Position;
	REQUIRE(Play.Player().Objects->MakeWorldItem(Mulberry, 0, {Place[0] + 400.0f, Place[1] - 100.0f}, {0.0f, 0.0f}));
	Play.Run(160);
	const auto In = [&Play](int32 View) { return Play.Frame.Views()[static_cast<std::size_t>(View)].Items.size(); };
	const auto OnStage = [&In]
	{
		std::size_t Items = 0;
		for (int32 View = NumbersView; View < GaugesView; ++View) { Items += In(View); }
		return Items;
	};
	const auto Gauges = [&] { Play.Player().Stock += 1; Play.Run(1); return In(GaugesView); };
	REQUIRE(0 < Gauges());
	REQUIRE(Play.Named(StageView, Mulberry) == 1);

	Play.Run(1, {ELogicalInput::Pause});
	Play.Run(1);
	REQUIRE(Play.Screens().Held());
	for (int32 Frames = 0; Frames < 60; ++Frames)
	{
		CHECK(In(GaugesView) == 0);
		CHECK(OnStage() == 0);
		Play.Run(1);
	}
	REQUIRE(Play.Until([&] { return Choosing(Play.Screens().Pause); }));
	Play.Tap(ELogicalInput::MenuCancel);
	REQUIRE(Play.Until([&] { return !Play.Screens().Held(); }));
	CHECK(0 < Gauges());
	CHECK(Play.Named(StageView, Mulberry) == 1);

	Play.Run(1, {ELogicalInput::Triangle});
	REQUIRE(Play.Until([&] { return Play.Screens().Menu.Running(); }));
	REQUIRE(Play.Screens().Held());
	CHECK(0 < In(GaugesView));
	CHECK(OnStage() == 0);
}

TEST_CASE("The pause button opens the pause menu, whose list goes round, tells of each item, refuses a barred one and closes", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	const FPauseMenu& Menu = Play.Screens().Pause;
	Play.Run(60);
	REQUIRE(Menu.Closed());

	Play.Run(1, {ELogicalInput::Pause});
	CHECK(Menu.Step() == ScreenStep::Opening);
	REQUIRE(Play.Until([&] { return Choosing(Menu); }));
	const std::size_t Drawn = SpritesIn(Play, MenuView);
	CHECK(FPauseMenu::ItemCount < Drawn);
	// At rest there is no battle to retry; the rest stand open, the first under the cursor.
	for (int32 Item = 0; Item < FPauseMenu::ItemCount; ++Item)
	{
		CAPTURE(Item);
		CHECK(Menu.Item(Item).bBarred == (Item == FPauseMenu::Retry));
		CHECK(Shows(Menu, Item) == (Item == 0 ? Under : Item == FPauseMenu::Retry ? BarredResting : Resting));
	}
	CHECK(Told(Play, 0));

	// Down goes on and up back, round from either end, each item told as it comes under the cursor.
	Play.Tap(ELogicalInput::MenuDown);
	CHECK(Menu.Choice() == 1);
	CHECK(Told(Play, 1));
	CHECK_FALSE(Told(Play, 0));
	CHECK(Shows(Menu, 1) == Under);
	CHECK(Shows(Menu, 0) == Resting);
	Play.Tap(ELogicalInput::MenuUp);
	Play.Tap(ELogicalInput::MenuUp);
	CHECK(Menu.Choice() == FPauseMenu::System);
	CHECK(Told(Play, FPauseMenu::System));
	Play.Tap(ELogicalInput::MenuDown);
	Play.Tap(ELogicalInput::MenuDown);
	Play.Tap(ELogicalInput::MenuDown);
	CHECK(Menu.Choice() == FPauseMenu::Retry);

	// The barred retry is refused, and the list stays.
	Play.Tap(ELogicalInput::MenuConfirm);
	CHECK(Choosing(Menu));
	CHECK_FALSE(Menu.Item(FPauseMenu::Retry).bTaken);

	// Cancel closes it, and the stage plays on.
	Play.Tap(ELogicalInput::MenuCancel);
	REQUIRE(Play.Until([&] { return Menu.Closed(); }));
	CHECK(SpritesIn(Play, MenuView) + FPauseMenu::ItemCount < Drawn);

	// The pause button closes it as it opened it; and with the manager's mode past the five books' there is no way back.
	Play.Scene->Objects()->Settings().StageMode = 5;
	Play.Run(1, {ELogicalInput::Pause});
	REQUIRE(Play.Until([&] { return Choosing(Menu); }));
	CHECK(Menu.Choice() == 0);
	CHECK(Menu.Item(FPauseMenu::WayBack).bBarred);
	Play.Tap(ELogicalInput::Pause);
	CHECK(Play.Until([&] { return Menu.Closed(); }));
}

TEST_CASE("The pause menu's retry and way back list their items under a title, each told at the foot, and go back to the list unanswered", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	const FStageScreens& Screens = Play.Screens();
	const FPauseMenu& Pause = Screens.Pause;
	const FSimpleMenu &Retry = Screens.Retry, &WayBack = Screens.WayBack;
	Play.Run(60);
	// A battle begun in its delayed way may be retried.
	Play.Scene->Objects()->Objects().BattleDelayed = true;
	Play.Run(1, {ELogicalInput::Pause});
	Take(Play, FPauseMenu::Retry);
	REQUIRE(Play.Until([&] { return Retry.Running(); }));
	CHECK(Pause.Step() == FPauseMenu::FirstWay + FPauseMenu::Retry);

	// She came onto the rest stage from no other: the stage again alone, under its title, told at the foot.
	CHECK(Retry.ItemsShown() == 1);
	CHECK(Written(Play, 0x27A));
	CHECK(Written(Play, 0x61));
	CHECK_FALSE(Written(Play, 0x62));
	CHECK(AtFoot(Play, 0x63));
	CHECK(Retry.Item(0).WordsShown());
	CHECK(Retry.Item(0).Step() == FMenuItem::UnderCursor);
	Play.Tap(ELogicalInput::MenuDown);
	CHECK(Retry.Choice() == 0);

	// Its question answered no, the list again; cancelled, the pause menu's list with nothing answered.
	Play.Tap(ELogicalInput::MenuConfirm);
	REQUIRE_FALSE(Screens.Question.Closed());
	CHECK(Screens.Question.Message() == 0x79);
	Play.Run(1, {ELogicalInput::MenuDown});
	Play.Run(5);
	Play.Run(1, {ELogicalInput::MenuConfirm});
	REQUIRE(Play.Until([&] { return Retry.Running(); }));
	CHECK(Screens.Question.Answer() == FQuestionDialog::EAnswer::No);
	Play.Tap(ELogicalInput::MenuCancel);
	REQUIRE(Play.Until([&] { return Choosing(Pause); }));
	CHECK(Retry.Closed());
	CHECK(Pause.Choice() == FPauseMenu::Retry);
	CHECK(Pause.Answered() == FSimpleMenu::NoAnswer);
	CHECK_FALSE(Written(Play, 0x61));

	// The way back lists the world map and the base, each told; the pause button closes it as well.
	Take(Play, FPauseMenu::WayBack);
	REQUIRE(Play.Until([&] { return WayBack.Running(); }));
	CHECK(WayBack.ItemsShown() == 2);
	CHECK(Written(Play, 0x27B));
	CHECK(Written(Play, 0x69));
	CHECK(Written(Play, 0x6A));
	CHECK(AtFoot(Play, 0x6B));
	Play.Tap(ELogicalInput::MenuDown);
	CHECK(WayBack.Choice() == 1);
	CHECK(AtFoot(Play, 0x6C));
	CHECK(WayBack.Item(1).Step() == FMenuItem::UnderCursor);
	CHECK(WayBack.Item(0).Step() == ScreenStep::Running);
	Play.Tap(ELogicalInput::MenuDown);
	CHECK(WayBack.Choice() == 0);
	Play.Tap(ELogicalInput::Pause);
	REQUIRE(Play.Until([&] { return Choosing(Pause); }));
	CHECK(WayBack.Closed());
	Play.Tap(ELogicalInput::Pause);
	CHECK(Play.Until([&] { return Pause.Closed(); }));
}

TEST_CASE("The pause menu's skills fade to her tree and its equipment opens hers, the list back once each has gone", "[Games][Interface][Skills][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	const FStageScreens& Screens = Play.Screens();
	const FPauseMenu& Menu = Screens.Pause;
	Play.Run(60);
	Play.Run(1, {ELogicalInput::Pause});
	REQUIRE(Play.Until([&] { return Choosing(Menu); }));
	CHECK(SpritesIn(Play, FSkillScreen::TreeView) == 0);

	// Taken, the skills item fades the stage out, her tree opens and the list is put away behind it.
	Play.Run(1, {ELogicalInput::MenuConfirm});
	Play.Run(12);
	CHECK(Menu.Item(FPauseMenu::Skills).bTaken);
	CHECK(Screens.Skills != nullptr);
	CHECK_FALSE(Menu.Hidden());
	REQUIRE(Play.Until([&] { return Screens.Skills != nullptr && Screens.Skills->Running(); }));
	CHECK(Menu.Hidden());
	CHECK(Screens.PlayerPanel.Hidden());
	CHECK(0 < SpritesIn(Play, FSkillScreen::TreeView));
	CHECK(SpritesIn(Play, MenuView) < FPauseMenu::ItemCount);

	// Her tree closed, the list fades back in where it was, the item no longer taken.
	REQUIRE(Play.Until([&] { return Screens.Skills == nullptr; }, ELogicalInput::MenuCancel));
	REQUIRE(Play.Until([&] { return Choosing(Menu); }));
	CHECK_FALSE(Menu.Hidden());
	CHECK_FALSE(Screens.PlayerPanel.Hidden());
	CHECK(Menu.Choice() == FPauseMenu::Skills);
	CHECK_FALSE(Menu.Item(FPauseMenu::Skills).bTaken);
	CHECK(SpritesIn(Play, FSkillScreen::TreeView) == 0);

	// The equipment's screen opens over the stage with no fade, the list put away until it has closed.
	Play.Tap(ELogicalInput::MenuDown);
	Play.Tap(ELogicalInput::MenuConfirm);
	REQUIRE(Play.Until([&] { return Screens.Equip.Step() == FEquipScreen::AtPlaces; }));
	CHECK(Menu.Hidden());
	REQUIRE(Play.Until([&] { return Screens.Equip.Closed(); }, ELogicalInput::MenuCancel));
	REQUIRE(Play.Until([&] { return Choosing(Menu); }));
	CHECK_FALSE(Menu.Hidden());
	CHECK(Menu.Choice() == FPauseMenu::Equipment);
}

TEST_CASE("The player's panel comes in beside the pause menu: her figures, money, keys and book, and marks of what her tree would take", "[Games][Interface][Skills][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	FRefinedPlayer& Player = Play.Player();
	const FPlayerPanel& Panel = Play.Screens().PlayerPanel;
	const FPauseMenu& Menu = Play.Screens().Pause;
	Player.Inventory.Gold = 12345;
	Player.Stock = 54321;
	Player.SkillPoints = 678;
	REQUIRE(0 <= Player.StoreItem(ItemNumber::ChestKey, 0));
	// A learned skill that goes higher, and an ability her tree has shown open.
	int32 Raised = 0;
	while (Skills::MaxLevel(Raised) < 2)
	{
		++Raised;
	}
	Player.Progress.Acquired.Indexed[static_cast<std::size_t>(Raised)] = 1;
	constexpr int32 FirstAbility = 110, AbilitiesLesson = 7;
	Player.Progress.AbilityMarks[FirstAbility] = 1;
	Play.Run(60);

	Play.Run(1, {ELogicalInput::Pause});
	CHECK(Panel.Step() == ScreenStep::Opening);
	CHECK_FALSE(Panel.WordsShown());
	REQUIRE(Play.Until([&] { return Choosing(Menu); }));
	REQUIRE(Panel.Running());
	CHECK(Panel.WordsShown());
	// Her plates at rest, in Gwendolyn's colours.
	for (int32 Plate = 0; Plate < FPlayerPanel::PlateCount; ++Plate)
	{
		CHECK(Panel.Plate(Plate).Playing() == 0x2D2 + 3 * Plate);
	}
	const FPlayerFigures Told = FPlayerPanel::Tell(Player);
	CHECK(Told.Level == static_cast<float>(Player.Level() + 1));
	CHECK(Told.Gold == 12345);
	CHECK(0.0f <= Told.Share);
	CHECK(Told.Share < 1.0f);
	const auto Written = [&](std::string_view Line, std::initializer_list<FLineFilling> Fillings, EGameFont Font)
	{
		return Play.Shown(MenuView, Presentation::FillLine(Line, {Fillings.begin(), Fillings.size()}), Font);
	};
	constexpr std::string_view Times = "@s(0.8)@Y(10.0)\xC3\x97@/Y@/s%d";
	CHECK(Written("%.f/%.f", {Told.HitPoints, Told.MostHitPoints}, EGameFont::C) == 1);
	CHECK(Written(Play.Lines[0x9F], {Told.ToNext}, EGameFont::C) == 1);
	CHECK(Written("%dG", {12345}, EGameFont::C) == 1);
	CHECK(Written(Times, {54321}, EGameFont::C) == 1);
	CHECK(Written(Times, {1}, EGameFont::C) == 1);
	CHECK(Written("Valkyrie", {}, EGameFont::A) == 1);
	CHECK(Written("Normal", {}, EGameFont::C) == 1);
	// How her book stands: before its first chapter, where she is, and no time played but in a game.
	CHECK(Written(Play.Lines[0x35B], {}, EGameFont::A) == 1);
	REQUIRE(0 <= Panel.BookStands.Place);
	CHECK(Written(Play.Lines[static_cast<std::size_t>(Panel.BookStands.Place)], {}, EGameFont::A) == 1);
	CHECK(Written("000:00:00", {}, EGameFont::C) == 2);
	// Her skill may be raised; Gwendolyn's abilities stay shut, and their points unwritten, until their lesson.
	CHECK(Panel.SkillRaisable());
	CHECK_FALSE(Panel.AbilitiesOpen());
	CHECK_FALSE(Panel.AbilityLearnable());
	CHECK(Written(Times, {678}, EGameFont::C) == 0);
	Player.Stock = 0;
	Play.Run(2);
	CHECK_FALSE(Panel.SkillRaisable());

	Play.Tap(ELogicalInput::MenuCancel);
	REQUIRE(Play.Until([&] { return Menu.Closed(); }));
	CHECK(Panel.Closed());
	CHECK(Written("%dG", {12345}, EGameFont::C) == 0);

	// Once the lesson is done, her abilities are open: their points written, and the one shown open marked.
	Player.Progress.TutorialsDone.set(AbilitiesLesson);
	Play.Run(1, {ELogicalInput::Pause});
	REQUIRE(Play.Until([&] { return Choosing(Menu); }));
	CHECK(Panel.AbilitiesOpen());
	CHECK(Panel.AbilityLearnable());
	CHECK(Written(Times, {678}, EGameFont::C) == 1);
	Player.SkillPoints = 0;
	Play.Run(2);
	CHECK_FALSE(Panel.AbilityLearnable());
}

TEST_CASE("The pause menu's tree is not in play, and lesson 7 waits for a tree that is", "[Games][Interface][Skills][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	const FStageScreens& Screens = Play.Screens();
	const FLessons& Lessons = Play.Scene->Objects()->Objects().Lessons;
	Play.Scene->Objects()->Settings().StageLevel = 3;
	Play.Run(60);
	Play.Run(1, {ELogicalInput::Pause});
	REQUIRE(Play.Until([&] { return Choosing(Screens.Pause); }));
	Play.Run(1, {ELogicalInput::MenuConfirm});
	REQUIRE(Play.Until([&] { return Screens.Skills != nullptr && !Screens.Skills->Closed(); }));
	Play.Run(30);
	CHECK_FALSE(Screens.Skills->InLesson());
	CHECK(Lessons.Running() == nullptr);
}

TEST_CASE("A phozon prism held up opens the pause menu on her skills once its window is read, and hangs until it has closed", "[Games][Interface][Skills][GameData]")
{
	// A prism that gives a skill to be learned, and the window that tells of a thing got.
	constexpr int32 FoundPrism = 421, ThingGot = 117;
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	const FStageScreens& Screens = Play.Screens();
	FRefinedPlayer& Player = Play.Player();
	Play.Run(60);
	REQUIRE(Player.ReceiveItem(FoundPrism, 0, Player.Body.Motion.Position));

	// She holds it up and its window tells of it, the pause menu not yet asked.
	REQUIRE(Play.Until([&] { return Screens.Message.Message() == ThingGot && Screens.Message.Waits(); }));
	CHECK(Player.Action() == PlayerAction::HoldingUpReward);
	CHECK(Screens.Pause.Closed());

	// Read, the pause menu opens by itself and takes its skills: her tree opens, the prism held up all the while.
	Play.Run(30);
	Play.Run(1, {ELogicalInput::MenuConfirm});
	REQUIRE(Play.Until([&] { return Screens.Pause.Running(); }));
	REQUIRE(Play.Until([&] { return Screens.Skills != nullptr; }));
	CHECK(Screens.Pause.Item(FPauseMenu::Skills).bTaken);
	CHECK(Player.Action() == PlayerAction::HoldingUpReward);

	// Once the menu has closed, the prism goes and she lowers her hands.
	REQUIRE(Play.Until([&] { return Screens.Skills == nullptr; }, ELogicalInput::MenuCancel));
	REQUIRE(Play.Until([&] { return Screens.Pause.Closed(); }, ELogicalInput::MenuCancel));
	REQUIRE(Play.Until([&] { return Player.Action() != PlayerAction::HoldingUpReward; }));
	CHECK(Screens.Pause.Closed());
}

TEST_CASE("A skill that costs POW learned on the pause menu's tree brings its tip over the tree", "[Games][Interface][Skills][GameData]")
{
	// Her first skill costs POW; the tip's page.
	constexpr int32 PowSkill = 1, PowTipPage = 0x194;
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	const FStageScreens& Screens = Play.Screens();
	FInventoryProgress& Progress = Play.Player().Progress;
	REQUIRE(0 < Skills::LevelRecord(PowSkill, 1)->PowCost);
	Progress.Acquired.Indexed[PowSkill] = 0;
	Progress.Pending[PowSkill] = 1;
	ForgetTip(Play.Player(), Tip::Pow);
	Play.Run(60);
	Play.Run(1, {ELogicalInput::Pause});
	REQUIRE(Play.Until([&] { return Choosing(Screens.Pause); }));
	Play.Run(1, {ELogicalInput::MenuConfirm});

	// The skill found is learned at once on a tree not in play; the stage is out of play under the menu, but this tip is
	// told over the tree all the same.
	REQUIRE(Play.Until([&] { return Progress.Acquired.Indexed[PowSkill] == 1; }, ELogicalInput::MenuConfirm));
	REQUIRE(Play.Until([&] { return Screens.Message.Message() == PowTipPage; }));
	CHECK(Screens.Skills != nullptr);
	CHECK(ToldTip(Play.Player(), Tip::Pow));
	REQUIRE(Play.Until([&] { return Screens.Message.Gone(); }, ELogicalInput::MenuConfirm));
	CHECK(Screens.Skills != nullptr);
}

TEST_CASE("Lesson 7 begins on Gwendolyn's tree past her second chapter, leads her to her glide and is through once she has learned it", "[Games][Interface][Skills][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	FRefinedPlayer& Player = Play.Player();
	const FStageScreens& Screens = Play.Screens();
	const FLessons& Lessons = Play.Scene->Objects()->Objects().Lessons;
	constexpr int32 Glide = 0x6E, AbilitiesTold = 0xE3;
	Play.Scene->Objects()->Settings().StageLevel = 3;
	Player.SkillPoints = 9999;
	Play.Run(60);
	// Her tree opened in play, as a round's change opens it.
	FRefinedObjects& Objects = Play.Scene->Objects()->Objects();
	FLogicalInputs Inputs;
	FScreenFrame Frame{Objects.Screens, Objects, Player, Inputs};
	REQUIRE(Objects.Screens.MakeSkills(Frame, true) != nullptr);
	Objects.Screens.Skills->Open();
	REQUIRE(Play.Until([&] { return Screens.Skills != nullptr && Screens.Skills->InLesson(); }));
	REQUIRE(Lessons.Running() != nullptr);
	CHECK(Lessons.Running()->Number() == Lesson::Activation);
	CHECK(Lessons.Running()->ShutsMenuKeys() == false);

	// The tree stops for it while it speaks, its keys shut; then it leads her to the glide and its price is asked.
	REQUIRE(Play.Until([&] { return Screens.Skills->LessonStage() == 1 && !Screens.Message.Closed(); }));
	CHECK(Lessons.Running()->ShutsMenuKeys());
	CHECK(Screens.Message.Titled());
	REQUIRE(Play.Until([&] { return Screens.Message.Message() == AbilitiesTold; }, ELogicalInput::MenuConfirm));
	CHECK_FALSE(Screens.Message.Titled());
	REQUIRE(Play.Until([&] { return Screens.Skills->LessonStage() == 3; }, ELogicalInput::MenuConfirm));
	REQUIRE(Screens.Skills->Chosen() != nullptr);
	CHECK(Screens.Skills->Chosen()->Skill == Glide);
	// Her abilities spread from the glide: it is open, those it leads to shut until it is learned.
	CHECK(Screens.Skills->Chosen()->Standing == ESkillStanding::Learnable);
	const std::vector<FSkillItem>& Items = Screens.Skills->Items();
	const auto Next = std::find_if(Items.begin(), Items.end(), [](const FSkillItem& Item) { return Item.Skill == Glide + 1; });
	REQUIRE(Next != Items.end());
	CHECK(Next->Standing == ESkillStanding::Shut);
	REQUIRE(Next->LedFrom.size() == 1);
	CHECK(Next->LedFrom.front()->Skill == Glide);
	REQUIRE(Play.Until([&] { return Player.Progress.Acquired.Indexed[Glide] == 1; }, ELogicalInput::MenuConfirm));
	CHECK(Player.SkillPoints < 9999);
	Play.Run(2);
	CHECK(Next->Standing == ESkillStanding::Learnable);
	REQUIRE(Play.Until([&] { return FLessons::Done(Player, Lesson::Activation); }, ELogicalInput::MenuConfirm));
	CHECK(Lessons.Running() == nullptr);
	REQUIRE(Screens.Skills != nullptr);
	CHECK_FALSE(Screens.Skills->InLesson());
}

#include "Simulation/Interface/SkillMenu.h"
#include "Simulation/Player/Skills.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <regex>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr int32 MenuView = 61;
	/** Gwendolyn's primary skills. */
	constexpr int32 FirstSkill = 0, SkillCount = 22;

	/** Her skills learned at their first level, and those the menu shows: the used ones, in their numbers' order. */
	std::vector<int32> Learn(FRefinedPlayer& Player, int32 Count)
	{
		std::vector<int32> Used;
		for (int32 Skill = FirstSkill; Skill < FirstSkill + Count; ++Skill)
		{
			const FSkillRecord* Record = Skills::LevelRecord(Skill, 1);
			REQUIRE(Record != nullptr);
			Player.Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)] = 1;
			if (!Record->bPassive)
			{
				Used.push_back(Skill);
			}
		}
		Player.RefreshSkills();
		return Used;
	}

	std::vector<int32> Shown(const FSkillMenu& Menu)
	{
		std::vector<int32> Skills;
		for (const FSkillMenuEntry& Entry : Menu.Entries())
		{
			Skills.push_back(Entry.Skill);
		}
		return Skills;
	}

	/** A line's words without the buttons it pictures, which the letters it is told by can not draw. */
	std::string WithoutButtons(const std::string& Line)
	{
		return std::regex_replace(Line, std::regex("@#\\([0-9]+\\)"), "");
	}

	void Open(FPlay& Play)
	{
		const FSkillMenu& Menu = Play.Screens().SkillMenu;
		Play.Run(1, {ELogicalInput::L1Held});
		REQUIRE_FALSE(Menu.Closed());
		REQUIRE(Play.Until([&] { return Menu.Running(); }));
	}

	void Close(FPlay& Play)
	{
		const FSkillMenu& Menu = Play.Screens().SkillMenu;
		Play.Run(1, {ELogicalInput::MenuCancel});
		REQUIRE(Play.Until([&] { return Menu.Closed(); }));
	}
}

TEST_CASE("L1 held brings up the skill menu once she has a skill to use: it holds the stage, turns its wheel by a row and a page, and keeps its place when put away", "[Games][Interface][Skills][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	FRefinedPlayer& Player = Play.Player();
	const FSkillMenu& Menu = Play.Screens().SkillMenu;
	const FRefinedObjects& Objects = Play.Scene->Objects()->Objects();
	Play.Run(60);

	// With no skill learned it does not come up.
	Player.Progress.Acquired.Indexed.fill(0);
	Player.RefreshSkills();
	Play.Run(1, {ELogicalInput::L1Held});
	Play.Run(5);
	CHECK(Menu.Closed());

	const std::vector<int32> Used = Learn(Player, SkillCount);
	const auto Count = static_cast<int32>(Used.size());
	REQUIRE(7 < Count);
	Play.Run(1, {ELogicalInput::L1Held});
	CHECK(Menu.Step() == ScreenStep::Opening);
	Play.Run(1);
	CHECK(Objects.HeldWhole());
	REQUIRE(Play.Until([&] { return Menu.Running(); }));
	CHECK(Shown(Menu) == Used);
	REQUIRE(Menu.Wheel());
	const FSkillWheel& Wheel = *Menu.Wheel();
	REQUIRE(Wheel.Rows().size() == 6);
	CHECK(Wheel.Choice() == 0);
	CHECK(Wheel.Top() == 0);
	CHECK(Play.Shown(MenuView, WithoutButtons(Play.Lines[FSkillMenu::KeysLine]), EGameFont::A) == 1);
	// The rows stand on a curve down the left, each lower than the one before.
	for (std::size_t Row = 1; Row < Wheel.Rows().size(); ++Row)
	{
		CAPTURE(Row);
		CHECK(Wheel.Rows()[Row - 1].Place[1] < Wheel.Rows()[Row].Place[1]);
		CHECK(Wheel.Rows()[Row].Place[0] < 0.0f);
	}

	// Down moves the choice within the window; past its fifth row the wheel turns, the top row leaving as it does.
	for (int32 Tap = 1; Tap <= 4; ++Tap)
	{
		Play.Tap(ELogicalInput::MenuDown);
		CHECK(Wheel.Choice() == Tap);
		CHECK(Wheel.Top() == 0);
	}
	Play.Run(1, {ELogicalInput::MenuDown});
	CHECK(Wheel.Choice() == 5);
	CHECK(Wheel.Top() == 1);
	CHECK(0 < Wheel.Turned());
	REQUIRE(Wheel.Leaving());
	CHECK(Wheel.Leaving()->Entry == 0);
	Play.Run(40);
	CHECK(Wheel.Turned() == 0);
	CHECK(Wheel.Shown() == 4);

	// A page down takes the window down by its rows, held to the last; from the window's last row, only to the next.
	Play.Tap(ELogicalInput::MenuRight);
	CHECK(Wheel.Top() == std::min(7, Count - 6));
	Play.Tap(ELogicalInput::MenuUp);
	const int32 Kept = Wheel.Choice(), KeptTop = Wheel.Top();

	// Put away, it keeps its window and its choice for the next time.
	Close(Play);
	CHECK_FALSE(Objects.HeldForMenu());
	constexpr auto Gwendolyn = static_cast<std::size_t>(PlayerCharacter::Gwendolyn);
	CHECK(Player.Progress.SkillMenuTop[Gwendolyn] == KeptTop);
	CHECK(Player.Progress.SkillMenuRow[Gwendolyn] == Kept - KeptTop);
	Open(Play);
	CHECK(Menu.Wheel()->Choice() == Kept);
	CHECK(Menu.Wheel()->Top() == KeptTop);
	Close(Play);

	// Up from the first goes round to the last at once.
	Player.Progress.SkillMenuTop.fill(0);
	Player.Progress.SkillMenuRow.fill(0);
	Open(Play);
	CHECK(Menu.Wheel()->Choice() == 0);
	Play.Tap(ELogicalInput::MenuUp);
	CHECK(Menu.Wheel()->Choice() == Count - 1);
	CHECK(Menu.Wheel()->Top() == Count - 6);
	Close(Play);
}

TEST_CASE("A skill taken from the skill menu is used as it closes; one she has not the power for is refused, its cost in red", "[Games][Interface][Skills][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	FRefinedPlayer& Player = Play.Player();
	const FSkillMenu& Menu = Play.Screens().SkillMenu;
	Play.Run(60);
	Player.Progress.Acquired.Indexed.fill(0);
	const std::vector<int32> Used = Learn(Player, SkillCount);
	// A strike, which costs her only power.
	const auto Strike = std::ranges::find_if(Used, [](int32 Skill) { return Skills::LevelRecord(Skill, 1)->PhozonCost == 0; });
	REQUIRE(Strike != Used.end());
	const int32 Skill = *Strike;
	const auto Place = static_cast<std::size_t>(Strike - Used.begin());
	const auto ChooseIt = [&]
	{
		for (std::size_t Tap = 0; Tap < Place; ++Tap)
		{
			Play.Tap(ELogicalInput::MenuDown);
		}
		REQUIRE(Menu.Wheel()->Choice() == static_cast<int32>(Place));
	};

	// Short of power it is refused, and the menu stays.
	Player.Gauge.Power = 0.0f;
	Open(Play);
	ChooseIt();
	CHECK_FALSE(Menu.EntryStates()[Place].bUsable);
	CHECK(Menu.EntryStates()[Place].bShort);
	Play.Tap(ELogicalInput::MenuConfirm);
	CHECK(Menu.Running());
	Close(Play);

	// With the gauge full it is taken, and she uses it once the menu has gone.
	Player.Progress.SkillMenuTop.fill(0);
	Player.Progress.SkillMenuRow.fill(0);
	Player.Gauge.Power = Player.Gauge.MaxPower;
	Open(Play);
	ChooseIt();
	CHECK(Menu.EntryStates()[Place].bUsable);
	CHECK_FALSE(Menu.EntryStates()[Place].bShort);
	Play.Run(1, {ELogicalInput::MenuConfirm});
	CHECK(Menu.Step() == ScreenStep::Closing);
	CHECK(Player.ShortcutSkill() == Skill);
	bool bUsed = false;
	for (int32 Tick = 0; Tick < 120 && !bUsed; ++Tick)
	{
		Play.Run(1);
		bUsed = Player.SkillInUse() == Skill;
	}
	REQUIRE(bUsed);
	CHECK(Menu.Closed());
	CHECK(Player.Gauge.Power < Player.Gauge.MaxPower);
}

TEST_CASE("Two skills changed about on the skill menu stay so only while it is up, the order it sorts by never written (C139)", "[Games][Interface][Skills][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	FRefinedPlayer& Player = Play.Player();
	const FSkillMenu& Menu = Play.Screens().SkillMenu;
	Play.Run(60);
	Player.Progress.Acquired.Indexed.fill(0);
	const std::vector<int32> Used = Learn(Player, SkillCount);
	REQUIRE(2 < Used.size());
	Open(Play);

	// Taken apart, it blinks while the buttons' help tells how to put it; put by another, the two change places.
	Play.Tap(ELogicalInput::MenuOther);
	CHECK(Menu.Wheel()->Held == 0);
	CHECK(Menu.KeyLine() == FSkillMenu::HeldKeysLine);
	Play.Tap(ELogicalInput::MenuDown);
	Play.Tap(ELogicalInput::MenuConfirm);
	CHECK(Menu.Wheel()->Held == -1);
	CHECK(Menu.KeyLine() == FSkillMenu::KeysLine);
	CHECK(Menu.Running());
	std::vector<int32> Changed = Used;
	std::swap(Changed[0], Changed[1]);
	CHECK(Shown(Menu) == Changed);
	// Taken apart and let go, nothing changes.
	Play.Tap(ELogicalInput::MenuOther);
	Play.Tap(ELogicalInput::MenuCancel);
	CHECK(Menu.Wheel()->Held == -1);
	CHECK(Menu.Running());
	CHECK(Shown(Menu) == Changed);

	// Every place sorts by order 0, which the menu writes back: it comes up again in the skills' own order.
	Close(Play);
	CHECK(std::ranges::all_of(Player.Progress.SkillOrder, [](uint8 Order) { return Order == 0; }));
	Open(Play);
	CHECK(Shown(Menu) == Used);
	Close(Play);
}

namespace
{
	constexpr auto Gwendolyn = static_cast<std::size_t>(PlayerCharacter::Gwendolyn);
	/** The ways a button alone calls: the first, and the first after the four the first shortcuts keep. */
	constexpr int32 FirstWay = 0x53, FifthWay = 0x57;

	bool Same(const FSkillShortcut& Shortcut, int32 Skill, int32 Input, bool bAirOnly)
	{
		return Shortcut.Skill == Skill && Shortcut.Input == Input && Shortcut.bAirOnly == bAirOnly;
	}
}

TEST_CASE("Square on the skill menu turns to her shortcuts: the chosen skill is bound to one, or to a new one by the way chosen for it, and each is let go by triangle, all written to the save at once", "[Games][Interface][Skills][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	FRefinedPlayer& Player = Play.Player();
	const FSkillMenu& Menu = Play.Screens().SkillMenu;
	Play.Run(60);
	Player.Progress.Acquired.Indexed.fill(0);
	const std::vector<int32> Used = Learn(Player, SkillCount);
	const int32 Skill = Used[0];
	std::array<FSkillShortcut, 20>& Saved = Player.Progress.Shortcuts[Gwendolyn];
	Saved.fill(FSkillShortcut{});
	Open(Play);

	// Beside the skills, dimmed, her four first shortcuts: their ways set whatever the save held, none chosen.
	REQUIRE(Menu.ShortcutWheel());
	const std::vector<FSkillShortcut>& Bound = Menu.ShortcutEntries();
	REQUIRE(Bound.size() == 4);
	CHECK(Same(Saved[0], -1, 0x53, false));
	CHECK(Same(Saved[1], -1, 0x56, false));
	CHECK(Same(Saved[2], -1, 0x55, false));
	CHECK(Same(Saved[3], -1, 0x54, false));
	CHECK(Menu.ShortcutWheel()->Rows().size() == 4);
	CHECK(Menu.ShortcutWheel()->Marked() == -1);
	CHECK(Play.Shown(MenuView, Play.Lines[0x1C5], EGameFont::A) == 4);

	// On their page, one more to add; the first bound to the chosen skill at once, and the page turns back.
	Play.Tap(ELogicalInput::MenuSquare);
	REQUIRE(Bound.size() == 5);
	CHECK(Menu.Blank(4));
	CHECK(Menu.ShortcutWheel()->Rows().size() == 5);
	CHECK(Menu.ShortcutWheel()->Marked() == 0);
	CHECK(Menu.ShortcutKeyLine() == FSkillMenu::FirstEmptyLine);
	CHECK(Play.Shown(MenuView, Play.Lines[0x1C4], EGameFont::A) == 1);
	Play.Tap(ELogicalInput::MenuConfirm);
	CHECK(Menu.ShortcutWheel()->Marked() == -1);
	CHECK(Bound.size() == 4);
	CHECK(Same(Saved[0], Skill, 0x53, false));
	CHECK(Same(Saved[4], -1, -1, false));

	// Triangle lets go of its skill, its way kept; of the first four, no more.
	Play.Tap(ELogicalInput::MenuSquare);
	CHECK(Menu.ShortcutKeyLine() == FSkillMenu::BoundLine);
	Play.Tap(ELogicalInput::MenuTriangle);
	CHECK(Same(Saved[0], -1, 0x53, false));
	CHECK(Menu.ShortcutKeyLine() == FSkillMenu::FirstEmptyLine);
	Play.Tap(ELogicalInput::MenuTriangle);
	CHECK(Bound.size() == 5);

	// The one to add asks its way: those the four take are barred; the fifth is free.
	for (int32 Tap = 0; Tap < 4; ++Tap)
	{
		Play.Tap(ELogicalInput::MenuDown);
	}
	CHECK(Menu.ShortcutKeyLine() == FSkillMenu::AddLine);
	Play.Tap(ELogicalInput::MenuConfirm);
	REQUIRE(Menu.Chooser());
	CHECK(Menu.FootLine() == FSkillMenu::ChooserLine);
	CHECK(Play.Shown(MenuView, WithoutButtons(Play.Lines[0x1C6]), EGameFont::A) == 1);
	const FShortcutChooser& Chooser = *Menu.Chooser();
	CHECK(Chooser.Skill == Skill);
	for (int32 Way = 0; Way < 4; ++Way)
	{
		CHECK(Chooser.Taken(Way, Bound));
	}
	CHECK_FALSE(Chooser.Taken(4, Bound));
	Play.Tap(ELogicalInput::MenuConfirm);
	CHECK(Menu.Chooser());
	Play.Tap(ELogicalInput::MenuDown);
	Play.Tap(ELogicalInput::MenuDown);
	CHECK(Menu.Chooser()->Choice == 4);
	Play.Tap(ELogicalInput::MenuConfirm);
	CHECK_FALSE(Menu.Chooser());
	CHECK(Menu.ShortcutWheel()->Marked() == -1);
	REQUIRE(Bound.size() == 5);
	CHECK(Same(Bound[4], Skill, FifthWay, false));
	CHECK(Same(Saved[4], Skill, FifthWay, false));

	// The page keeps its choice. A later one let go of its skill, then itself; its row goes with it.
	Play.Tap(ELogicalInput::MenuSquare);
	CHECK(Menu.ShortcutWheel()->Choice() == 4);
	Play.Tap(ELogicalInput::MenuTriangle);
	CHECK(Same(Saved[4], -1, FifthWay, false));
	CHECK(Menu.ShortcutKeyLine() == FSkillMenu::EmptyLine);
	Play.Tap(ELogicalInput::MenuTriangle);
	CHECK(Bound.size() == 5);
	CHECK(Menu.Blank(4));
	CHECK(Menu.ShortcutWheel()->Rows().size() == 5);
	CHECK(Menu.ShortcutWheel()->Choice() == 3);
	CHECK(Same(Saved[4], -1, -1, false));

	// The chooser's other ten ways, for the air only; cancelled back to the list, then taken.
	Play.Tap(ELogicalInput::MenuDown);
	Play.Tap(ELogicalInput::MenuConfirm);
	REQUIRE(Menu.Chooser());
	Play.Tap(ELogicalInput::MenuOption);
	Play.Tap(ELogicalInput::MenuTriangle);
	CHECK_FALSE(Menu.Chooser()->bFirstTen);
	CHECK(Menu.Chooser()->bAirOnly);
	CHECK(Play.Shown(MenuView, WithoutButtons(Play.Lines[0x1C7]), EGameFont::A) == 1);
	const int32 Other = Menu.Chooser()->Input(0);
	CHECK(Other == FirstWay + FShortcutChooser::Ways);
	Play.Tap(ELogicalInput::MenuCancel);
	CHECK_FALSE(Menu.Chooser());
	CHECK(Menu.ShortcutWheel()->Marked() == 4);
	CHECK(Menu.Blank(4));
	Play.Tap(ELogicalInput::MenuConfirm);
	REQUIRE(Menu.Chooser());
	CHECK(Menu.Chooser()->bFirstTen);
	Play.Tap(ELogicalInput::MenuOther);
	Play.Tap(ELogicalInput::MenuTriangle);
	Play.Tap(ELogicalInput::MenuConfirm);
	CHECK(Same(Saved[4], Skill, Other, true));

	// Put away, the player's bindings are made again from them.
	Close(Play);
	CHECK(std::ranges::any_of(Player.Gauge.Bindings,
		[&](const FPowGauge::FBinding& Binding) { return Binding.Skill == Skill && Binding.Input == Other && Binding.bAirOnly; }));
}

TEST_CASE("With ten shortcuts or more the shortcuts' wheel shows ten of them, and the one to add going steps its choice back a row whichever was chosen (C140)", "[Games][Interface][Skills][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	FRefinedPlayer& Player = Play.Player();
	const FSkillMenu& Menu = Play.Screens().SkillMenu;
	Play.Run(60);
	Player.Progress.Acquired.Indexed.fill(0);
	const std::vector<int32> Used = Learn(Player, SkillCount);
	std::array<FSkillShortcut, 20>& Saved = Player.Progress.Shortcuts[Gwendolyn];
	Saved.fill(FSkillShortcut{});
	// Twelve, then a gap the menu stops at: what lies past it is never read.
	for (int32 Index = 4; Index < 12; ++Index)
	{
		Saved[static_cast<std::size_t>(Index)] = {Used[0], FifthWay + Index - 4, false};
	}
	Saved[13] = {Used[1], FifthWay + 9, false};
	Open(Play);
	REQUIRE(Menu.ShortcutWheel());
	const FSkillWheel& Wheel = *Menu.ShortcutWheel();
	CHECK(Menu.ShortcutEntries().size() == 12);
	CHECK(Wheel.Rows().size() == 10);

	Play.Tap(ELogicalInput::MenuSquare);
	CHECK(Menu.ShortcutEntries().size() == 13);
	CHECK(Wheel.Rows().size() == 10);
	// Up from the first goes round to the last, the one to add.
	Play.Tap(ELogicalInput::MenuUp);
	CHECK(Wheel.Choice() == 12);
	CHECK(Wheel.Top() == 3);
	CHECK(Menu.Blank(Wheel.Rows()[static_cast<std::size_t>(Wheel.Shown())].Entry));
	Play.Tap(ELogicalInput::MenuCancel);
	CHECK(Wheel.Marked() == -1);
	CHECK(Menu.ShortcutEntries().size() == 12);
	CHECK(Wheel.Choice() == 11);
	CHECK(Wheel.Rows().size() == 10);
	// Left again with the one to add in view, the choice steps back though another row was chosen.
	Play.Tap(ELogicalInput::MenuSquare);
	CHECK(Wheel.Choice() == 11);
	CHECK(Wheel.Top() == 3);
	Play.Tap(ELogicalInput::MenuCancel);
	CHECK(Wheel.Choice() == 10);
	// Bound to the chosen skill, the save is written whole, past the gap too.
	Play.Tap(ELogicalInput::MenuSquare);
	Play.Tap(ELogicalInput::MenuUp);
	Play.Tap(ELogicalInput::MenuConfirm);
	CHECK(Same(Saved[9], Used[0], FifthWay + 5, false));
	CHECK(Same(Saved[13], -1, -1, false));
	Close(Play);
}

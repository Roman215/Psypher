#include "Presentation/Interface/InterfaceLines.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** The views of what a dish gives, of the menu's page and of the interface's screens. */
	constexpr int32 GiftView = 55, PageView = 56, ScreensView = 61;

	/** A recipe of one ingredient, its dish, and a cake's of two. */
	constexpr int32 Recipe = 693, Dish = 168, CakeRecipe = 644;
	constexpr int32 Milk = 212, Yolk = 7;
	/** The recipes the save counts begin with this one; one counted twice is on the cook's menu. */
	constexpr int32 FirstCounted = 573;
	constexpr int8 OnMenu = 2;
	constexpr int32 FirstRecipe = 643;
	/** The system's line of a dish's experience. */
	constexpr std::size_t ExperienceLine = 998;

	using FColour = std::array<uint8, 4>;
	constexpr FColour Cooks{0x50, 0x18, 0x08, 0xF0}, Lacks{0xFF, 0x20, 0x00, 0xF0};

	std::ptrdiff_t Coloured(const FPlay& Play, const FColour& Colour)
	{
		return std::ranges::count(TextsOf(Play.Frame, PageView), Colour, &Presentation::FTextDrawItem::Colour);
	}

	/** The pictures drawn in a view mixed wholly with a colour. */
	std::ptrdiff_t Tinted(const FPlay& Play, const FColour& Into)
	{
		return std::ranges::count_if(Play.Frame.Views()[PageView].Items, [&Into](const Presentation::FDisplayItem& Item)
		{
			const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
			return Sprite != nullptr && Sprite->FogSwitch == 1 && Sprite->FogAmount == 0xFF && Sprite->FogScale == 1.0f
				&& Sprite->FogColours[0] == Into;
		});
	}

	/** Her upward slash rings the bell over her, and she walks to the cook who comes. */
	void RingForTheCook(FPlay& Play)
	{
		using enum ELogicalInput;
		Play.Run(4);
		Play.Run(3, {Up});
		Play.Run(2, {Square, Guard, Up});
		Play.Run(1, {ELogicalInput::Tap, Up});
		Play.Run(2, {Up});
		Play.Run(420);
		Play.Run(22, {Right});
		Play.Run(4);
	}
}

TEST_CASE("The travelling cook's menu tells what can be cooked, what is lacking and what is chosen", "[Games][Interface][Restaurant][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1885.0f);
	FRefinedPlayer& Player = Play.Player();
	const FCookMenu& Menu = Play.Screens().Cook;
	for (const int32 Known : {Recipe, CakeRecipe})
	{
		Player.Progress.Acquired.Counts[static_cast<std::size_t>(Known - FirstCounted)] = OnMenu;
	}
	REQUIRE(0 <= Player.StoreItem(Milk, 1));

	using enum ELogicalInput;
	RingForTheCook(Play);
	Play.Run(2, {Talk});
	Play.Run(220);
	CHECK(TextsOf(Play.Frame, PageView).empty());
	REQUIRE(Play.Until([&] { return Menu.Running(); }, MenuConfirm));
	Play.Run(60);

	// The page: the dish she has the milk for and the cake whose yolk she lacks, marked as one to take away.
	REQUIRE(Menu.Listed().size() == 2);
	CHECK(Play.Named(PageView, Dish, EGameFont::B) == 1);
	CHECK(Coloured(Play, Cooks) == 1);
	CHECK(Coloured(Play, Lacks) == 1);
	CHECK(Tinted(Play, {0x50, 0x70, 0x30, 0xFF}) == 1);
	CHECK(Play.Named(GiftView, Dish) == 1);

	// What it gives, and more the first times it is eaten; in a game played anew by measures of their own.
	const auto Told = [&Play](std::string_view Words, int32 Number)
	{
		const Presentation::FLineFilling Filling = Number;
		return Play.Shown(GiftView, Presentation::FillLine(Words, {&Filling, 1}), EGameFont::A);
	};
	const std::string_view Experience = Play.Lines[ExperienceLine], Added = " + %d";
	CHECK(Told(Experience, 370) == 1);
	CHECK(Told(Added, 260) == 1);
	FCombatSettings& Settings = Player.Objects->Settings;
	Settings.bSecondGame = true;
	Play.Run(1);
	CHECK(Told(Experience, 4444) == 1);
	CHECK(Told(Added, 2760) == 1);
	Settings.bSecondGame = false;
	Player.Progress.DishesEaten[static_cast<std::size_t>(Recipe - FirstRecipe)] = 3;
	Play.Run(1);
	CHECK(Told(Experience, 370) == 1);
	CHECK(Told(Added, 90) == 0);
	CHECK(Told(Added, 0) == 0);

	// Its ingredients are listed when one is lacking, until she has seen them.
	Play.Tap(MenuDown);
	Play.Tap(MenuConfirm);
	REQUIRE(Menu.Missing().Running());
	CHECK(Play.Named(ScreensView, Yolk) == 1);
	CHECK(Play.Named(ScreensView, Milk) == 0);
	Play.Tap(MenuCancel);
	REQUIRE(Menu.Missing().Closed());
	CHECK(Play.Named(ScreensView, Yolk) == 0);

	// With one in her bag and one in her box she chooses; the one not taken yet is a grey shape, and one taken is
	// reckoned off the place it comes from (a count stands with its shadow).
	REQUIRE(0 <= Player.StoreItem(Yolk, 1));
	FInventoryItem Boxed;
	Boxed.Item = Yolk;
	REQUIRE(Player.ItemBox().Store(Boxed));
	Play.Run(1);
	CHECK(Coloured(Play, Cooks) == 2);
	Play.Tap(MenuConfirm);
	REQUIRE(Play.Until([&] { return Menu.Ingredients().Running(); }));
	Play.Run(1);
	constexpr FColour Grey{0x4B, 0x4B, 0x4B, 0xFF};
	CHECK(Tinted(Play, Grey) == 2);
	const std::size_t Ones = Play.Shown(PageView, "1", EGameFont::C), Noughts = Play.Shown(PageView, "0", EGameFont::C);
	Play.Tap(MenuConfirm);
	CHECK(Tinted(Play, Grey) == 1);
	CHECK(Play.Shown(PageView, "1", EGameFont::C) + 2 == Ones);
	CHECK(Play.Shown(PageView, "0", EGameFont::C) == Noughts + 2);

	// Given up and left, nothing of it stays.
	REQUIRE(Play.Until([&] { return Menu.Ingredients().Closed(); }, MenuCancel));
	CHECK(Tinted(Play, Grey) == 0);
	Play.Tap(MenuCancel);
	REQUIRE(Play.Until([&] { return Menu.Closed(); }, MenuConfirm));
	Play.Run(1);
	CHECK(TextsOf(Play.Frame, PageView).empty());
	CHECK(TextsOf(Play.Frame, GiftView).empty());
}

TEST_CASE("Spoken to again after she has left his menu, the travelling cook waits for her order and serves it", "[Games][Interface][Restaurant][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FPlay Play = FPlay::AtRest(Found, EReleaseId::PlayStation4Europe, 1885.0f);
	FRefinedPlayer& Player = Play.Player();
	const FCookMenu& Menu = Play.Screens().Cook;
	Player.Progress.Acquired.Counts[static_cast<std::size_t>(Recipe - FirstCounted)] = OnMenu;
	uint8& Eaten = Player.Progress.DishesEaten[static_cast<std::size_t>(Recipe - FirstRecipe)];
	RingForTheCook(Play);
	// Until he has set out his kitchen.
	Play.Run(220);
	// Let go here, she comes to stand where she is now.
	const float LetsGo = Player.Body.Motion.Position[0] - 100.0f;

	using enum ELogicalInput;
	const auto Speak = [&]
	{
		REQUIRE(Play.Until([&] { return Player.Action() == PlayerAction::Seated; }, MenuConfirm));
		REQUIRE(Play.Until([&] { return Menu.Running(); }, MenuConfirm));
	};
	const auto Leave = [&]
	{
		REQUIRE(Play.Until([&] { return Play.Screens().Question.Running(); }, MenuCancel));
		REQUIRE(Play.Until([&] { return Player.Action() == PlayerAction::Idle; }, MenuConfirm));
		// From her seat back to him.
		for (int32 Frame = 0; Frame < 120 && Player.Body.Motion.Position[0] < LetsGo; ++Frame) { Play.Run(1, {Right}); }
		Play.Run(20);
	};
	for (uint8 Visit = 0; Visit < 2; ++Visit)
	{
		INFO("visit " << int32{Visit});
		// She only looks at what there is.
		Speak();
		Leave();

		// The next time she sits as long as she chooses, and until she has eaten what she ordered.
		REQUIRE(0 <= Player.StoreItem(Milk, 1));
		Speak();
		Play.Run(200);
		CHECK(Player.Action() == PlayerAction::Seated);
		CHECK(Menu.Running());
		int32 Risen = 0, Dined = 0;
		for (int32 Frame = 0; Frame < 6000 && Eaten == Visit; ++Frame)
		{
			Play.Run(1, Frame % 40 == 0 ? std::initializer_list<ELogicalInput>{MenuConfirm} : std::initializer_list<ELogicalInput>{});
			Risen += Player.InSceneAction() ? 0 : 1;
			Dined += Player.Action() == PlayerAction::Dining ? 1 : 0;
		}
		CHECK(Risen == 0);
		CHECK(0 < Dined);
		CHECK(Eaten == Visit + 1);
		CHECK(Player.Inventory.CountItem(Milk) == 0);
		REQUIRE(Play.Until([&] { return Menu.Running(); }, MenuConfirm));
		Leave();
	}
}

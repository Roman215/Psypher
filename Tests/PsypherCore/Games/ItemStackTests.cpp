#include "Simulation/Items/ItemUse.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr int32 RingView = 57;
	/** Of the game's own stacks: seeds, mandragoras and coins. */
	constexpr int32 Seed = 1, Mandragora = 245, Coin = 418;
	constexpr int32 HealingTonic = 382, KillerCloud = 385, Fruit = 8, Meal = 13, PowerStone = 252;
	/** What a mix is begun with, a bunch of grapes and the stem it leaves; the first and the last of the bones, cores and stems. */
	constexpr int32 Material = 244, Grapes = 12, Stem = 233, FirstRemains = 229, LastRemains = 235;
	constexpr int32 MixingTaught = 3;
	/** A count is written over its shadow. */
	constexpr std::size_t WithShadow = 2;
	/** The records her bag always has, before those of the items that do not stack. */
	constexpr int32 FixedPlaces = 34;

	int32 Places(const FPlayerInventory& Bag) { return static_cast<int32>(Bag.Items().size()) - FixedPlaces; }

	/** How many lie at each place that holds an item, in the bag's order. */
	std::vector<int32> Held(const FPlayerInventory& Bag, int32 Item)
	{
		std::vector<int32> Found;
		for (const FInventoryItem& Each : Bag.Items())
		{
			if (Each.Item == Item)
			{
				Found.push_back(FPlayerInventory::Pieces(Each));
			}
		}
		return Found;
	}

	FPlay AtRestWith(const FFoundRelease& Found, EReleaseId Release, float X, EItemStacks Stacks)
	{
		FPlay Play = FPlay::AtRest(Found, Release, X);
		Play.Scene->Objects()->Settings().Options.Port.ItemStacks = Stacks;
		Play.Run(2);
		return Play;
	}
}

TEST_CASE("Items that lie together count as one place, as many as may", "[Simulation][ItemStacks]")
{
	FPlayerInventory Bag;
	FInventoryProgress Progress;
	REQUIRE(Places(Bag) == 0);
	const int32 Room = FPlayerInventory::Capacity(Progress) - FixedPlaces;
	const auto Give = [&Bag](int32 Item, int32 Times, int8 Grade = 0)
	{
		for (int32 Given = 0; Given < Times; ++Given) { REQUIRE(Bag.Store({Item, Grade})); }
	};

	// As the original has it, each lies by itself.
	Give(HealingTonic, 3);
	CHECK(Held(Bag, HealingTonic) == std::vector{1, 1, 1});
	CHECK(Bag.Items().back().Count == 0);

	// Those there are pour together once the bag is put in order; the next one lies with them wherever it comes from.
	Bag.MostTogether = 9;
	Bag.PutInOrder();
	CHECK(Held(Bag, HealingTonic) == std::vector{3});
	CHECK(Bag.CountItem(HealingTonic) == 3);
	Give(HealingTonic, 8);
	CHECK(Held(Bag, HealingTonic) == std::vector{9, 2});
	CHECK(Bag.IsFull(*Bag.RecordAt(FixedPlaces)));
	CHECK_FALSE(Bag.IsFull(*Bag.RecordAt(FixedPlaces + 1)));

	// Bones, cores and stems do as well.
	FPlayerInventory Remains;
	Remains.MostTogether = 99;
	for (int32 Item = FirstRemains; Item <= LastRemains; ++Item)
	{
		CAPTURE(Item);
		for (int32 Given = 0; Given < 12; ++Given) { REQUIRE(Remains.Store({Item})); }
		CHECK(Held(Remains, Item) == std::vector{12});
	}

	// Another grade is another item; what is worn, planted or read never lies with its like.
	Give(HealingTonic, 1, 2);
	CHECK(Places(Bag) == 3);
	Give(PowerStone, 2);
	CHECK(Held(Bag, PowerStone) == std::vector{1, 1});
	CHECK(Places(Bag) == 5);

	// A full bag has room for one more of what lies there with room to spare, and for nothing else.
	Give(PowerStone, Room - Places(Bag));
	REQUIRE(Places(Bag) == Room);
	CHECK(Bag.HasRoomFor(HealingTonic, Progress));
	CHECK(Bag.HasRoomFor(HealingTonic, Progress, 2));
	CHECK_FALSE(Bag.HasRoomFor(HealingTonic, Progress, 1));
	CHECK_FALSE(Bag.HasRoomFor(KillerCloud, Progress));
	CHECK(Bag.MayStore({HealingTonic}, FPlayerInventory::Capacity(Progress)));
	CHECK_FALSE(Bag.MayStore({KillerCloud}, FPlayerInventory::Capacity(Progress)));
	Give(HealingTonic, 7);
	CHECK_FALSE(Bag.HasRoomFor(HealingTonic, Progress));

	// Taken one by one, the place goes with the last.
	Bag.PutInOrder();
	const int32 First = Bag.PlaceOf(HealingTonic);
	for (int32 Left = 8; 0 < Left; --Left)
	{
		Bag.TakeOneAt(First);
		REQUIRE(Bag.RecordAt(First)->Count == (Left == 1 ? 0 : Left));
	}
	Bag.TakeOneAt(First);
	CHECK(Held(Bag, HealingTonic) == std::vector{9, 1});

	// Back as the original has it, those that lie together stay so, and nothing more joins them.
	Bag.MostTogether = 1;
	Bag.PutInOrder();
	Give(HealingTonic, 1);
	CHECK(Held(Bag, HealingTonic) == std::vector{9, 1, 1});
}

TEST_CASE("The game's own stacks hold as many as may lie together, where that is more", "[Simulation][ItemStacks]")
{
	FInventoryProgress Progress;
	const int32 Item = GENERATE(Seed, Mandragora);
	CAPTURE(Item);
	for (const auto& [Together, Most] : {std::pair{1, 9}, {9, 9}, {99, 99}})
	{
		CAPTURE(Together);
		FPlayerInventory Bag;
		Bag.MostTogether = Together;
		for (int32 Given = 0; Given < Most; ++Given)
		{
			CHECK_FALSE(Bag.IsFull(*Bag.RecordAt(Bag.PlaceOf(Item))));
			CHECK(Bag.HasRoomFor(Item, Progress));
			CHECK(Bag.MayStore({Item}, FPlayerInventory::BoxCapacity));
			REQUIRE(Bag.Store({Item}));
		}
		CHECK(Bag.IsFull(*Bag.RecordAt(Bag.PlaceOf(Item))));
		CHECK_FALSE(Bag.HasRoomFor(Item, Progress));
		CHECK_FALSE(Bag.MayStore({Item}, FPlayerInventory::BoxCapacity));
		CHECK_FALSE(Bag.Store({Item}));
		CHECK(Places(Bag) == 0);
	}

	// Back as the original has it none is lost: they are used one by one, and more come once there are fewer than nine.
	FPlayerInventory Bag;
	Bag.MostTogether = 99;
	for (int32 Given = 0; Given < 50; ++Given) { REQUIRE(Bag.Store({Item})); }
	Bag.MostTogether = 1;
	Bag.PutInOrder();
	for (int32 Left = 49; 8 <= Left; --Left)
	{
		CHECK_FALSE(Bag.HasRoomFor(Item, Progress));
		Bag.TakeOneAt(Bag.PlaceOf(Item));
		REQUIRE(Bag.CountItem(Item) == static_cast<uint32>(Left));
	}
	CHECK(Bag.HasRoomFor(Item, Progress));

	// Her item box holds ninety-nine from the start, and what is read of a saved one does too.
	FBoxInventory Box;
	for (int32 Given = 0; Given < 99; ++Given) { REQUIRE(Box.Store({Item}, false)); }
	CHECK(Box.IsFull(*Box.RecordAt(Box.PlaceOf(Item))));
	CHECK_FALSE(Box.MayStore({Item}, FPlayerInventory::BoxCapacity));
	REQUIRE(Box.TakeRecords({Bag.Items().begin(), Bag.Items().end()}));
	CHECK(Box.CountItem(Item) == 8);
	CHECK_FALSE(Box.IsFull(*Box.RecordAt(Box.PlaceOf(Item))));
	for (int32 Given = 8; Given < 99; ++Given) { REQUIRE(Box.Store({Item}, false)); }

	// What the game lets her have more of stays as it is.
	Bag.MostTogether = 99;
	Bag.SetCount(Coin, 500);
	CHECK(Bag.CountItem(Coin) == 500);
}

TEST_CASE("Seeds past nine are picked up and kept in her box, and stay hers as the option is taken back", "[Games][GameData][ItemStacks]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FPlay Play = AtRestWith(Found, EReleaseId::PlayStation4Europe, 3640.0f, EItemStacks::NinetyNine);
	FRefinedPlayer& Player = Play.Player();
	const FRefinedParameters& Parameters = Player.Objects->Parameters();
	for (int32 Given = 0; Given < 25; ++Given) { REQUIRE(Player.Inventory.Receive({Seed}, Player.Progress, {}, Parameters)); }
	CHECK(Player.Inventory.CountItem(Seed) == 25);
	for (int32 Given = 0; Given < 12; ++Given) { REQUIRE(Player.ItemBox().Store({Seed}, false)); }
	CHECK(Player.ItemBox().CountItem(Seed) == 12);

	// The option taken back leaves them, and refuses the next.
	Play.Scene->Objects()->Settings().Options.Port.ItemStacks = EItemStacks::Original;
	Play.Run(2);
	int32 Refused = 0;
	FPickupFeedback Feedback;
	Feedback.ShowMessage = [&Refused](int32 Message, int32) { Refused = Message; };
	CHECK_FALSE(Player.Inventory.Receive({Seed}, Player.Progress, {}, Parameters, Feedback));
	constexpr int32 StackIsFull = 744;
	CHECK(Refused == StackIsFull);
	CHECK(Player.Inventory.CountItem(Seed) == 25);
}

TEST_CASE("One of those that lie together is taken out to be changed", "[Simulation][ItemStacks]")
{
	FPlayerInventory Bag;
	Bag.MostTogether = 99;
	for (int32 Given = 0; Given < 3; ++Given) { REQUIRE(Bag.Store({Meal})); }
	REQUIRE(Bag.Store({HealingTonic}));
	Bag.PutInOrder();
	Bag.Chosen = Bag.PlaceOf(Meal);
	FInventoryItem* Part = Bag.PartChosen();
	REQUIRE(Part != nullptr);
	CHECK(Part->Serial != 0);
	CHECK(FPlayerInventory::Pieces(*Part) == 1);
	CHECK(Held(Bag, Meal) == std::vector{2, 1});
	Part->Item = Meal + 1;

	// It stays the chosen one however the bag is put in order.
	REQUIRE(Bag.Store({Fruit}));
	Bag.PutInOrder();
	REQUIRE(Bag.ChosenItem() != nullptr);
	CHECK(Bag.ChosenItem()->Item == Meal + 1);
	CHECK(Held(Bag, Meal) == std::vector{2});
	// One by itself is changed where it lies.
	const int32 Before = Bag.Chosen;
	CHECK(Bag.PartChosen() == Bag.RecordAt(Before));
}

TEST_CASE("What lies together is used, laid out, mixed and sold one by one", "[Games][Interface][GameData][ItemStacks]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = AtRestWith(Found, Release, 3640.0f, EItemStacks::NinetyNine);
	FRefinedPlayer& Her = Play.Player();
	const FStageScreens& Screens = Play.Screens();
	FPlayerInventory& Bag = Her.Inventory;
	Her.Progress.TutorialsDone.set(MixingTaught);
	const auto Give = [&Her](int32 Item, int32 Times, int8 Grade = 0)
	{
		for (int32 Given = 0; Given < Times; ++Given) { REQUIRE(0 <= Her.StoreItem(Item, Grade)); }
	};
	const auto Counts = [&](std::string_view Words) { return Play.Shown(RingView, Words, EGameFont::C); };
	const auto Turned = [&](int32 Item)
	{
		return Play.Until([&]
		{
			const FInventoryItem* Front = Bag.RecordAt(Screens.Menu.View().FrontPlace());
			return Front != nullptr && Front->Item == Item;
		}, ELogicalInput::MenuNext);
	};

	SECTION("The ring tells how many, and one is drunk")
	{
		Give(HealingTonic, 23);
		CHECK(Places(Bag) == 1);
		Play.Tap(ELogicalInput::Triangle);
		REQUIRE(Play.Until([&] { return Screens.Menu.Running(); }));
		REQUIRE(Turned(HealingTonic));
		CHECK(Counts("23") == WithShadow);
		Her.HitPoints = 1;
		Play.Tap(ELogicalInput::MenuConfirm);
		REQUIRE(Play.Until([&] { return Her.Action() != PlayerAction::ItemAction && Bag.CountItem(HealingTonic) == 22; }));
		CHECK(1 < Her.HitPoints);
		Bag.PutInOrder();
		CHECK(Held(Bag, HealingTonic) == std::vector{22});
	}

	SECTION("Food laid out to eat in turn is taken from one place")
	{
		Give(Fruit, 4);
		Play.Tap(ELogicalInput::Triangle);
		REQUIRE(Play.Until([&] { return Screens.Menu.Running(); }));
		REQUIRE(Turned(Fruit));
		CHECK(Counts("4") == WithShadow);
		Play.Tap(ELogicalInput::MenuSquare);
		REQUIRE(Play.Until([&] { return Screens.Food.Count() == 1; }));
		CHECK(Counts("3") == WithShadow);
		REQUIRE(Play.Until([&] { return Screens.Food.Running() && Screens.Food.Count() == 3; }, ELogicalInput::MenuSquare));
		CHECK_FALSE(FPlayerInventory::OnPallet(*Bag.RecordAt(Bag.PlaceOf(Fruit))));
		// What is taken back lies with the others again.
		Play.Tap(ELogicalInput::MenuCancel);
		CHECK(Screens.Food.Count() == 2);
		CHECK(Counts("2") == WithShadow);
		Play.Tap(ELogicalInput::MenuConfirm);
		REQUIRE(Play.Until([&] { return Her.Action() == PlayerAction::Idle && Bag.CountItem(Fruit) == 2; }));
		Bag.PutInOrder();
		CHECK(Held(Bag, Fruit) == std::vector{2});
	}

	SECTION("Mixed into, one of them is the base and the others may be laid")
	{
		Give(KillerCloud, 4, 1);
		Play.Tap(ELogicalInput::Triangle);
		REQUIRE(Play.Until([&] { return Screens.Menu.Running(); }));
		REQUIRE(Turned(KillerCloud));
		Play.Tap(ELogicalInput::MenuSquare);
		REQUIRE(Play.Until([&] { return Screens.Mix.Running(); }));
		REQUIRE(Turned(KillerCloud));
		CHECK(Counts("3") == WithShadow);
		Play.Tap(ELogicalInput::MenuSquare);
		CHECK(Screens.Mix.Count() == 1);
		CHECK(Counts("2") == WithShadow);
		// The recipes looked at and left, all is as it was.
		Play.Tap(ELogicalInput::MenuTriangle);
		REQUIRE(Screens.Mix.Page == FMagicMix::EPage::List);
		Play.Tap(ELogicalInput::MenuCancel);
		REQUIRE(Screens.Mix.Page == FMagicMix::EPage::Pallet);
		CHECK(Counts("2") == WithShadow);
		Play.Tap(ELogicalInput::MenuSquare);
		Play.Tap(ELogicalInput::MenuSquare);
		CHECK(Screens.Mix.Count() == 3);
		CHECK(FPlayerInventory::OnPallet(*Bag.RecordAt(Bag.PlaceOf(KillerCloud))));
		Play.Tap(ELogicalInput::MenuSquare);
		CHECK(Screens.Mix.Count() == 3);
		Play.Tap(ELogicalInput::MenuCancel);
		CHECK(Screens.Mix.Count() == 2);
		const FInventoryItem Made = Screens.Mix.Result();
		Play.Tap(ELogicalInput::MenuConfirm);
		REQUIRE(Play.Until([&] { return Screens.Mix.Closed(); }));
		CHECK(Places(Bag) == 2);
		CHECK(Bag.PlaceOf(Made.Item, Made.Grade) != -1);
		CHECK(Bag.CountItem(KillerCloud) == (Made.Item == KillerCloud ? 2u : 1u));
	}

	SECTION("Stems are laid into a mix out of one place")
	{
		Give(Material, 1);
		Give(Stem, 3);
		Play.Tap(ELogicalInput::Triangle);
		REQUIRE(Play.Until([&] { return Screens.Menu.Running(); }));
		REQUIRE(Turned(Material));
		Play.Tap(ELogicalInput::MenuSquare);
		REQUIRE(Play.Until([&] { return Screens.Mix.Running(); }));
		REQUIRE(Turned(Stem));
		CHECK(Counts("3") == WithShadow);
		Play.Tap(ELogicalInput::MenuSquare);
		Play.Tap(ELogicalInput::MenuSquare);
		REQUIRE(Screens.Mix.Count() == 2);
		Play.Tap(ELogicalInput::MenuConfirm);
		REQUIRE(Play.Until([&] { return Screens.Mix.Closed(); }));
		CHECK(Held(Bag, Stem) == std::vector{1});
		CHECK(Bag.CountItem(Material) == 0);
	}

	SECTION("Sold, each piece laid is paid for")
	{
		Give(KillerCloud, 4, 1);
		Bag.Gold = 0;
		Play.Tap(ELogicalInput::Talk);
		REQUIRE(Play.Until([&] { return Screens.Shop != nullptr && Screens.Shop->Choice.Running(); }, ELogicalInput::MenuConfirm));
		Play.Tap(ELogicalInput::MenuDown);
		Play.Tap(ELogicalInput::MenuConfirm);
		REQUIRE(Play.Until([&] { return Screens.Shop->Sale.Running() && Screens.Menu.Reads(); }));
		Play.Tap(ELogicalInput::MenuSquare);
		const int32 Price = Screens.Shop->Total;
		Play.Tap(ELogicalInput::MenuSquare);
		Play.Tap(ELogicalInput::MenuSquare);
		REQUIRE(Screens.Shop->Sale.Count() == 3);
		CHECK(Screens.Shop->Total == Price * 3);
		Play.Tap(ELogicalInput::MenuConfirm);
		REQUIRE(Screens.Question.Running());
		Play.Tap(ELogicalInput::MenuConfirm);
		REQUIRE(Play.Until([&] { return Bag.Gold == Price * 3; }));
		CHECK(Held(Bag, KillerCloud) == std::vector{1});
	}

	SECTION("They go into her box and out of it one by one, and lie together there too")
	{
		Give(HealingTonic, 3);
		REQUIRE(Her.Objects->AskExchange());
		REQUIRE(Play.Until([&] { return Screens.Exchange != nullptr && Screens.Exchange->Running(); }));
		REQUIRE(Play.Until([&] { return Held(Her.ItemBox(), HealingTonic) == std::vector{2}; }, ELogicalInput::MenuConfirm));
		CHECK(Held(Bag, HealingTonic) == std::vector{1});
	}
}

TEST_CASE("Food that is eaten in several portions is taken out of those it lies with", "[Games][GameData][ItemStacks]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FPlay Play = AtRestWith(Found, EReleaseId::PlayStation4Europe, 3640.0f, EItemStacks::Nine);
	FRefinedPlayer& Her = Play.Player();
	for (int32 Given = 0; Given < 3; ++Given) { REQUIRE(0 <= Her.StoreItem(Meal, 0)); }
	REQUIRE(Held(Her.Inventory, Meal) == std::vector{3});
	Her.HandItem(Her.Inventory.PlaceOf(Meal));
	REQUIRE(Play.Until([&] { return Her.Inventory.CountItem(Meal) == 2; }));
	REQUIRE(Play.Until([&] { return Her.Action() == PlayerAction::Idle; }));
	CHECK(Held(Her.Inventory, Meal) == std::vector{2});
	// What is left of it is another item, by itself.
	CHECK(Places(Her.Inventory) == 2);
	CHECK(PortionsLeft(Her.Inventory.Items().back().Item) == PortionsLeft(Meal) - 1);
}

TEST_CASE("The stem of the grapes she eats lies with those she has, and is thrown from among them", "[Games][GameData][ItemStacks]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FPlay Play = AtRestWith(Found, EReleaseId::PlayStation4Europe, 3640.0f, EItemStacks::NinetyNine);
	FRefinedPlayer& Her = Play.Player();
	FPlayerInventory& Bag = Her.Inventory;
	const auto Uses = [&](int32 Item)
	{
		Her.HandItem(Bag.PlaceOf(Item));
		Play.Run(2);
		REQUIRE(Play.Until([&] { return Her.Action() == PlayerAction::Idle; }));
		Bag.PutInOrder();
	};
	for (int32 Given = 0; Given < 3; ++Given) { REQUIRE(0 <= Her.StoreItem(Grapes, 0)); }
	Uses(Grapes);
	CHECK(Held(Bag, Grapes) == std::vector{2});
	CHECK(Held(Bag, Stem) == std::vector{1});
	Uses(Grapes);
	Uses(Grapes);
	CHECK(Held(Bag, Grapes).empty());
	CHECK(Held(Bag, Stem) == std::vector{3});
	CHECK(Places(Bag) == 1);
	Uses(Stem);
	CHECK(Held(Bag, Stem) == std::vector{2});
}

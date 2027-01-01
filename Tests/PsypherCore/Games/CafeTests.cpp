#include "Formats/MessageSheet.h"
#include "Presentation/Interface/InterfaceLines.h"
#include "Simulation/Npcs/RestaurantCook.h"
#include "Support/InterfaceTexts.h"
#include "Support/RoundWalk.h"

#include <algorithm>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** Cornelius's Valentine, its café and its kitchen, at the third chapter of his story. */
	constexpr int32 Valentine = 1;
	constexpr std::string_view Cafe = "MAPSTAGE09", Kitchen = "MAPSTAGE13";
	constexpr uint32 ThirdChapter = 3;
	/** What the café offers by then: two cakes to take away, and three desserts, the first of which (a coin of Ariel's)
	 * gives 150 experience and 2 most hit points; what the kitchen offers. */
	constexpr std::size_t CafeOffers = 5, KitchenOffers = 6;
	constexpr std::ptrdiff_t FirstEaten = 2;
	constexpr int32 Dessert = 75;
	constexpr std::array<uint32, 3> DessertCoins{1, 0, 0};
	constexpr int32 DessertExperience = 150, DessertMostHitPoints = 2;
	/** The coins: Ariel's, Valentinian, commemorative. */
	constexpr int32 Coins[] = {415, 417, 418};
	/** A host's lines: his greeting and his asking for her order, his promise of it, his presenting of the dish, his
	 * asking whether she will have more, his farewell. */
	constexpr int32 Greets = 977, Asks = 981, Promises = 983, Presents = 984, AsksMore = 985, Parts = 986;
	/** Where she sits at a town's table. */
	constexpr std::size_t TownSeat = 6222;
	/** Too few coins for the dish chosen. */
	constexpr int32 TooFewCoins = 991;
	constexpr int32 PlentyOfCoins = 20;

	/** The views of what a dish gives, of the menu's page and of her coins. */
	constexpr int32 GiftView = 55, PageView = 56, PurseView = 61;
	using FColour = std::array<uint8, 4>;
	/** A dish she can pay for and one she cannot; a price's coin not asked for, and one she has too few of. */
	constexpr FColour CanPay{0x50, 0x18, 0x08, 0xF0}, CannotPay{0xFF, 0x20, 0x00, 0xF0}, Unasked{0x40, 0x40, 0x40, 0xFF},
		Short{200, 30, 30, 0xFF};
	/** The system's line of a dish's experience. */
	constexpr std::size_t ExperienceLine = 998;

	std::ptrdiff_t Coloured(const FRoundWalk& Walk, int32 View, const FColour& Colour)
	{
		return std::ranges::count(TextsOf(Walk.Frame, View), Colour, &Presentation::FTextDrawItem::Colour);
	}

	/** The counts a view draws saying a number, each with its shadow. */
	std::size_t Counted(const FRoundWalk& Walk, int32 View, uint32 Number)
	{
		return CountTexts(Walk.Frame, View, std::to_string(Number), EGameFont::C, EReleaseId::PlayStation4Europe) / 2;
	}

	FRestaurantCook* HostOf(const FRoundWalk& Walk)
	{
		for (FRefinedObject* Object : Walk.Objects().Objects())
		{
			FRefinedNpc* Npc = Object->AsNpc();
			if (Npc != nullptr && Npc->Kind() == FRestaurantCook::HostNumber)
			{
				return static_cast<FRestaurantCook*>(Npc);
			}
		}
		return nullptr;
	}

	/** A scenery item of the stage by its label. */
	const FStageFixtures::FScenery* SceneryOf(const FRoundWalk& Walk, std::string_view Label)
	{
		const int32 Index = Walk.Scene->StageLayers().Find(Label);
		const auto& Scenery = Walk.Objects().Fixtures->Scenery;
		const auto Found = std::ranges::find_if(Scenery,
			[Index](const FStageFixtures::FScenery& Entry) { return Entry.Sprite.Item.ItemIndex == Index; });
		return Found != Scenery.end() ? &*Found : nullptr;
	}

	/** The lines a host says, each once, as frames run until something has come. */
	bool Heard(FRoundWalk& Walk, const FRestaurantCook& Host, std::vector<int32>& Said, const std::function<bool()>& Come,
		int32 Most, std::initializer_list<ELogicalInput> Inputs = {})
	{
		return Walk.Until([&]
		{
			const int32 Line = Host.Spoken().Line;
			if (Line != 0 && (Said.empty() || Said.back() != Line))
			{
				Said.push_back(Line);
			}
			return Come();
		}, Most, Inputs);
	}

	/** Plenty of each coin, a different number of each. */
	void GiveCoins(FRefinedPlayer& Player)
	{
		for (std::size_t Kind = 0; Kind < std::size(Coins); ++Kind)
		{
			const int32 Coin = Coins[Kind];
			for (int32 Given = 0; Given < PlentyOfCoins + static_cast<int32>(Kind); ++Given)
			{
				REQUIRE(0 <= Player.StoreItem(Coin, 0));
			}
		}
	}
}

TEST_CASE("At a town's cafe she comes in to sit, orders a dessert for coins, eats and is seen out", "[Games][Restaurant][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Cornelius, Valentine, Cafe, {}, ThirdChapter);
	FRefinedPlayer& Player = Walk.Player();
	const FRefinedObjects& Objects = Walk.Objects();
	const FCookMenu& Menu = Walk.Screens().Cook;
	GiveCoins(Player);
	REQUIRE(Objects.TownTable() == Restaurant::ETable::Cafe);

	// The host waits at his table, the chair is the character's, and she comes in from the door, the table before her.
	FRestaurantCook* Host = HostOf(Walk);
	REQUIRE(Host != nullptr);
	CHECK(Host->Table() == Restaurant::ETable::Cafe);
	CHECK(Host->Body.Motion.Position == std::array{420.0f, 125.0f});
	const FStageLayers& Layers = Walk.Scene->StageLayers();
	CHECK(Layers.Item(Layers.Find("CHAIR"))->Animation == PlayerCharacter::Cornelius + 1);
	CHECK(Player.Action() == PlayerAction::ComingToTable);
	Walk.Run(1);
	CHECK(Player.Body.Motion.Position[0] == Catch::Approx(100.5f));
	const FStageFixtures::FScenery* Table = SceneryOf(Walk, "TABLE");
	REQUIRE(Table != nullptr);
	CHECK((Table->Sprite.Sprite.Flags & Simulation::SpriteFlags::OffsetPriority) != 0);
	CHECK(Table->Sprite.Sprite.Priority == Player.DrawnLayer() + 1);

	// She sits at her place as he greets her, and he asks for her order.
	std::vector<int32> Said;
	REQUIRE(Heard(Walk, *Host, Said, [&] { return Player.Action() == PlayerAction::Seated; }, 600));
	CHECK(Player.Body.Motion.Position[0] == Objects.Parameters().Float(TownSeat));
	CHECK(Player.SitsAtTable());
	REQUIRE(Heard(Walk, *Host, Said, [&] { return Menu.Running(); }, 900));
	CHECK(Said == std::vector{Greets, Asks});

	// The café's list: its desserts of the story so far.
	CHECK(Menu.Table() == Restaurant::ETable::Cafe);
	REQUIRE(Menu.Listed().size() == CafeOffers);

	// She chooses the first that is eaten at the table, and pays for it in coins.
	Walk.Run(30);
	for (std::ptrdiff_t Line = 0; Line < FirstEaten; ++Line)
	{
		Walk.Run(1, {ELogicalInput::MenuDown});
		Walk.Run(1);
	}
	REQUIRE(Walk.Until([&] { return Menu.Line() == FirstEaten; }, 30));

	// Each line in the colour of one she can pay for; the dessert's price, of one coin of Ariel's and none of the others,
	// greyed; her coins beside the page; what it gives by its paid measures, without more for a first time.
	CHECK(Coloured(Walk, PageView, CanPay) == static_cast<std::ptrdiff_t>(CafeOffers));
	CHECK(Coloured(Walk, PageView, Unasked) == 2);
	CHECK(Counted(Walk, PageView, 1) == 1);
	CHECK(Counted(Walk, PageView, 0) == 2);
	for (const int32 Coin : Coins)
	{
		CHECK(Counted(Walk, PurseView, Player.Inventory.CountItem(Coin)) == 1);
	}
	const auto System = Walk.Files->Read("msgsheet/SystemMsg.fms");
	REQUIRE(System);
	const auto Lines = ReadMessageSheet(*System, Walk.Platform);
	REQUIRE(Lines);
	const Presentation::FLineFilling Filling = DessertExperience;
	CHECK(CountTexts(Walk.Frame, GiftView, Presentation::FillLine(Lines->Messages[ExperienceLine], {&Filling, 1}), EGameFont::A,
		EReleaseId::PlayStation4Europe) == 1);
	CHECK(TextsOf(Walk.Frame, GiftView).size() == 4);
	std::array<uint32, 3> Before{};
	for (std::size_t Coin = 0; Coin < Before.size(); ++Coin)
	{
		Before[Coin] = Player.Inventory.CountItem(Coins[Coin]);
	}
	Walk.Run(1, {ELogicalInput::MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Running(); }, 120));
	Walk.Run(1, {ELogicalInput::MenuConfirm});
	REQUIRE(Walk.Until([&] { return Menu.Closed(); }, 120));
	CHECK(Menu.Dish == Dessert);
	for (std::size_t Coin = 0; Coin < Before.size(); ++Coin)
	{
		CHECK(Player.Inventory.CountItem(Coins[Coin]) == Before[Coin] - DessertCoins[Coin]);
	}

	// He promises it, fetches it, presents it and lets it down; she eats it, by its paid measures.
	Player.Objects->Settings.Options.Port.Rewards.Set(EReward::MostHitPoints, ERewardRate::Double);
	const int32 Experience = Player.Experience, MostEaten = Player.EatenHitPoints;
	REQUIRE(Heard(Walk, *Host, Said, [&] { return Player.Action() == PlayerAction::Dining; }, 3000));
	REQUIRE(Heard(Walk, *Host, Said, [&] { return Host->Action() == CookAction::Finishing; }, 6000));
	Walk.Run(2);
	CHECK(Player.Experience - Experience == DessertExperience);
	CHECK(Player.EatenHitPoints - MostEaten == 2 * DessertMostHitPoints);

	// Asked whether she will have more, she leaves the menu; he sees her out, and she walks out of the door.
	REQUIRE(Heard(Walk, *Host, Said, [&] { return Menu.Running(); }, 2000));
	Walk.Run(30);
	Walk.Run(1, {ELogicalInput::MenuCancel});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Running(); }, 120));
	Walk.Run(1, {ELogicalInput::MenuConfirm});
	REQUIRE(Heard(Walk, *Host, Said, [&] { return Player.Action() == PlayerAction::WalkingOut; }, 900));
	CHECK(Said == std::vector{Greets, Asks, Promises, Presents, AsksMore, Parts});
	CHECK_FALSE(Player.SitsAtTable());
	REQUIRE(Walk.Until([&] { return Walk.Label() != Cafe; }, 900));
}

TEST_CASE("A town's kitchen lists its dishes for coins and refuses an order she cannot pay for", "[Games][Restaurant][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Cornelius, Valentine, Kitchen, {}, ThirdChapter);
	FRefinedPlayer& Player = Walk.Player();
	const FCookMenu& Menu = Walk.Screens().Cook;
	FRestaurantCook* Host = HostOf(Walk);
	REQUIRE(Host != nullptr);
	CHECK(Host->Table() == Restaurant::ETable::Kitchen);
	CHECK(Host->Body.Motion.Position == std::array{420.0f, 127.0f});
	REQUIRE(Walk.Until([&] { return Menu.Running(); }, 1500));

	CHECK(Menu.Table() == Restaurant::ETable::Kitchen);
	REQUIRE(Menu.Listed().size() == KitchenOffers);

	// Without the coins for it, the dish chosen is refused and the list stays.
	for (const int32 Coin : Coins)
	{
		while (0 < Player.Inventory.CountItem(Coin))
		{
			Player.Inventory.TakeOneAt(Player.Inventory.PlaceOf(Coin));
		}
	}
	Walk.Run(30);
	CHECK(Coloured(Walk, PageView, CannotPay) == static_cast<std::ptrdiff_t>(KitchenOffers));
	CHECK(Counted(Walk, PurseView, 0) == std::size(Coins));
	CHECK(0 < Coloured(Walk, PageView, Short));
	CHECK(Coloured(Walk, PageView, Short) + Coloured(Walk, PageView, Unasked) == std::ssize(Coins));
	Walk.Run(1, {ELogicalInput::MenuConfirm});
	Walk.Run(2);
	CHECK(Walk.Screens().Message.Message() == TooFewCoins);
	CHECK(Menu.Running());
	CHECK_FALSE(Walk.Screens().Question.Running());
}

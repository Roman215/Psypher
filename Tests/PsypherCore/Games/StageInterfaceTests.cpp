#include "Presentation/Interface/InterfaceLines.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/Shop.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;
using Presentation::PaddedNumber;

namespace
{
	/** The views of the interface's screens, of the pallet a merchant is sold from, and of what stands over them all. */
	constexpr int32 ScreensView = 61, SaleView = 58, OverView = 62;
	constexpr int32 RingView = 57, PanelView = 58;

	constexpr int32 Fruit = 8, PowerStone = 252, Seed = 244, Mandragora = 246, KillerCloud = 385;
	constexpr int32 MixingTaught = 3;
	/** The message when no more may lie about the stage. */
	constexpr int32 TooMany = 0x8C;
}

TEST_CASE("The keys asked for at a door stand under no category's name", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	constexpr int32 Key = 631, DoorTrigger = 7;
	constexpr std::size_t Foods = 712;
	FStageRound Round;
	Round.Character = PlayerCharacter::Gwendolyn;
	Round.Number = 7;
	const auto At = [&](std::optional<std::array<float, 2>> Place)
	{
		return FPlay::On(Found, Release, "Round/GWE/5_Volkenon.orb", "MAPSTAGE55", Round, Place);
	};
	std::optional<std::array<float, 2>> Door;
	{
		const FPlay Play = At({});
		const FStageLayers& Layers = Play.Scene->StageLayers();
		for (int32 Index = 1; Index <= Layers.ItemCount() && !Door; ++Index)
		{
			const FAIFields* Rule = Layers.Rule(Index);
			if (Rule != nullptr && Rule->Trigger == DoorTrigger)
			{
				Door = Layers.Item(Index)->InteractionPoint;
			}
		}
	}
	REQUIRE(Door);
	FPlay Play = At(std::array{(*Door)[0] - 30.0f, (*Door)[1]});
	FRefinedPlayer& Player = Play.Player();
	const FStageScreens& Screens = Play.Screens();
	REQUIRE(0 <= Player.StoreItem(Fruit, 0));
	REQUIRE(0 <= Player.StoreItem(Key, 0));
	Play.Run(60);
	REQUIRE(Player.DoorInReach() != 0);

	// Her bag's ring tells what kind of things it holds.
	Play.Tap(ELogicalInput::Triangle);
	REQUIRE(Play.Until([&] { return Screens.Menu.Running(); }));
	CHECK(Play.Shown(PanelView, Play.Lines[Foods], EGameFont::A) != 0);
	REQUIRE(Play.Until([&] { return Screens.Menu.Closed() && Player.Action() == PlayerAction::Idle; }, ELogicalInput::MenuCancel));

	Play.Run(2, {ELogicalInput::Up, ELogicalInput::Interact});
	REQUIRE(Play.Until([&] { return Screens.Keys != nullptr && Screens.Keys->Running(); }));
	CHECK(Play.Named(OverView, Key) == 1);
	CHECK(TextsOf(Play.Frame, PanelView).empty());
}

TEST_CASE("The stage's interface draws the screens that are up, and nothing of those they hold", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 3640.0f);
	FRefinedPlayer& Player = Play.Player();
	const FStageScreens& Screens = Play.Screens();
	Player.Progress.TutorialsDone.set(MixingTaught);
	Player.Inventory.Gold = 12345;
	for (const int32 Item : {PowerStone, Seed, Mandragora, Mandragora, KillerCloud})
	{
		REQUIRE(0 <= Player.StoreItem(Item, 1));
	}
	Play.Run(60);

	// The ring names its front item, whose picture glows.
	Play.Tap(ELogicalInput::Triangle);
	REQUIRE(Play.Until([&] { return Screens.Menu.Running(); }));
	CHECK(Play.Named(OverView, KillerCloud) == 1);
	CHECK(std::ranges::any_of(Play.Frame.Views()[RingView].Items, [](const Presentation::FDisplayItem& Item)
	{
		const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
		return Sprite != nullptr && 0 < Sprite->FogBlend;
	}));

	// The recipes lie over the ring, which is neither run nor drawn behind them.
	Play.Tap(ELogicalInput::MenuSquare);
	REQUIRE(Play.Until([&] { return Screens.Mix.Running(); }));
	CHECK(Play.Named(OverView, Mandragora) == 1);
	Play.Tap(ELogicalInput::MenuTriangle);
	REQUIRE(Screens.Mix.Page == FMagicMix::EPage::List);
	CHECK(Play.Named(OverView, Mandragora) == 0);
	Play.Tap(ELogicalInput::MenuCancel);
	REQUIRE(Screens.Mix.Page == FMagicMix::EPage::Pallet);
	CHECK(Play.Named(OverView, Mandragora) == 1);
	REQUIRE(Play.Until([&] { return Screens.Mix.Closed() && Screens.Menu.Running(); }, ELogicalInput::MenuCancel));

	// So with her equipment, whose list names the accessory in its own view.
	REQUIRE(Play.Until([&] { return Play.Named(OverView, PowerStone) == 1; }, ELogicalInput::MenuNext));
	Play.Tap(ELogicalInput::MenuEquip);
	REQUIRE(Play.Until([&] { return Screens.Equip.Step() == FEquipScreen::AtPlaces; }));
	CHECK(Play.Named(OverView, PowerStone) == 0);
	CHECK(Play.Named(ScreensView, PowerStone) == 1);
	REQUIRE(Play.Until([&] { return Screens.Equip.Closed() && Screens.Menu.Running(); }, ELogicalInput::MenuCancel));
	CHECK(Play.Named(OverView, PowerStone) == 1);
	CHECK(Play.Named(ScreensView, PowerStone) == 0);
	REQUIRE(Play.Until([&] { return Screens.Menu.Closed(); }, ELogicalInput::MenuCancel));

	// The merchant's shop: her purse over what she may do.
	Play.Tap(ELogicalInput::Talk);
	REQUIRE(Play.Until([&] { return Screens.Shop != nullptr && Screens.Shop->Choice.Running(); }, ELogicalInput::MenuConfirm));
	CHECK(Play.Shown(ScreensView, PaddedNumber(12345, 6) + "G", EGameFont::C) == 1);

	// What she lays out to sell, and its price, stand while she is asked whether she sells it.
	Play.Tap(ELogicalInput::MenuDown);
	Play.Tap(ELogicalInput::MenuConfirm);
	REQUIRE(Play.Until([&] { return Screens.Shop->Sale.Running() && Screens.Menu.Reads(); }));
	Play.Tap(ELogicalInput::MenuSquare);
	REQUIRE(Screens.Shop->Sale.Count() == 1);
	const int32 Price = Screens.Shop->Total;
	REQUIRE(0 < Price);
	const std::string Total = PaddedNumber(Price, 6) + "G";
	CHECK(Play.Shown(SaleView, Total, EGameFont::C) == 1);
	Play.Tap(ELogicalInput::MenuConfirm);
	REQUIRE(Screens.Question.Running());
	CHECK(Play.Shown(SaleView, Total, EGameFont::C) == 1);
	Play.Tap(ELogicalInput::MenuConfirm);
	REQUIRE(Play.Until([&] { return Player.Inventory.Gold == 12345 + Price; }));
	REQUIRE(Play.Until([&] { return Screens.Shop->Choice.Running(); }, ELogicalInput::MenuCancel));
	CHECK(Play.Shown(ScreensView, PaddedNumber(12345 + Price, 6) + "G", EGameFont::C) == 1);

	// The wares: the pieces taken are reckoned on their line and under them all, in red past her purse.
	Play.Tap(ELogicalInput::MenuUp);
	Play.Tap(ELogicalInput::MenuConfirm);
	REQUIRE(Play.Until([&] { return Screens.Shop->Wares.Running(); }));
	const std::vector<FShopLine>& Wares = Screens.Shop->Wares.Lines();
	REQUIRE(1 < Wares.size());
	Play.Tap(ELogicalInput::MenuDown);
	Play.Tap(ELogicalInput::MenuRight);
	Play.Tap(ELogicalInput::MenuRight);
	const int32 Cost = 2 * Shop::BuyingPrice(Wares[1], Player, Play.Scene->Objects()->Objects().Settings);
	CHECK(Play.Named(ScreensView, Wares[1].Item) == 1);
	CHECK(Play.Shown(ScreensView, PaddedNumber(Cost, 5) + "G", EGameFont::C) == 1);
	const std::string Sum = PaddedNumber(Cost, 6) + " G";
	CHECK(Play.Shown(ScreensView, Sum, EGameFont::C) == 1);
	const auto Reds = [&Play]
	{
		return std::ranges::count(TextsOf(Play.Frame, ScreensView), std::array<uint8, 4>{0xFF, 0x00, 0x00, 0xFF},
			&Presentation::FTextDrawItem::Colour);
	};
	CHECK(Reds() == 0);
	Player.Inventory.Gold = Cost - 1;
	Play.Run(1);
	CHECK(Reds() == 1);

	// A message after one that was let go as it opened opens as slowly as any.
	FMessageDialog& Message = Player.Objects->Screens.Message;
	const auto OpensOver = [&]
	{
		Message.ShowFor(TooMany, 600);
		int32 Frames = 0;
		for (; Frames < 100 && !Message.Running(); ++Frames) { Play.Run(1); }
		Message.Dismiss();
		return Frames;
	};
	const int32 Whole = OpensOver();
	CHECK(5 < Whole);
	Message.ShowFor(TooMany, 600);
	Play.Run(Whole / 2);
	Message.Dismiss();
	CHECK(OpensOver() == Whole);
}

#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicSeller.h"
#include "Simulation/Classic/ClassicShop.h"
#include "Support/ClassicEncounter.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"

#include <optional>

using namespace Psypher;
using namespace Psypher::Simulation;
using Tests::FEncounter;

namespace
{
	/** The game around a seller's shop: the shop kept, the cockpit put away and back, the hints, and a question answered. */
	struct FShops final : IClassicShops
	{
		FClassicShop& OpenShop(FClassicActor& Seller) override { return Dealt.emplace(Seller); }
		FClassicShop* Shop() override { return Dealt ? &*Dealt : nullptr; }
		void CloseShop() override
		{
			Dealt.reset();
			++Closed;
		}
		void ShowCockpit(bool bShown) override { Cockpit.push_back(bShown); }
		void Hint(int32 Message) override { Hinted = Message; }
		void Ask(int32 Message) override { Asked.push_back(Message); }
		EAnswer Answer() override { return std::exchange(Given, EAnswer::None); }

		std::optional<FClassicShop> Dealt;
		std::vector<bool> Cockpit;
		std::vector<int32> Asked;
		int32 Hinted = 0, Closed = 0;
		EAnswer Given = EAnswer::None;
	};

	struct FTalks final : IClassicTalks
	{
		bool Ready(FClassicActor& Owner, std::string_view Scene, std::string_view Words, bool bHoldsHer) override
		{
			Asked.push_back(Owner.Name + ' ' + std::string(Scene) + ' ' + std::string(Words) + (bHoldsHer ? " holds" : ""));
			return true;
		}
		uint8 MoodOf(std::string_view) const override { return 0; }
		void PlayTalk() override { ++Played; }
		void LeaveTalk() override {}
		void ShowPanes(bool) override {}
		void Voice(int32) override {}
		bool IsVoiceReady() const override { return true; }
		void Says(FClassicActor&, const std::array<float, 2>&, int32) override {}
		bool IsVoiced() const override { return false; }
		void Hush() override {}
		void Marks(FClassicActor&) override {}
		void MarksNoMore() override {}

		std::vector<std::string> Asked;
		int32 Played = 0;
	};

	/** The items that lie about in the area, and those of them that may be taken. */
	int32 ItemsOf(const FClassicWorld& World, uint16 Item)
	{
		int32 Found = 0;
		for (const auto& Actor : World.Actors())
		{
			const FClassicItem* Each = Actor->AsItem();
			Found += Each != nullptr && !Each->bGone && Each->MayBeTaken() && Each->What().Item == Item ? 1 : 0;
		}
		return Found;
	}
}

TEST_CASE("Classic's purse pays out of its kinds, takes back what was paid, and gives change in tens and ones", "[Simulation][ClassicSellers]")
{
	FClassicPurse Purse;
	Purse.Set(2, 3);
	Purse.Set(4, 7);
	// Each kind's coin lies in the place it came to first, and stays there with none of it left.
	CHECK(Purse.KindAt(0) == 2);
	CHECK(Purse.KindAt(1) == 4);
	CHECK(Purse.KindAt(2) == -1);
	const int32 Before = Purse.Worth();
	CHECK(Before == 3 * FClassicPurse::WorthOf(2) + 7 * FClassicPurse::WorthOf(4));

	CHECK(Purse.Pay(2, 2));
	CHECK(Purse.Count(2) == 1);
	CHECK(Purse.PaidOf(2) == 2);
	CHECK(Purse.Paid() == 2 * FClassicPurse::WorthOf(2));
	CHECK_FALSE(Purse.Pay(4, 9));
	CHECK(Purse.Count(4) == 0);
	CHECK(Purse.KindAt(1) == 4);
	CHECK(Purse.PaidOf(4) == 7);
	Purse.TakeBack(4, 10);
	CHECK(Purse.Count(4) == 7);
	CHECK(Purse.PaidOf(4) == 0);
	Purse.GiveBack();
	CHECK(Purse.Worth() == Before);
	CHECK(Purse.Paid() == 0);

	Purse.Receive(23);
	CHECK(Purse.Count(FClassicPurse::Tens) == 2);
	CHECK(Purse.Count(FClassicPurse::Ones) == 10);
	CHECK(Purse.KindAt(2) == static_cast<int32>(FClassicPurse::Tens));
	Purse.Set(FClassicPurse::Ones, 5000);
	CHECK(Purse.Count(FClassicPurse::Ones) == FClassicPurse::MostOfKind);
}

TEST_CASE("Classic's shop: its menu goes round, its goods are counted within the room there is, and what she cannot pay is left", "[Simulation][ClassicSellers][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	FEncounter Encounter(Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
	FClassicPlayer& Her = *Encounter.Her;
	FClassicShop Shop(Her);
	const auto Play = [&](const std::string& Script) { Encounter.Play(Script, [&](int32) { Shop.Step(Encounter.Pad, Her.Purse, Encounter.World); }); };

	// With nothing to tell of its drawing each window opens and shuts at once.
	Shop.Show(EClassicShopWindow::Menu, nullptr);
	Play("1");
	CHECK(Shop.StateOf(EClassicShopWindow::Menu) == FClassicShop::EState::Open);
	Play("1:U 1");
	CHECK(Shop.Row() == FClassicShop::EMenu::Leaves);
	Play("1:D 1 1:D 1");
	CHECK(Shop.Row() == FClassicShop::EMenu::Sells);
	Play("1:X 1");
	CHECK_FALSE(Shop.IsUp(EClassicShopWindow::Menu));
	CHECK(Shop.Row() == FClassicShop::EMenu::Sells);

	// So many things lie about that there is room for three more.
	const std::span<const FClassicWare> Goods = ClassicGoods(0);
	REQUIRE(Goods.size() == 6);
	for (int32 Each = 0; Each < FClassicShop::MostLying - 3; ++Each)
	{
		(void)FClassicItem::Given(Encounter.World, Encounter.Flags, *FClassicCarried::Of(Goods[0].Item), {4000.0f, 1000.0f});
	}
	Shop.Fill(Goods);
	Shop.Show(EClassicShopWindow::Goods, nullptr);
	Play("1 1:R 1 1:D 1 1:R 1 1:R 1");
	CHECK(Shop.Chosen() == 1);
	CHECK(std::vector<int32>(Shop.Counts().begin(), Shop.Counts().end()) == std::vector<int32>{1, 2, 0, 0, 0, 0});
	CHECK(Shop.Price == Shop.PriceOf(0) + 2 * Shop.PriceOf(1));
	CHECK(Shop.SaysNoRoom() == 0);
	Play("1:R");
	CHECK(Shop.Counts()[1] == 2);
	CHECK(Shop.SaysNoRoom() == FClassicShop::NoRoomFor);
	Play("1:L");
	CHECK(Shop.SaysNoRoom() == 0);
	// Down past the last of those shown the first shown follows.
	Play("1:D 1 1:D 1 1:D 1 1:D 1 1:D 1");
	CHECK(Shop.Chosen() == 5);
	CHECK(Shop.FirstShown() == 1);

	// Her purse holds less than the price: what she chose is left, its price still told.
	Play("1:X 1");
	CHECK_FALSE(Shop.IsUp(EClassicShopWindow::Goods));
	CHECK(Shop.Result() == FClassicShop::EResult::CannotPay);
	CHECK(Shop.Price == Shop.PriceOf(0) + Shop.PriceOf(1));

	// Left, there is nothing to pay.
	Shop.Fill(Goods);
	Shop.Show(EClassicShopWindow::Goods, nullptr);
	Play("1 1:R 1 1:O 1");
	CHECK(Shop.Result() == FClassicShop::EResult::Left);
	CHECK(Shop.Price == 0);
}

TEST_CASE("Gwendolyn deals with one of Classic's sellers: it greets her in its talk, buys what she sells, sells to her what she pays for, and bids her farewell",
	"[Simulation][ClassicSellers][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	FEncounter Encounter(Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
	FClassicWorld& World = Encounter.World;
	const FClassicTalkerKind* const Kind = FindClassicSeller("vendor_npc01");
	REQUIRE(Kind != nullptr);
	FClassicActor& Made = World.Add(MakeClassicSeller(World, Encounter.Flags, *Kind, 0));
	Made.Place = {5120.0f, 1000.0f};
	FClassicTalker& It = *Made.AsCharacter()->AsTalker();
	REQUIRE(It.AsSeller() != nullptr);
	It.Name = "seller";
	It.Settle(0.0f, "TALK01", "WORDS01");
	FTalks Talks;
	FShops Shops;
	World.Talks = &Talks;
	World.Shops = &Shops;

	FClassicPlayer& Her = *Encounter.Her;
	const uint16 Sold = 0x45, Bought = ClassicGoods(0)[0].Item;
	REQUIRE(Her.Bags.Put(*FClassicCarried::Of(Sold)));
	const int32 Price = FindClassicItem(Bought)->Worth;
	Her.Purse.Set(0, Price / FClassicPurse::WorthOf(0) + 2);
	std::vector<uint8> Hers, Its;
	const auto Play = [&](const std::string& Script)
	{
		Encounter.Play(Script, [&](int32)
		{
			if (Shops.Dealt) { Shops.Dealt->Step(Encounter.Pad, Her.Purse, World); }
			if (Hers.empty() || Hers.back() != Her.State()) { Hers.push_back(Her.State()); }
			if (Its.empty() || Its.back() != It.State()) { Its.push_back(It.State()); }
		});
	};

	// Spoken to, it turns to her, opens its shop and plays its talk, which holds her.
	Play("20 1:S 300");
	CHECK(Its == std::vector<uint8>{FClassicActor::Idle, FClassicSeller::SpokenTo, FClassicActor::InScene});
	CHECK(Talks.Asked == std::vector<std::string>{"seller TALK01 WORDS01 holds"});
	CHECK(Talks.Played == 1);
	CHECK(Shops.Cockpit == std::vector<bool>{false});
	REQUIRE(Shops.Dealt);
	Her.bTalkHolds = true;
	Her.SceneEnds();
	It.SceneEnds();
	Hers.clear();
	Play("30");
	CHECK(Her.State() == FClassicActor::InScene);
	CHECK(It.State() == FClassicSeller::Asks);
	FClassicShop& Shop = *Shops.Dealt;
	CHECK(Shop.IsUp(EClassicShopWindow::Menu));
	CHECK(Shop.IsUp(EClassicShopWindow::Worth));

	// She sells it what she carries, at a fifth of its worth.
	const FClassicItemRecord& Record = *FindClassicItem(Sold);
	const int32 Worth = Record.Worth / 5;
	const int32 Had = Her.Purse.Worth();
	Play("1:D 5 1:X 120");
	CHECK(It.State() == FClassicSeller::Buys);
	CHECK(Her.State() == ClassicDoes::Sells);
	CHECK(Shop.Price == Worth);
	Play("1:X 5");
	CHECK(Shops.Asked == std::vector<int32>{0x72B});
	Shops.Given = IClassicShops::EAnswer::Yes;
	Play("5");
	CHECK(Her.Purse.Worth() == Had + Worth);
	CHECK(Her.Bags.Now().InHand() == nullptr);
	Play("1:O 120");
	CHECK(Her.State() == ClassicDoes::AtSeller);
	CHECK(It.State() == FClassicSeller::Asks);
	CHECK(Shop.IsUp(EClassicShopWindow::Menu));

	// She buys one of its first goods, held up before her, and pays for it out of her purse.
	const int32 Has = Her.Purse.Worth();
	Play("1:U 5 1:X 30");
	CHECK(It.State() == FClassicSeller::ShowsGoods);
	CHECK(It.AsSeller()->Shown().size() == ClassicGoods(0).size());
	Play("1:X 300");
	CHECK(Shop.Counts()[0] == 1);
	CHECK(Her.State() == ClassicDoes::Pays);
	CHECK(Shop.IsUp(EClassicShopWindow::Coins));
	CHECK(Shop.IsUp(EClassicShopWindow::Paid));
	std::string Paying;
	for (int32 Coin = 0; Coin * FClassicPurse::WorthOf(0) < Price; ++Coin) { Paying += " 1:U 3"; }
	Play(Paying);
	CHECK(Her.Purse.Paid() >= Price);
	Hers.clear();
	Its.clear();
	Play("1:X 600");
	CHECK(Hers.front() == ClassicDoes::Pays);
	CHECK(std::ranges::find(Hers, ClassicDoes::AtSeller) != Hers.end());
	CHECK(std::ranges::find(Its, FClassicSeller::Farewell) != Its.end());
	CHECK(It.State() == FClassicActor::Idle);
	CHECK(Her.Purse.Worth() == Has - Price);
	CHECK(Her.Purse.Paid() == 0);
	CHECK(ItemsOf(World, Bought) == 1);
	CHECK_FALSE(Shops.Dealt);
	CHECK(Shops.Cockpit == std::vector<bool>{false, true});
	CHECK(Her.State() != FClassicActor::InScene);
}

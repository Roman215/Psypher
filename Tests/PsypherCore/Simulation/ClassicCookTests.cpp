#include "Simulation/Classic/ClassicCook.h"
#include "Simulation/Classic/ClassicFade.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicKitchen.h"
#include "Simulation/Classic/ClassicShop.h"
#include "Simulation/Classic/ClassicTrophies.h"
#include "Support/ClassicEncounter.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"

#include <cstdlib>
#include <optional>

using namespace Psypher;
using namespace Psypher::Simulation;
using Tests::FEncounter;

namespace
{
	/** The game around a cook: its menu kept, the pad, the lines said, a question answered yes or no, and the way out. */
	struct FKitchens final : IClassicKitchens, IClassicShops
	{
		explicit FKitchens(const FClassicPad& InPad) : Buttons(InPad) {}

		FClassicKitchen& OpenKitchen(EClassicKitchen Of, FClassicKitchenKept& Where) override
		{
			Menu.reset();
			++Opened;
			return Menu.emplace(Of, Where);
		}
		FClassicKitchen* Kitchen() override { return Menu ? &*Menu : nullptr; }
		void CloseKitchen() override
		{
			if (Menu) { Menu->Clear(); }
			Menu.reset();
		}
		const FClassicPad& Pad() const override { return Buttons; }
		void Say(int32 Message) override { Said = Message; }
		bool TellsGrowth() const override { return false; }
		bool LeaveByFirstWay() override
		{
			++Left;
			return true;
		}

		FClassicShop& OpenShop(FClassicActor&) override { std::abort(); }
		FClassicShop* Shop() override { return nullptr; }
		void CloseShop() override {}
		void ShowCockpit(bool) override {}
		void Hint(int32) override {}
		void Ask(int32 Message) override { Asked.push_back(Message); }
		EAnswer Answer() override { return Asked.size() <= Answered ? EAnswer::None : Answers[Answered++ % Answers.size()]; }

		const FClassicPad& Buttons;
		std::optional<FClassicKitchen> Menu;
		std::vector<int32> Asked;
		std::vector<EAnswer> Answers{EAnswer::Yes};
		std::size_t Answered = 0;
		int32 Said = 0, Opened = 0, Left = 0;
	};

	/** One more of an item in her bags, whole. */
	void Give(FClassicPlayer& Her, uint16 Item) { REQUIRE(Her.Bags.Put(*FClassicCarried::Of(Item))); }

	/** How many of an item her bags hold. */
	int32 Holds(const FClassicPlayer& Her, uint16 Item)
	{
		int32 Found = 0;
		for (const FClassicBag& Bag : Her.Bags.All())
		{
			for (std::size_t Place = 0; Place < Bag.Places(); ++Place) { Found += Bag.At(Place) && Bag.At(Place)->Item == Item ? 1 : 0; }
		}
		return Found;
	}

	/** The restaurant's recipe that gives a thing in its place, the one that teaches it, and one that is eaten, with what it takes. */
	constexpr std::size_t Gift = 0, Meal = 2;
	constexpr uint16 TeachesGift = 0x6B, TeachesMeal = 0x6D, Given = 0x69, Coin = 0x1A;
	constexpr std::size_t CoinKind = Coin - ClassicItem::FirstCoin;
}

TEST_CASE("Classic's kitchens: their recipes as the original's tables have them, and which of them she knows", "[Simulation][ClassicCooks]")
{
	const std::span<const FClassicRecipe> Restaurant = ClassicRecipes(EClassicKitchen::Restaurant), Cafe = ClassicRecipes(EClassicKitchen::Cafe);
	REQUIRE(Restaurant.size() == 34);
	REQUIRE(Cafe.size() == 26);
	CHECK(Restaurant[Gift].Gives == Given);
	CHECK(Restaurant[Gift].TaughtBy == TeachesGift);
	CHECK(Restaurant[Gift].Name == 0x547);
	CHECK(Restaurant[Gift].GivenLine == 0x583);
	CHECK(Restaurant[Meal].Mends == 600);
	CHECK(Restaurant[Meal].Grows == 7);
	CHECK(Restaurant[Meal].Experience == 1200);
	CHECK(std::vector<uint16>(Restaurant[Meal].Takes.begin(), Restaurant[Meal].Takes.end()) == std::vector<uint16>{0x4A, 0x14, Coin, 0, 0, 0});
	CHECK(Restaurant[33].Experience == 9999);
	CHECK(Cafe[25].Eats == 3);
	CHECK(Cafe[25].Mends == 8000);
	CHECK(ClassicRecipeLearnt(EClassicKitchen::Cafe, 2) == 0x264);
	CHECK(ClassicRecipeEaten(EClassicKitchen::Restaurant, 2) == 0x142);

	// What nothing teaches is known from the first; the rest once they are learnt.
	FClassicFlags Flags;
	for (const EClassicKitchen Kitchen : {EClassicKitchen::Restaurant, EClassicKitchen::Cafe})
	{
		const std::span<const FClassicRecipe> All = ClassicRecipes(Kitchen);
		for (std::size_t Index = 0; Index < All.size(); ++Index)
		{
			CHECK(KnowsClassicRecipe(Flags, Kitchen, Index) == (All[Index].TaughtBy == 0 && All[Index].After == 0));
		}
	}
	Flags.SetBit(ClassicRecipeLearnt(EClassicKitchen::Restaurant, Gift), true);
	CHECK(KnowsClassicRecipe(Flags, EClassicKitchen::Restaurant, Gift));
	CHECK(FindClassicCookeryArt("Cook_Cafe") != nullptr);
	CHECK(FindClassicCookeryArt("cook_nobody") == nullptr);
}

TEST_CASE("Classic's kitchen menu: its pages go round, a row is pointed at, what she lacks is told, and what she has is paid", "[Simulation][ClassicCooks][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	FEncounter Encounter(Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
	FClassicPlayer& Her = *Encounter.Her;
	REQUIRE(Her.Bags.Add(8));
	FKitchens Kitchens(Encounter.Pad);
	Encounter.World.Shops = &Kitchens;
	FClassicKitchenKept Kept;
	std::optional<FClassicKitchen> Menu(std::in_place, EClassicKitchen::Restaurant, Kept);
	const auto Play = [&](const std::string& Script) { Encounter.Play(Script, [&](int32) { Menu->Step(Encounter.Pad, Encounter.World, Her, Encounter.Flags); }); };

	// It is chosen from as soon as it begins to slide in; six pages of six, round and round.
	Play("1");
	CHECK(Menu->Part() == FClassicKitchen::EPart::Chooses);
	CHECK(Menu->Pages() == 6);
	CHECK(Menu->Slide() < FClassicKitchen::Out);
	Play("1:R 1");
	CHECK(Menu->Page() == 1);
	Play("1:L 1 1:L 1");
	CHECK(Menu->Page() == 5);
	CHECK(Menu->RecipeOf(3) != nullptr);
	CHECK(Menu->RecipeOf(4) == nullptr);
	Play("1:R 1");
	CHECK(Menu->Page() == 0);

	// The first way down points at the row it is on; one not known shows nothing it takes, and taken says so.
	Play("1:D 1");
	CHECK(Menu->Pointer() == FClassicKitchen::PointerOn);
	CHECK(Menu->Row() == 0);
	CHECK(Menu->Ingredients()[0].Mark == FClassicKitchen::EMark::None);
	Play("1:X");
	CHECK(Menu->Says() == FClassicKitchen::SaysUnknown);
	CHECK(Menu->Names() == std::optional<int32>(0));

	// A known one that she lacks something for says that; given it all, it is asked and ordered.
	Encounter.Flags.SetBit(ClassicRecipeLearnt(EClassicKitchen::Restaurant, Meal), true);
	Play("1 1:D 1 1:D 1");
	REQUIRE(Menu->Row() == 2);
	CHECK(Menu->Names() == std::optional<int32>(ClassicRecipes(EClassicKitchen::Restaurant)[Meal].Name));
	CHECK(Menu->Ingredients()[0].Mark == FClassicKitchen::EMark::Lacks);
	CHECK(Menu->Ingredients()[0].Shown != nullptr);
	Play("1:X");
	CHECK(Menu->Says() == FClassicKitchen::SaysLacks);
	Give(Her, 0x4A);
	Give(Her, 0x14);
	Her.Purse.Set(CoinKind, 3);
	Play("1 1:U 1 1:D 1");
	REQUIRE(Menu->Row() == 2);
	for (std::size_t Slot = 0; Slot < 3; ++Slot) { CHECK(Menu->Ingredients()[Slot].Mark == FClassicKitchen::EMark::Has); }
	Play("1:X 1 1");
	REQUIRE(Kitchens.Asked == std::vector<int32>{FClassicKitchen::Asks});
	CHECK(Menu->Chosen() == &ClassicRecipes(EClassicKitchen::Restaurant)[Meal]);
	CHECK(Encounter.Flags.Word(ClassicRecipeEaten(EClassicKitchen::Restaurant, Meal)) == 1);
	CHECK(Holds(Her, 0x4A) == 0);
	CHECK(Holds(Her, 0x14) == 0);
	CHECK(Her.Purse.Count(CoinKind) == 2);
	// As the original has it, the coin is counted as paid until a seller settles a deal.
	CHECK(Her.Purse.PaidOf(CoinKind) == 1);
	for (int32 Step = 0; Step < 200 && !Menu->IsGone(); ++Step) { Play("1"); }
	CHECK(Menu->IsGone());
	CHECK(Kept.Page == 0);
	CHECK(Kept.Row == 2);

	// Mended, it is spent at once.
	Encounter.World.Mends.bSpendsCooksCoins = true;
	Give(Her, 0x4A);
	Give(Her, 0x14);
	Menu.emplace(EClassicKitchen::Restaurant, Kept);
	Play("20 1:D 1 1:X 1 1");
	CHECK(Encounter.Flags.Word(ClassicRecipeEaten(EClassicKitchen::Restaurant, Meal)) == 2);
	CHECK(Her.Purse.Count(CoinKind) == 1);
	CHECK(Her.Purse.PaidOf(CoinKind) == 0);
}

TEST_CASE("Classic's cook: it greets her, teaches what she brings, gives one thing, serves another, and sees her off", "[Simulation][ClassicCooks][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	FEncounter Encounter(Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
	FClassicWorld& World = Encounter.World;
	FClassicPlayer& Her = *Encounter.Her;
	REQUIRE(Her.Bags.Add(8));
	FKitchens Kitchens(Encounter.Pad);
	FClassicFade Screen;
	World.Kitchens = &Kitchens;
	World.Shops = &Kitchens;
	World.Screen = &Screen;
	CHECK_FALSE(World.bServes);
	auto& Cook = static_cast<FClassicCook&>(World.Add(MakeClassicCookery(World, Encounter.Flags, "cook_restaurant", 0)));
	CHECK(World.bServes);
	Cook.Place = {440.0f, 0.0f};
	auto& Chair = World.Add(MakeClassicCookery(World, Encounter.Flags, "area36obj", 1));
	Give(Her, TeachesGift);
	Give(Her, TeachesMeal);
	Give(Her, 0x12);
	Give(Her, 0x4A);
	Give(Her, 0x14);
	Her.Purse.Set(CoinKind, 5);

	int32 Steps = 0;
	const auto Play = [&](const std::string& Script)
	{
		Encounter.Play(Script, [&](int32)
		{
			if (Kitchens.Menu) { Kitchens.Menu->Step(Encounter.Pad, World, Her, Encounter.Flags); }
			Screen.Step(false);
			++Steps;
		});
	};
	const auto Until = [&](auto&& Done)
	{
		for (int32 Step = 0; Step < 3000 && !Done(); ++Step) { Play("1"); }
		if (!Done())
		{
			UNSCOPED_INFO("cook state " << int(Cook.State()) << " at " << Cook.Place[0] << " anim " << Cook.Animation() << "; her state " << int(Her.State())
				<< " part " << int(Her.DiningPart()) << " at " << Her.Place[0] << " anim " << Her.Animation());
		}
		return Done();
	};
	const auto Chooses = [&] { return Kitchens.Menu && Kitchens.Menu->Part() == FClassicKitchen::EPart::Chooses; };

	// She comes in and sits; what she brought teaches its recipe, and it is gone.
	REQUIRE(Until(Chooses));
	CHECK(Her.State() == ClassicDoes::Dines);
	CHECK(Her.Place[0] == 217.0f);
	CHECK(Chair.Animation() == 1);
	CHECK(Encounter.Flags.Bit(ClassicRecipeLearnt(EClassicKitchen::Restaurant, Gift)));
	CHECK(Encounter.Flags.Bit(ClassicRecipeLearnt(EClassicKitchen::Restaurant, Meal)));
	CHECK(Holds(Her, TeachesGift) == 0);
	CHECK(Holds(Her, TeachesMeal) == 0);

	// The first recipe gives what it gives, told until she takes it.
	Play("1:D 1 1:X 1 1");
	REQUIRE(Until([&] { return Cook.State() == FClassicCook::Gives; }));
	Play("1");
	CHECK(Holds(Her, Given) == 1);
	CHECK(Kitchens.Said == ClassicRecipes(EClassicKitchen::Restaurant)[Gift].GivenLine);
	Play("1:X 1");
	REQUIRE(Until([&] { return Cook.State() == FClassicCook::Offers; }));

	// It is the last dish she has not had: the one that only gives was asked for, but not eaten.
	FClassicCounts Counts;
	FClassicTrophyAsks Asks(Encounter.Flags, Counts);
	World.Trophies = &Asks;
	for (const EClassicKitchen Each : {EClassicKitchen::Restaurant, EClassicKitchen::Cafe})
	{
		for (std::size_t Recipe = 0; Recipe < ClassicRecipes(Each).size(); ++Recipe)
		{
			if (Each != EClassicKitchen::Restaurant || Recipe != Meal) { Encounter.Flags.SetWord(ClassicRecipeEaten(Each, Recipe), 1); }
		}
	}

	// The meal: served, eaten in her first way, and her most life grows for good by how often she has had it.
	const int32 MostBefore = Her.MostLife(), LevelBefore = Her.LifeLevel(), LearntBefore = Her.LifeExperience();
	REQUIRE(Until(Chooses));
	Play("1:D 1 1:D 1 1:D 1 1:X 1 1");
	REQUIRE(Until([&] { return Cook.State() == FClassicCook::Cooks; }));
	REQUIRE(Until([&] { return Her.DiningPart() == 4; }));
	REQUIRE(Until([&] { return Cook.State() == FClassicCook::AsksMore; }));
	const int32 Grown = static_cast<int32>((1 + 17) * 7 / 18.0f + 0.5f);
	CHECK(Her.FedLife() == Grown);
	CHECK(Asks.Take() == FTrophySet().set(Trophy::EveryDish));
	// What she learnt of life may have brought her to another level too.
	CHECK(MostBefore + Grown <= Her.MostLife());
	CHECK((LevelBefore < Her.LifeLevel() || LearntBefore < Her.LifeExperience()));
	CHECK(Her.Keep().Fed == Grown);
	// The dish stays on the table, eaten.
	int32 Eaten = 0;
	const int16 EatenDish = ClassicRecipes(EClassicKitchen::Restaurant)[Meal].Dishes[2];
	for (const auto& Each : World.Actors())
	{
		const bool bOther = Each.get() == &Cook || Each.get() == &Her || Each.get() == &Chair;
		Eaten += !bOther && !Each->bGone && !Each->bHidden && Each->Animation() == EatenDish ? 1 : 0;
	}
	CHECK(Eaten == 1);

	// No more: asked whether she leaves, she gets up and goes, and the room is left by its way.
	REQUIRE(Until(Chooses));
	Play("1:O 1");
	REQUIRE(Until([&] { return Cook.State() == FClassicCook::SeesOff; }));
	CHECK(Kitchens.Asked.back() == 0x544);
	REQUIRE(Until([&] { return Cook.State() == FClassicCook::Done; }));
	CHECK(Her.State() == FClassicActor::InScene);
	CHECK(Her.Place[0] < 50.0f);
	CHECK(Kitchens.Left == 1);
	CHECK_FALSE(Kitchens.Menu.has_value());
}

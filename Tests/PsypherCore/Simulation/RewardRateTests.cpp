#include "Simulation/ArrangementDrops.h"
#include "Simulation/Effects/Phozons.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/PlayerInventory.h"
#include "Simulation/Random/MersenneTwister.h"
#include "Simulation/RewardRates.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>
#include <map>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr int32 Ragnan = 414, Ariel = 415, Titanian = 416, Valentinian = 417, Commemorative = 418;
	/** The best of the accessories that raise the drop rate: three times. */
	constexpr int32 RareDrops = 267;
	constexpr std::array Rates{ERewardRate::Original, ERewardRate::OneAndAHalf, ERewardRate::Double, ERewardRate::Triple, ERewardRate::Quadruple};

	/** A foe's drops made ready, as its death has them. */
	struct FReleasesDrops : FRefinedObject
	{
		using FRefinedObject::PrepareDropRelease;
	};

	struct FRolls
	{
		float Better = 1.0f;
		EDropBonuses Bonuses = EDropBonuses::Original;
		ERewardRate Rate = ERewardRate::Original;

		std::vector<FActorDropItem> Roll(Simulation::FMersenneTwister& Random, int32 Table) const
		{
			FActorDrops Drops;
			Drops.Table = Table;
			Drops.PrepareRelease(Random, Better, 1.0f, false, {}, {}, {}, EGuaranteedDrops::AlwaysPay, Bonuses, Rate);
			return Drops.Items;
		}

		/** How often in a hundred each thing of a table comes, by what it is and how many. */
		using FShares = std::map<std::pair<int32, int32>, float>;
		FShares Shares(int32 Table) const
		{
			constexpr int32 Often = 40000;
			Simulation::FMersenneTwister Random;
			FShares Of;
			for (int32 Each = 0; Each < Often; ++Each)
			{
				for (const FActorDropItem& Item : Roll(Random, Table)) { Of[{Item.Item, Item.Count}] += 100.0f / Often; }
			}
			return Of;
		}
	};
	/** Counted so often, a share is no further off than this. */
	constexpr float Strays = 1.2f;
	/** One group of coins by 10 in a hundred with seven things by 1 to 3, 24 in all; one of 50 and 5. */
	constexpr int32 CoinsAndThings = 7, TwoCounts = 118;
}

TEST_CASE("A half left over of what is counted singly is counted with the next", "[Simulation][Rewards]")
{
	FRatedCount Count;
	std::vector<int32> Given;
	for (int32 Each = 0; Each < 4; ++Each) { Given.push_back(Count.Of(1, ERewardRate::OneAndAHalf)); }
	CHECK(Given == std::vector{1, 2, 1, 2});
	CHECK(Count.Of(3, ERewardRate::OneAndAHalf) == 4);
	CHECK(Count.Of(1, ERewardRate::Original) == 1);
	CHECK(Count.Of(1, ERewardRate::OneAndAHalf) == 2);
	CHECK(Count.Of(7, ERewardRate::Quadruple) == 28);
	CHECK(Count.Of(0, ERewardRate::Triple) == 0);
}

TEST_CASE("Coins picked up come at their rates: money by what it is worth, those that restaurants take by the piece", "[Simulation][Rewards]")
{
	for (const ERewardRate Rate : Rates)
	{
		CAPTURE(static_cast<int32>(Rate));
		FInventoryProgress Progress;
		FPickupContext Money, Coins;
		Money.Rewards.Set(EReward::Money, Rate);
		Coins.Rewards.Set(EReward::Coins, Rate);

		FPlayerInventory Bag;
		for (int32 Each = 0; Each < 10; ++Each) { REQUIRE(Bag.Receive({Ragnan}, Progress, Money, {})); }
		CHECK(Bag.Gold == 5 * HalvesOf(Rate));
		REQUIRE(Bag.Receive({Titanian}, Progress, Money, {}));
		CHECK(Bag.Gold == 10 * HalvesOf(Rate));
		REQUIRE(Bag.Receive({Ariel}, Progress, Money, {}));
		CHECK(Bag.CountItem(Ariel) == 1);

		const int32 Before = Bag.Gold;
		for (const int32 Coin : {Valentinian, Commemorative})
		{
			REQUIRE(Bag.Receive({Coin}, Progress, Coins, {}));
			CHECK(Bag.CountItem(Coin) == static_cast<uint32>(HalvesOf(Rate) / 2));
		}
		REQUIRE(Bag.Receive({Ragnan}, Progress, Coins, {}));
		CHECK(Bag.Gold == Before + 1);
		// A stack takes what it has room for.
		Bag.SetCount(Ariel, 998);
		REQUIRE(Bag.Receive({Ariel}, Progress, Coins, {}));
		CHECK(Bag.CountItem(Ariel) == 999);
		REQUIRE(Bag.Receive({Ariel}, Progress, Coins, {}));
		CHECK(Bag.CountItem(Ariel) == 999);
	}
}

TEST_CASE("Each thing of a drop table comes so many times as often until together they are sure, and what is sure stays as it was",
	"[Simulation][Rewards]")
{
	constexpr int32 Tables = 175;
	// Twice as often, the second of them would be over.
	for (const auto& [Table, Reaches] : {std::pair{CoinsAndThings, 24.0f}, std::pair{TwoCounts, 55.0f}})
	{
		const FRolls::FShares Plain = FRolls{}.Shares(Table);
		REQUIRE(Plain.size() > 1);
		for (const ERewardRate Rate : Rates)
		{
			const float Times = std::min(TimesOf(Rate), 100.0f / Reaches);
			const FRolls::FShares Rated = FRolls{.Rate = Rate}.Shares(Table);
			CHECK(Rated.size() == Plain.size());
			for (const auto& [Item, Share] : Plain)
			{
				CAPTURE(Table, Item.first, Item.second, static_cast<int32>(Rate), Share);
				CHECK(std::fabs(Rated.at(Item) - Share * Times) < Strays);
			}
		}
	}
	// Whatever the rate as many draws are taken, nothing that came without it is missing, and what always comes is the same.
	int32 Sure = 0;
	for (int32 Table = 0; Table < Tables; ++Table)
	{
		CAPTURE(Table);
		Simulation::FMersenneTwister Plainly, Richly;
		std::size_t Least = SIZE_MAX, Fewer = 0;
		bool bSame = true;
		for (int32 Each = 0; Each < 300; ++Each)
		{
			const std::vector<FActorDropItem> Plain = FRolls{}.Roll(Plainly, Table), Rich = FRolls{.Rate = ERewardRate::Quadruple}.Roll(Richly, Table);
			Least = std::min(Least, Plain.size());
			Fewer += Rich.size() < Plain.size() ? 1 : 0;
			bSame = bSame && std::ranges::equal(Plain, Rich, [](const FActorDropItem& One, const FActorDropItem& Other)
				{ return One.Item == Other.Item && One.Grade == Other.Grade && One.Count == Other.Count; });
		}
		CHECK(Plainly == Richly);
		CHECK(Fewer == 0);
		Sure += bSame && Least != 0 ? 1 : 0;
	}
	// So many tables have no other group than sure ones and empty ones.
	CHECK(Sure == 76);
}

TEST_CASE("What betters the drop rate betters every row of a table alike where that is mended, and nearly the first alone in the original", "[Simulation][Rewards]")
{
	const FRolls::FShares Plain = FRolls{}.Shares(CoinsAndThings);
	REQUIRE(Plain.size() > 5);
	for (const auto& [Better, Rate, Times] : {std::tuple{1.3f, ERewardRate::Original, 1.3f}, std::tuple{3.0f, ERewardRate::Original, 3.0f},
		std::tuple{2.0f, ERewardRate::OneAndAHalf, 3.0f}, std::tuple{7.0f, ERewardRate::Original, 100.0f / 24.0f},
		std::tuple{3.0f, ERewardRate::Quadruple, 100.0f / 24.0f}})
	{
		const FRolls::FShares Mended = FRolls{Better, EDropBonuses::EveryRow, Rate}.Shares(CoinsAndThings);
		CHECK(Mended.size() == Plain.size());
		for (const auto& [Item, Share] : Plain)
		{
			CAPTURE(Better, static_cast<int32>(Rate), Item.first, Item.second, Share);
			CHECK(std::fabs(Mended.at(Item) - Share * Times) < Strays);
		}
	}
	// The original's: at three times nothing is left but the coins.
	const FRolls::FShares AsItWas = FRolls{3.0f}.Shares(CoinsAndThings);
	CHECK(AsItWas.size() == 1);
	CHECK(AsItWas.begin()->first.first == Ragnan);
	CHECK(std::fabs(AsItWas.begin()->second - 30.0f) < Strays);
	// Without a better rate there is nothing to mend.
	for (int32 Table = 0; Table < 175; ++Table)
	{
		Simulation::FMersenneTwister One, Other;
		bool bSame = true;
		for (int32 Each = 0; Each < 100; ++Each)
		{
			bSame = bSame && std::ranges::equal(FRolls{}.Roll(One, Table), FRolls{1.0f, EDropBonuses::EveryRow}.Roll(Other, Table),
				[](const FActorDropItem& A, const FActorDropItem& B) { return A.Item == B.Item && A.Grade == B.Grade && A.Count == B.Count; });
		}
		CAPTURE(Table);
		CHECK(bSame);
	}
}

TEST_CASE("In play she grows, is paid and stores phozons at the rates the player chose, and foes leave things as often", "[Games][GameData][Rewards]")
{
	constexpr auto Release = EReleaseId::PlayStation4Europe;
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FStageRound Round;
	Round.Character = PlayerCharacter::Gwendolyn;
	Round.Number = 2;
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	FRefinedPlayer& Player = Play.Player();
	const std::array<float, 2> Place = Player.Body.Motion.Position;
	FRewardRates& Rewards = Play.Scene->Objects()->Settings().Options.Port.Rewards;
	const auto Foe = [&]() -> FRefinedObject*
	{
		const auto& Bodies = Player.Objects->Objects();
		const auto Here = std::ranges::find_if(Bodies, [](const FRefinedObject* Body) { return Body->IsEnemy() && Body->Appeared() && Body->HitPoints != 0; });
		return Here != Bodies.end() ? *Here : nullptr;
	};
	REQUIRE(Play.Until([&] { return Foe() != nullptr && Player.Objects->Playing; }));
	for (const ERewardRate Rate : Rates)
	{
		CAPTURE(static_cast<int32>(Rate));
		Rewards = {};
		Rewards.Set(EReward::Experience, Rate);
		int32 Before = Player.Experience;
		Player.GainExperience(100);
		CHECK(Player.Experience == Before + 50 * HalvesOf(Rate));

		Rewards = {};
		Rewards.Set(EReward::Money, Rate);
		Before = Player.Inventory.Gold;
		REQUIRE(Player.ReceiveItem(Titanian, 0, Place));
		CHECK(Player.Inventory.Gold == Before + 5 * HalvesOf(Rate));

		Rewards = {};
		Rewards.Set(EReward::Coins, Rate);
		const uint32 Had = Player.Inventory.CountItem(Ariel);
		REQUIRE(Player.ReceiveItem(Ariel, 0, Place));
		CHECK(Player.Inventory.CountItem(Ariel) == Had + static_cast<uint32>(HalvesOf(Rate) / 2));

		// One out of her own stock comes back as one, whatever the rate.
		Rewards = {};
		Rewards.Set(EReward::Phozons, Rate);
		FPhozon Phozon;
		Phozon.Owner = EPhozonOwner::Enemy;
		Before = Player.Stock;
		Player.TakePhozon(Phozon);
		Player.TakePhozon(Phozon);
		CHECK(Player.Stock == Before + HalvesOf(Rate));
		Phozon.Owner = EPhozonOwner::Player;
		Player.TakePhozon(Phozon);
		CHECK(Player.Stock == Before + HalvesOf(Rate) + 1);
	}
	// How often in two hundred deaths something is left, and how often it is no coin.
	const auto Leaves = [&](ERewardRate Rate)
	{
		Rewards = {};
		Rewards.Set(EReward::Drops, Rate);
		FRefinedObject& Leaver = *Foe();
		const FActorDrops Own = Leaver.Body.Drops;
		std::array<int32, 2> Times{};
		for (int32 Each = 0; Each < 200; ++Each)
		{
			Leaver.Body.Drops = {};
			Leaver.Body.Drops.Table = CoinsAndThings;
			(Leaver.*(&FReleasesDrops::PrepareDropRelease))();
			const std::vector<FActorDropItem>& Left = Leaver.Body.Drops.Items;
			Times[0] += Left.empty() ? 0 : 1;
			Times[1] += !Left.empty() && Left.front().Item != Ragnan ? 1 : 0;
		}
		Leaver.Body.Drops = Own;
		return Times;
	};
	// By 24 in a hundred, and by 96.
	const int32 Plain = Leaves(ERewardRate::Original)[0];
	CHECK(20 < Plain);
	CHECK(Plain < 80);
	CHECK(180 < Leaves(ERewardRate::Quadruple)[0]);
	// With the best accessory things come by 42 in a hundred; as the original has it, by none.
	REQUIRE(Player.ReceiveItem(RareDrops, 0, Place));
	const auto Worn = std::ranges::find(Player.Inventory.Items(), RareDrops, &FInventoryItem::Item);
	REQUIRE(Worn != Player.Inventory.Items().end());
	REQUIRE(Player.Inventory.Wear(FInventoryItem(*Worn), 0));
	CHECK(Player.DropRate() == 3.0f);
	CHECK(50 < Leaves(ERewardRate::Original)[1]);
	Play.Scene->Objects()->Settings().Balance.DropBonuses = EDropBonuses::Original;
	CHECK(Leaves(ERewardRate::Original)[1] == 0);
}

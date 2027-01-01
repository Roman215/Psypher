#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Combat/Status.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

TEST_CASE("The attack table holds Gwendolyn's first combo strike as the start-up builds it", "[Simulation][Combat]")
{
	const FAttackRecord* Strike = FindAttack(0x23D);
	REQUIRE(Strike != nullptr);
	CHECK(Strike->Number() == 0x23D);
	CHECK(Strike->Power() == 1.0f);
	CHECK(Strike->Stagger() == 100);
	CHECK(Strike->HitStop() == 3);
	CHECK(Strike->Interval() == 18);
	CHECK(Strike->Flags() == 0x20);
	CHECK(FindAttack(-1) == nullptr);
	CHECK(FindAttack(1833) == nullptr);
}

TEST_CASE("Status at the first level is the original's for Gwendolyn and the elf knight", "[Simulation][Combat]")
{
	// The original's, read from both actors after their first frame on the oracle: Gwendolyn on growth table 0, the
	// knight on table 5's alternate (the factory flags every actor but the player for it), at Normal.
	FActorStatus Status;
	int32 HitPoints = 1;
	FStatusRules Player;
	Player.bPlayer = true;
	REQUIRE(ComputeStatus(2, 0, 0, Player, EDifficulty::Normal, Status, HitPoints));
	CHECK(Status.MaxHitPoints == 115);
	CHECK(Status.Attack == 16.0f);
	CHECK(Status.Defence == 18.0f);
	CHECK(Status.Luck == 12.0f);
	CHECK(Status.Offence == 12.0f);

	FStatusRules Knight;
	Knight.bEnemy = true;
	Knight.bAlternateGrowth = true;
	HitPoints = 1;
	REQUIRE(ComputeStatus(65, 0, 0, Knight, EDifficulty::Normal, Status, HitPoints));
	CHECK(Status.MaxHitPoints == 53);
	CHECK(Status.Attack == 13.0f);
	CHECK(Status.Defence == 12.0f);
	CHECK(Status.Luck == 12.0f);
	CHECK(Status.Offence == 7.0f);
	CHECK(Status.Resistance == 8.0f);

	// An enemy's hit points are the difficulty's share of its table's.
	REQUIRE(ComputeStatus(65, 0, 0, Knight, EDifficulty::Easy, Status, HitPoints));
	CHECK(Status.MaxHitPoints == static_cast<int32>(0.66f * 53.0f));
}

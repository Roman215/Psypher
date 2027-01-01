#include "Simulation/Combat/HitRecord.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;

TEST_CASE("What an accessory keeps of a meal's healing is spent by damage before her hit points", "[KeptHeal][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1200.0f);
	FRefinedPlayer& Player = Play.Player();
	constexpr int32 KeepingAccessory = 360, Blow = 0xA5;
	REQUIRE(Player.PutOn(KeepingAccessory, 0));
	const int32 Own = Player.HitPoints;
	const auto Strike = [&](int32 Damage)
	{
		FHitRecord Hit;
		Hit.Attack = Blow;
		Hit.Damage = Damage;
		Player.TakeHit(Hit);
	};
	Player.KeptHeal = 50;
	Play.Run(1);
	CHECK(Player.KeptHeal == 50);
	Strike(20);
	CHECK(Player.KeptHeal == 30);
	CHECK(Player.HitPoints == Own);
	Strike(40);
	CHECK(Player.KeptHeal == 0);
	CHECK(Player.HitPoints == Own - 10);

	// Nothing is kept once the accessory is off.
	Player.KeptHeal = 50;
	REQUIRE(Player.TakeOffAccessory(Player.Inventory.Worn[0]));
	Play.Run(1);
	CHECK(Player.KeptHeal == 0);
}

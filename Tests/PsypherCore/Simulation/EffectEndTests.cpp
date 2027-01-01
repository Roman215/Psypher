#include "Simulation/Player/PlayerRecord.h"
#include "Support/RoundWalk.h"
#include "Support/StagePlay.h"

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr int32 Fruit = 8, LightningSaber = 0x29;
	constexpr int32 Elrit = 2;
}

TEST_CASE("The sign of a meal of several dishes goes once the last is eaten", "[Games][Interface][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FPlay Play = FPlay::AtRest(Found, EReleaseId::PlayStation4Europe, 3640.0f);
	FRefinedPlayer& Player = Play.Player();
	const FStageScreens& Screens = Play.Screens();
	for (int32 Given = 0; Given < 3; ++Given)
	{
		REQUIRE(0 <= Player.StoreItem(Fruit, 0));
	}
	Play.Run(60);
	Play.Tap(ELogicalInput::Triangle);
	REQUIRE(Play.Until([&] { return Screens.Menu.Running(); }));
	Play.Tap(ELogicalInput::MenuSquare);
	REQUIRE(Play.Until([&] { return Screens.Food.Count() == 1 && Screens.Menu.bInputsFree; }));
	for (const int32 Laid : {2, 3})
	{
		Play.Tap(ELogicalInput::MenuRight);
		Play.Tap(ELogicalInput::MenuSquare);
		REQUIRE(Screens.Food.Count() == Laid);
	}
	CHECK_FALSE(Player.HasEffect(EffectKind::FoodInTurn));
	Play.Tap(ELogicalInput::MenuConfirm);
	REQUIRE(Player.HasEffect(EffectKind::FoodInTurn));
	REQUIRE(Screens.Food.Count() != 0);

	SECTION("Eaten")
	{
		REQUIRE(Play.Until([&] { return Player.Inventory.CountItem(Fruit) == 0 && Player.Action() == PlayerAction::Idle; }));
		CHECK_FALSE(Player.HasEffect(EffectKind::FoodInTurn));
	}

	SECTION("Taken back to what she was amid it, she does not eat on")
	{
		Player.TakeBack(Player.Record(), false);
		CHECK(Screens.Food.Count() == 0);
		Play.Run(1);
		CHECK_FALSE(Player.HasEffect(EffectKind::FoodInTurn));
	}
}

TEST_CASE("A potion's drinker is seen again once on guard", "[Simulation][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FPlay Play = FPlay::AtRest(Found, EReleaseId::PlayStation4Europe, 1200.0f);
	FRefinedPlayer& Player = Play.Player();
	Player.MakeEffect(EffectKind::Unseen, 0, {60.0f});
	Play.Run(60);
	REQUIRE(Player.IsUnseen());
	REQUIRE(Play.Until([&] { Play.Run(60, {ELogicalInput::Guard}); return Player.OnGuard(); }));
	CHECK_FALSE(Player.IsUnseen());
}

TEST_CASE("Changed into a frog, he has lost what he had called up", "[Simulation][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const int32 Character = GENERATE(PlayerCharacter::Cornelius, PlayerCharacter::Oswald);
	FStageRound Round;
	Round.Character = Character;
	Round.Number = Elrit;
	FPlay Play = FPlay::On(Found, EReleaseId::PlayStation4Europe, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	FRefinedPlayer& Player = Play.Player();
	if (Character == PlayerCharacter::Cornelius)
	{
		Player.MakeEffect(LightningSaber, 6000);
	}
	else
	{
		Player.SetPowerUps({true, 90.0f, true, 90.0f});
	}
	Play.Run(10);
	REQUIRE(Player.PoweredUp());
	FHitRecord Blow;
	REQUIRE(Player.AddStatus(StatusNumber::Curse, 1000.0f, 60.0f, 0.0f, Blow) != nullptr);
	Play.Run(10);
	REQUIRE(Player.InFrogForm());
	CHECK_FALSE(Player.PoweredUp());
	CHECK((Character != PlayerCharacter::Oswald || 80.0f < Player.PowerUps().First));
}

TEST_CASE("A stage entered ends the decoy's mark, and what is held then asks for nothing", "[Simulation][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);

	SECTION("The mark")
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
		Walk.Run(60);
		Walk.Player().MakeEffect(EffectKind::Decoy, 60000);
		Walk.Player().MakeEffect(EffectKind::StrikePower, 0, {30.0f, 600.0f});
		REQUIRE(Walk.Player().IsUnseen());
		REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
		REQUIRE(Walk.Label() == "MAPSTAGE02");
		CHECK_FALSE(Walk.Player().IsUnseen());
		CHECK(Walk.Player().HasEffect(EffectKind::StrikePower));
	}

	SECTION("The button")
	{
		FPlay Play = FPlay::AtRest(Found, EReleaseId::PlayStation4Europe, 1200.0f);
		const FLogicalInputs& Inputs = Play.Scene->Objects()->Heard();
		Play.Run(5, {ELogicalInput::Square});
		REQUIRE(Inputs.Held(ELogicalInput::Square));
		Play.Player().EnteredStage();
		Play.Run(5, {ELogicalInput::Square});
		CHECK_FALSE(Inputs.Held(ELogicalInput::Square));
		Play.Run(2);
		Play.Run(1, {ELogicalInput::Square});
		CHECK(Inputs.Pressed(ELogicalInput::Square));
	}
}

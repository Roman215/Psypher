#include "Simulation/Objects/BodyFlash.h"
#include "Simulation/Props/Breakable.h"
#include "Support/RoundWalk.h"

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr FSpriteColour White{255, 255, 255, 255};

	const FBodyFlashes::FShade& ShadeOfBody(const FRefinedObject& Object)
	{
		return Object.ShadeOver(Object.Sprite());
	}
}

TEST_CASE("A fading flash covers a body less each frame", "[Objects]")
{
	FBodyFlashes Flashes;
	Flashes.Fading.Begin(20, FlashColour::Struck);
	FSpriteColour Own = White;
	CHECK(Flashes.ShadeOf(Own, true).Cover == 0x80);
	CHECK(Flashes.ShadeOf(Own, false).Colour == FlashColour::Struck);
	Flashes.CountDown(false);
	CHECK(Flashes.ShadeOf(Own, true).Cover == 0x80 * 19 / 20);
	// It fades while the stage's objects are held too.
	Flashes.CountDown(true);
	CHECK(Flashes.ShadeOf(Own, true).Cover == 0x80 * 18 / 20);
	for (int32 Frame = 0; Frame < 18; ++Frame)
	{
		Flashes.CountDown(false);
	}
	CHECK(Flashes.ShadeOf(Own, true).Cover == 0);
	CHECK(Own.R == 255);
}

TEST_CASE("A blinking flash is on and off by twos and stands still while the objects are held", "[Objects]")
{
	FBodyFlashes Flashes;
	Flashes.Blinking.Begin(20, FlashColour::StruckByMercedes);
	FSpriteColour Own = White;
	std::string Seen;
	for (int32 Frame = 0; Frame < 20; ++Frame)
	{
		Seen += Flashes.ShadeOf(Own, true).Cover == 0x80 ? '1' : '0';
		Flashes.CountDown(true);
		Flashes.CountDown(false);
	}
	CHECK(Seen == "01100110011001100110");
	CHECK(Flashes.ShadeOf(Own, true).Cover == 0);
}

TEST_CASE("One frame's flash lies on the body's own sprite alone, under a fading one", "[Objects]")
{
	FBodyFlashes Flashes;
	FSpriteColour Own = White;
	Flashes.Moment = FFlashColour{0x00, 0xC8, 0xFF, 0x40};
	CHECK(Flashes.ShadeOf(Own, false).Cover == 0);
	CHECK(Flashes.ShadeOf(Own, true).Cover == 0x40);
	CHECK(Flashes.ShadeOf(Own, true).Cover == 0);

	Flashes.Moment = FFlashColour{0x00, 0xC8, 0xFF, 0x40};
	Flashes.Fading.Begin(10, FlashColour::Healed);
	CHECK(Flashes.ShadeOf(Own, true).Colour == FlashColour::Healed);
}

TEST_CASE("A tinted body's own colour changes and comes back short of white", "[Objects]")
{
	FBodyFlashes Flashes;
	Flashes.Fading.bTints = true;
	Flashes.Fading.Begin(1, FlashColour::Struck);
	FSpriteColour Own = White;
	CHECK(Flashes.ShadeOf(Own, true).Cover == 0);
	CHECK(Own.R == 255);
	CHECK(Own.G == 126);
	Flashes.CountDown(false);
	for (int32 Frame = 0; Frame < 600; ++Frame)
	{
		CHECK(Flashes.ShadeOf(Own, true).Cover == 0);
	}
	CHECK(Own.R == 240);
	CHECK(Own.G == 221);
	CHECK(Own.A == 255);
}

TEST_CASE("The player flashes as she is healed, struck and worn down, and is darkened as she falls",
	"[Objects][Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	constexpr int32 Elrit = 2, Blow = 1;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09", {}, 0, true);
	Walk.Run(90);
	FRefinedPlayer& Player = Walk.Player();
	REQUIRE(ShadeOfBody(Player).Cover == 0);

	Player.Heal(1);
	Walk.Run(1);
	CHECK(ShadeOfBody(Player).Colour == FlashColour::Healed);
	Walk.Run(30);
	CHECK(ShadeOfBody(Player).Cover == 0);

	Player.TakeStatusHurt(1, Blow);
	Walk.Run(1);
	CHECK(ShadeOfBody(Player).Colour == FlashColour::Struck);
	CHECK(0x60 < ShadeOfBody(Player).Cover);
	Walk.Run(60);
	CHECK(ShadeOfBody(Player).Cover == 0);

	// With few hit points left she is warned of it, again and again.
	Player.HitPoints = std::max(1, Player.MostHitPoints() / 10);
	int32 Warned = 0;
	bool bBefore = false;
	for (int32 Frame = 0; Frame < 120; ++Frame)
	{
		Walk.Run(1);
		const bool bNow = ShadeOfBody(Player).Cover != 0;
		CHECK((!bNow || ShadeOfBody(Player).Colour[1] == 0x40));
		Warned += bNow && !bBefore ? 1 : 0;
		bBefore = bNow;
	}
	INFO("warned " << Warned << " times");
	CHECK(3 < Warned);

	Player.TakeStatusHurt(Player.HitPoints, Blow);
	Walk.Run(2);
	REQUIRE(Player.HitPoints == 0);
	CHECK(ShadeOfBody(Player).Cover == 0x80);
	CHECK(ShadeOfBody(Player).Colour[2] == 0x20);
}

TEST_CASE("What breaks keeps its colours", "[Objects][Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Valentine = 1;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Valentine, "MAPSTAGE08");
	Walk.Run(30);
	FRefinedObject* Breakable = nullptr;
	for (FRefinedObject* Object : Walk.Objects().Objects())
	{
		Breakable = Object->ObjectType == FBreakable::Type ? Object : Breakable;
	}
	REQUIRE(Breakable != nullptr);
	Breakable->HitPoints = 0;
	Walk.Run(1);
	CHECK(ShadeOfBody(*Breakable).Cover == 0);
}

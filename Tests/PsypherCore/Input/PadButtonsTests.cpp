#include "Input/PadButtons.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

TEST_CASE("A pad's button given to another changes places with it, so that each stays there once", "[Input]")
{
	FPadButtons Buttons;
	CHECK(Buttons.Fits());
	const auto Held = [&Buttons](EPadButton Button)
	{
		FPadState Pad;
		Buttons.Hold(Button, Pad);
		REQUIRE(Pad.Buttons.count() == 1);
		return Pad;
	};
	CHECK(Held(EPadButton::Square).Held(EPadButton::Square));
	Buttons.Give(EPadButton::R1, EPadButton::Square);
	CHECK(Held(EPadButton::Square).Held(EPadButton::R1));
	CHECK(Held(EPadButton::R1).Held(EPadButton::Square));
	// Its own again changes nothing; a third goes round.
	const FPadButtons Before = Buttons;
	Buttons.Give(EPadButton::R1, EPadButton::Square);
	CHECK(Buttons == Before);
	Buttons.Give(EPadButton::Up, EPadButton::Square);
	CHECK(Held(EPadButton::Square).Held(EPadButton::Up));
	CHECK(Held(EPadButton::Up).Held(EPadButton::R1));
	CHECK(Held(EPadButton::R1).Held(EPadButton::Square));
	CHECK(Buttons.Fits());
	Buttons.Pressed[0] = Buttons.Pressed[1];
	CHECK_FALSE(Buttons.Fits());
}

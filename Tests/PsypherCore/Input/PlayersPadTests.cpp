#include "Input/PlayersPad.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

TEST_CASE("What is pressed and let go between two steps is still held for one of them", "[Input]")
{
	FPlayersPad Pad;
	Pad.Press(EPadButton::Square, EButtonStyle::Xbox);
	Pad.Release(EPadButton::Square);
	Pad.Press(KeyNamed("K"));
	Pad.Release(KeyNamed("K"));
	const FPadState First = Pad.Take();
	CHECK(First.Held(EPadButton::Square));
	CHECK(First.Held(EPadButton::Circle));
	CHECK(First.StruckButton == EPadButton::Square);
	CHECK(First.Struck == KeyNamed("K"));
	const FPadState Second = Pad.Take();
	CHECK(Second.Buttons.none());
	CHECK_FALSE(Second.StruckButton);
	CHECK(Second.Struck == NoKey);

	// What is held stays so, and is struck once.
	Pad.Press(EPadButton::Up, EButtonStyle::Xbox);
	CHECK(Pad.Take().StruckButton == EPadButton::Up);
	const FPadState Held = Pad.Take();
	CHECK(Held.Held(EPadButton::Up));
	CHECK_FALSE(Held.StruckButton);
	Pad.Press(NoKey);
	CHECK(Pad.Take().Struck == NoKey);
	Pad.ReleaseAll();
	CHECK(Pad.Take().Buttons.none());

	// So is a phone's way back, which is no button of the pad.
	Pad.GoBack(true);
	Pad.GoBack(false);
	const FPadState Back = Pad.Take();
	CHECK(Back.bGoesBack);
	CHECK(Back.Buttons.none());
	CHECK_FALSE(Pad.Take().bGoesBack);
}

TEST_CASE("A finger's stick points one way until another device's is pushed", "[Input]")
{
	FPlayersPad Pad;
	CHECK_FALSE(Pad.Take().bByFinger);
	Pad.Push(EPadAxis::LeftX, 1.0f, EButtonStyle::PlayStation);
	Pad.Point(EPadButton::Right);
	const FPadState Finger = Pad.Take();
	CHECK((Finger.bByFinger && Finger.Points == EPadButton::Right));
	// A gamepad's stick at rest is not told apart from none; one that is pushed is.
	Pad.Push(EPadAxis::LeftX, 0.1f, EButtonStyle::Xbox);
	CHECK(Pad.Take().bByFinger);
	Pad.Push(EPadAxis::LeftX, 1.0f, EButtonStyle::Xbox);
	CHECK_FALSE(Pad.Take().bByFinger);
	Pad.Point(EPadButton::Up);
	Pad.Press(EPadButton::Down, EButtonStyle::Xbox);
	CHECK_FALSE(Pad.Take().bByFinger);
	Pad.Point(std::nullopt);
	Pad.ReleaseAll();
	CHECK_FALSE(Pad.Take().bByFinger);
	// A way pointed and left between two of the game's steps is not lost, and counts for one of them.
	Pad.Point(EPadButton::Up);
	Pad.Point(std::nullopt);
	CHECK(Pad.Take().Points == EPadButton::Up);
	CHECK(Pad.Take().Points == std::nullopt);
}

TEST_CASE("The buttons shown are those of the device last played with, or of the one that is expected to be", "[Input]")
{
	FPlayersPad Pad;
	CHECK(Pad.Take().Device == EButtonStyle::Keyboard);
	Pad.Expect(EButtonStyle::Nintendo);
	CHECK_FALSE(Pad.IsPlayed());
	CHECK(Pad.Take().Device == EButtonStyle::Nintendo);
	// A stick that lies a little off its middle plays nothing.
	Pad.Push(EPadAxis::LeftX, 0.3f, EButtonStyle::PlayStation);
	CHECK_FALSE(Pad.IsPlayed());
	Pad.Push(EPadAxis::LeftX, -0.9f, EButtonStyle::PlayStation);
	const FPadState Pushed = Pad.Take();
	CHECK(Pad.IsPlayed());
	CHECK(Pushed.Device == EButtonStyle::PlayStation);
	CHECK(Pushed.Axis(EPadAxis::LeftX) == -0.9f);
	Pad.Push(EPadAxis::LeftX, 0.05f, EButtonStyle::PlayStation);
	CHECK(Pad.Take().Axis(EPadAxis::LeftX) == 0.0f);
	Pad.Expect(EButtonStyle::Nintendo);
	CHECK(Pad.Take().Device == EButtonStyle::PlayStation);
	Pad.Press(KeyNamed("W"));
	const FPadState Keyed = Pad.Take();
	CHECK(Keyed.Device == EButtonStyle::Keyboard);
	CHECK(Keyed.Axis(EPadAxis::LeftY) == -1.0f);
}

TEST_CASE("Keys and buttons given anew are held by nobody at first", "[Input]")
{
	FPlayersPad Pad;
	Pad.Press(EPadButton::Square, EButtonStyle::Xbox);
	Pad.Press(KeyNamed("K"));
	Pad.SetBindings(FKeyBindings::Usual());
	CHECK(Pad.Take().Buttons.count() == 2);
	FPadButtons Traded;
	Traded.Give(EPadButton::R1, EPadButton::Square);
	Pad.SetBindings(FKeyBindings::Usual(), Traded);
	CHECK(Pad.Take().Buttons.none());
	Pad.Press(EPadButton::Square, EButtonStyle::Xbox);
	const FPadState State = Pad.Take();
	CHECK(State.Held(EPadButton::R1));
	CHECK(State.StruckButton == EPadButton::Square);
}

TEST_CASE("The reset is asked for once each time its four buttons come to be held together", "[Input]")
{
	FPlayersPad Pad;
	for (const EPadButton Button : {EPadButton::L1, EPadButton::R1, EPadButton::TouchPad})
	{
		Pad.Press(Button, EButtonStyle::PlayStation);
	}
	(void)Pad.Take();
	CHECK_FALSE(Pad.TakeReset());
	Pad.Press(EPadButton::Options, EButtonStyle::PlayStation);
	(void)Pad.Take();
	CHECK(Pad.TakeReset());
	(void)Pad.Take();
	CHECK_FALSE(Pad.TakeReset());
	Pad.Release(EPadButton::L1);
	(void)Pad.Take();
	Pad.Press(EPadButton::L1, EButtonStyle::PlayStation);
	(void)Pad.Take();
	CHECK(Pad.TakeReset());
}

TEST_CASE("The quick save's keys are struck once, unless the player has given them to a button", "[Input]")
{
	using enum FPlayersPad::EQuickKey;
	FPlayersPad Pad;
	Pad.Press(EPadButton::Square, EButtonStyle::Xbox);
	Pad.Press(KeyNamed("F5"));
	// Held, a key comes again and again.
	Pad.Press(KeyNamed("F5"));
	CHECK(Pad.TakeQuick() == Save);
	Pad.Press(KeyNamed("F5"));
	CHECK_FALSE(Pad.TakeQuick());
	// The pad it was struck beside is still the one played with.
	CHECK(Pad.Take().Device == EButtonStyle::Xbox);
	Pad.Release(KeyNamed("F5"));
	Pad.Press(KeyNamed("F9"));
	CHECK(Pad.TakeQuick() == Load);
	Pad.Release(KeyNamed("F9"));
	Pad.Press(KeyNamed("F9"));
	Pad.ReleaseAll();
	CHECK_FALSE(Pad.TakeQuick());

	FKeyBindings Keys = FKeyBindings::Usual();
	Keys.Give(PadControl::Of(EPadButton::Square), KeyNamed("F9"));
	Pad.SetBindings(Keys);
	Pad.Press(KeyNamed("F9"));
	CHECK_FALSE(Pad.TakeQuick());
	const FPadState Bound = Pad.Take();
	CHECK(Bound.Held(EPadButton::Square));
	CHECK(Bound.Device == EButtonStyle::Keyboard);
	Pad.Press(KeyNamed("F5"));
	CHECK(Pad.TakeQuick() == Save);
}

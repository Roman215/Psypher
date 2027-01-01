#include "Input/DeviceInput.h"
#include "Input/PlayersPad.h"
#include "Input/TouchPad.h"

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <catch_amalgamated.hpp>

#include <algorithm>
#include <vector>

using namespace Psypher;
using namespace Psypher::Sdl;

namespace
{
	constexpr float PhoneAcross = 3088.0f / 1440.0f;

	const FTouchControl& ControlOf(const FTouchPad& Touch, std::optional<EPadButton> Button)
	{
		return *std::ranges::find(Touch.Controls(), Button, &FTouchControl::Button);
	}

	bool Holds(const FPadState& Pad, EPadButton Button) { return Pad.Buttons.test(static_cast<std::size_t>(Button)); }
}

TEST_CASE("A finger holds the touch pad's button under it, and slides to the next", "[Sdl]")
{
	FPlayersPad Pad;
	FTouchPad Touch(Pad);
	CHECK_FALSE(Touch.Press(1, 1.0f, 0.5f));
	Touch.Follow(PhoneAcross, 1.0f);
	const FTouchControl Square = ControlOf(Touch, EPadButton::Square), Cross = ControlOf(Touch, EPadButton::Cross);
	CHECK(Touch.Press(1, Square.X + Square.Radius, Square.Y));
	CHECK(Touch.IsHeld(Square));
	const FPadState First = Pad.Take();
	CHECK(Holds(First, EPadButton::Square));
	CHECK(First.Buttons.count() == 1);
	CHECK(First.Device == EButtonStyle::PlayStation);
	Touch.Move(1, Cross.X, Cross.Y);
	Pad.Take();
	CHECK(Holds(Pad.Take(), EPadButton::Cross));
	CHECK_FALSE(Touch.IsHeld(Square));

	// Two fingers on one button: it is let go with the last.
	Touch.Press(2, Cross.X, Cross.Y);
	Touch.Release(1);
	CHECK(Holds(Pad.Take(), EPadButton::Cross));
	Touch.Release(2);
	CHECK(Pad.Take().Buttons.none());
	// A tap between two of the game's steps is a press.
	Touch.Press(1, Square.X, Square.Y);
	Touch.Release(1);
	CHECK(Holds(Pad.Take(), EPadButton::Square));
	CHECK(Pad.Take().Buttons.none());
}

TEST_CASE("The touch pad's controls stand apart on every screen, and within it", "[Sdl]")
{
	FPlayersPad Pad;
	FTouchPad Touch(Pad);
	Touch.SetCross(true);
	Touch.SetTriggers(true, true);
	for (const auto& [Across, Height] : {std::pair{PhoneAcross, 411.0f}, {16.0f / 9.0f, 360.0f}, {4.0f / 3.0f, 800.0f}, {1.6f, 1200.0f}})
	{
		Touch.Follow(Across, FTouchPad::ScaleFor(Height));
		CHECK(Touch.Controls().size() == 11);
		for (const FTouchControl& Each : Touch.Controls())
		{
			CHECK((Each.Radius <= Each.X && Each.X <= Across - Each.Radius && Each.Radius <= Each.Y && Each.Y <= 1.0f - Each.Radius));
			for (const FTouchControl& Other : Touch.Controls())
			{
				CHECK((&Each == &Other || Each.Radius + Other.Radius < std::hypot(Each.X - Other.X, Each.Y - Other.Y)));
			}
		}
	}
	CHECK(FTouchPad::ScaleFor(411.0f) == 1.0f);
	CHECK(FTouchPad::ScaleFor(800.0f) < 0.6f);
}

TEST_CASE("The touch pad's stick is pushed from where it is drawn, or from the finger that lands beside it", "[Sdl]")
{
	FPlayersPad Pad;
	FTouchPad Touch(Pad);
	Touch.Follow(PhoneAcross, 1.0f);
	const FTouchControl Stick = Touch.Controls().front();
	CHECK_FALSE(Stick.Button);
	CHECK(Touch.Press(5, Stick.X + Stick.Radius, Stick.Y));
	CHECK(Pad.Take().Axis(EPadAxis::LeftX) == 1.0f);
	Touch.Move(5, Stick.X - Stick.Radius * 3.0f, Stick.Y);
	CHECK(Touch.Push()[0] == -1.0f);
	CHECK(Pad.Take().Axis(EPadAxis::LeftX) == -1.0f);
	Touch.Release(5);
	CHECK(Pad.Take().Axis(EPadAxis::LeftX) == 0.0f);

	// Beside it nothing is pushed until the finger moves.
	CHECK(Touch.Press(6, 0.75f, 0.5f));
	CHECK(Touch.Push() == std::array<float, 2>{});
	Touch.Move(6, 0.75f, 0.5f - Stick.Radius);
	CHECK(Pad.Take().Axis(EPadAxis::LeftY) == -1.0f);
	// The right hand's finger, on no button, is the right stick, and the buttons go on with it.
	const FTouchControl Cross = ControlOf(Touch, EPadButton::Cross);
	CHECK_FALSE(Touch.Press(7, 1.2f, 0.4f));
	Touch.Move(7, 1.4f, 0.4f);
	CHECK(Touch.Press(8, Cross.X, Cross.Y));
	const FPadState All = Pad.Take();
	CHECK(All.Axis(EPadAxis::RightX) == 1.0f);
	CHECK(All.Axis(EPadAxis::LeftY) == -1.0f);
	CHECK(Holds(All, EPadButton::Cross));
	Touch.Follow(16.0f / 9.0f, 1.0f);
	const FPadState None = Pad.Take();
	CHECK(None.Buttons.none());
	CHECK(None.Axis(EPadAxis::RightX) == 0.0f);
}

TEST_CASE("The touch pad has L2 and R2 only while the game has something for them", "[Sdl]")
{
	using enum EPadButton;
	FPlayersPad Pad;
	FTouchPad Touch(Pad);
	const auto Has = [&Touch](EPadButton Button)
	{ return std::ranges::find(Touch.Controls(), std::optional(Button), &FTouchControl::Button) != Touch.Controls().end(); };
	Touch.SetTriggers(true, false);
	CHECK(Touch.Controls().empty());
	Touch.Follow(PhoneAcross, 1.0f);
	CHECK((Has(L2) && !Has(R2)));
	const FTouchControl First = ControlOf(Touch, L2);
	CHECK((First.X < PhoneAcross * 0.25f && First.Y < 0.5f));
	CHECK(Touch.Press(1, First.X, First.Y));
	CHECK(Holds(Pad.Take(), L2));
	// One that comes lifts the fingers; it stands across from the other.
	Touch.SetTriggers(true, true);
	CHECK(Pad.Take().Buttons.none());
	const FTouchControl Second = ControlOf(Touch, R2);
	CHECK((PhoneAcross * 0.75f < Second.X && Second.Y < 0.5f));
	CHECK(Touch.Press(1, Second.X, Second.Y));
	CHECK(Holds(Pad.Take(), R2));
	Touch.SetTriggers(false, false);
	CHECK(Pad.Take().Buttons.none());
	CHECK((!Has(L2) && !Has(R2)));
	CHECK(Touch.Controls().size() == 9);
}

TEST_CASE("In the menus the touch pad's stick has the one way it clearly points", "[Sdl]")
{
	using enum EPadButton;
	FPlayersPad Pad;
	FTouchPad Touch(Pad);
	Touch.Follow(PhoneAcross, 1.0f);
	const FTouchControl Stick = Touch.Controls().front();
	Touch.Press(5, Stick.X, Stick.Y);
	// The finger's place in the stick's radii from its middle, and the way that is.
	const auto At = [&](float X, float Y)
	{
		Touch.Move(5, Stick.X + X * Stick.Radius, Stick.Y + Y * Stick.Radius);
		const FPadState Now = Pad.Take();
		CHECK(Now.bByFinger);
		return Now.Points;
	};
	CHECK(At(0.4f, 0.0f) == std::nullopt);
	CHECK(At(0.6f, 0.3f) == Right);
	// It stays so while the finger wavers, until another is clearly meant or it is nearly back.
	CHECK(At(0.4f, 0.0f) == Right);
	CHECK(At(0.6f, 0.7f) == Right);
	CHECK(At(0.4f, 0.7f) == Down);
	CHECK(At(0.6f, 0.7f) == Down);
	CHECK(At(-0.2f, 0.2f) == std::nullopt);
	CHECK(At(-0.9f, -0.8f) == Left);
	CHECK(At(0.1f, -2.0f) == Up);
	Touch.Release(5);
	CHECK(Pad.Take().Points == std::nullopt);
}

TEST_CASE("A directional pad stands in the stick's place, and its ways are where they are drawn", "[Sdl]")
{
	using enum EPadButton;
	FPlayersPad Pad;
	FTouchPad Touch(Pad);
	Touch.Follow(PhoneAcross, 1.0f);
	Touch.Press(4, Touch.Controls().front().X + 0.1f, Touch.Controls().front().Y);
	Touch.SetCross(true);
	const FPadState Lifted = Pad.Take();
	CHECK(Lifted.Axis(EPadAxis::LeftX) == 0.0f);
	const FTouchControl Way = Touch.Controls().front();
	const auto At = [&](float X, float Y)
	{
		Touch.Move(5, Way.X + X * Way.Radius, Way.Y + Y * Way.Radius);
		Pad.Take();
		const FPadState Now = Pad.Take();
		CHECK(Now.Axis(EPadAxis::LeftX) == 0.0f);
		std::vector<EPadButton> Held;
		for (const EPadButton Each : {Up, Down, Left, Right}) { if (Holds(Now, Each)) { Held.push_back(Each); } }
		CHECK((Held.empty() == !Now.Points && (!Now.Points || std::ranges::find(Held, *Now.Points) != Held.end())));
		return Held;
	};
	using FWays = std::vector<EPadButton>;
	// Beside it too the finger is on the way it stands from its middle.
	CHECK(Touch.Press(5, 0.75f, Way.Y));
	CHECK(Holds(Pad.Take(), Right));
	CHECK(Touch.Push() == std::array<float, 2>{1.0f, 0.0f});
	CHECK(At(0.1f, 0.1f) == FWays{});
	CHECK(At(0.0f, -0.6f) == FWays{Up});
	// Off the way a little it stays that way alone; between two both are held, until it is clearly on one again.
	CHECK(At(0.25f, -0.6f) == FWays{Up});
	CHECK(At(0.5f, -0.6f) == FWays{Up, Right});
	CHECK(At(0.29f, -0.6f) == FWays{Up, Right});
	CHECK(At(0.2f, -0.6f) == FWays{Up});
	CHECK(At(-0.7f, 0.7f) == FWays{Down, Left});
	Touch.Release(5);
	CHECK(Pad.Take().Buttons.none());
	CHECK(Touch.Push() == std::array<float, 2>{});
	// The shortest tap moves in the menus as in play.
	Touch.Press(5, Way.X, Way.Y + 0.6f * Way.Radius);
	Touch.Release(5);
	const FPadState Tapped = Pad.Take();
	CHECK((Holds(Tapped, Down) && Tapped.Points == Down));
}

TEST_CASE("The touch pad goes while a scene is watched, and a touch brings it back for a while", "[Sdl]")
{
	SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
	REQUIRE(SDL_InitSubSystem(SDL_INIT_VIDEO));
	FPlayersPad Pad;
	FDeviceInput Input(Pad);
	Input.SetScreen(PhoneAcross, 411.0f);
	FTouchPad Laid(Pad);
	Laid.Follow(PhoneAcross, 1.0f);
	const FTouchControl Cross = ControlOf(Laid, EPadButton::Cross);
	SDL_Event Finger{};
	Finger.tfinger.fingerID = 3;
	Finger.tfinger.x = Cross.X / PhoneAcross;
	Finger.tfinger.y = Cross.Y;
	const auto Touches = [&](bool bDown)
	{
		Finger.type = bDown ? SDL_EVENT_FINGER_DOWN : SDL_EVENT_FINGER_UP;
		Input.HandleEvent(Finger);
	};
	const auto Pass = [&](bool bWatches, double Seconds)
	{
		for (double Each = 0.0; Each < Seconds; Each += 0.05) { Input.Watch(bWatches, 0.05); }
	};
	Touches(true);
	Touches(false);
	Pass(false, 10.0);
	REQUIRE(Input.ShownTouchPad() != nullptr);
	CHECK(Input.TouchShows() == 1.0f);

	Pass(true, 0.1);
	CHECK(Input.TouchShows() < 1.0f);
	Pass(true, 0.5);
	CHECK(Input.ShownTouchPad() == nullptr);
	// The first touch is for the pad alone, the next is a press.
	Touches(true);
	CHECK(Pad.Take().Buttons.none());
	Touches(false);
	Pass(true, 0.5);
	REQUIRE(Input.ShownTouchPad() != nullptr);
	CHECK(Input.TouchShows() == 1.0f);
	Pass(true, 3.0);
	Touches(true);
	CHECK(Holds(Pad.Take(), EPadButton::Cross));
	// It stays for as long as it is held, and a while after.
	Pass(true, 10.0);
	CHECK(Input.ShownTouchPad() != nullptr);
	Touches(false);
	Pass(true, 3.0);
	CHECK(Input.ShownTouchPad() != nullptr);
	Pass(true, 2.0);
	CHECK(Input.ShownTouchPad() == nullptr);
	// Play has it back without a touch, and at once to be pressed.
	Pass(false, 0.05);
	Touches(true);
	CHECK(Holds(Pad.Take(), EPadButton::Cross));
	Touches(false);
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

TEST_CASE("The touch pad is shown while the screen is what is played with", "[Sdl]")
{
	// SDL knows its touch screens only with a video driver.
	SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
	REQUIRE(SDL_InitSubSystem(SDL_INIT_VIDEO));
	FPlayersPad Pad;
	FDeviceInput Input(Pad);
	Input.SetScreen(PhoneAcross, 411.0f);
	CHECK(Input.ShownTouchPad() == nullptr);
	SDL_Event Finger{};
	Finger.type = SDL_EVENT_FINGER_DOWN;
	Finger.tfinger.fingerID = 3;
	FTouchPad Laid(Pad);
	Laid.Follow(PhoneAcross, 1.0f);
	const FTouchControl Cross = ControlOf(Laid, EPadButton::Cross);
	Finger.tfinger.x = Cross.X / PhoneAcross;
	Finger.tfinger.y = Cross.Y;
	// The first touch brings it, the next presses.
	Input.HandleEvent(Finger);
	REQUIRE(Input.ShownTouchPad() != nullptr);
	CHECK(Pad.Take().Buttons.none());
	Input.HandleEvent(Finger);
	CHECK(Holds(Pad.Take(), EPadButton::Cross));
	Finger.type = SDL_EVENT_FINGER_UP;
	Input.HandleEvent(Finger);
	CHECK(Pad.Take().Buttons.none());

	SDL_Event Key{};
	Key.type = SDL_EVENT_KEY_DOWN;
	Key.key.down = true;
	Key.key.scancode = SDL_SCANCODE_VOLUMEUP;
	Input.HandleEvent(Key);
	CHECK(Input.ShownTouchPad() != nullptr);
	Key.key.scancode = SDL_SCANCODE_AC_BACK;
	Input.HandleEvent(Key);
	CHECK(Pad.Take().bGoesBack);
	CHECK(Input.ShownTouchPad() != nullptr);
	Key.type = SDL_EVENT_KEY_UP;
	Key.key.down = false;
	Input.HandleEvent(Key);
	CHECK_FALSE(Pad.Take().bGoesBack);
	Key.type = SDL_EVENT_KEY_DOWN;
	Key.key.down = true;
	Key.key.scancode = SDL_SCANCODE_RETURN;
	Input.HandleEvent(Key);
	CHECK(Input.ShownTouchPad() == nullptr);
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

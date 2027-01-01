#include "Input/DeviceInput.h"

#include "Input/PlayersPad.h"

#include <SDL3/SDL_touch.h>
#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Sdl;

namespace
{
	constexpr SDL_JoystickID Gamepad = 7;

	SDL_Event KeyEvent(SDL_Scancode Scancode, SDL_Keycode Key, bool bDown, bool bRepeat = false)
	{
		SDL_Event Event{};
		Event.type = bDown ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
		Event.key.scancode = Scancode;
		Event.key.key = Key;
		Event.key.down = bDown;
		Event.key.repeat = bRepeat;
		return Event;
	}

	SDL_Event ButtonEvent(SDL_GamepadButton Button, bool bDown)
	{
		SDL_Event Event{};
		Event.type = bDown ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
		Event.gbutton.which = Gamepad;
		Event.gbutton.button = static_cast<Uint8>(Button);
		Event.gbutton.down = bDown;
		return Event;
	}

	SDL_Event AxisEvent(SDL_GamepadAxis Axis, Sint16 Value)
	{
		SDL_Event Event{};
		Event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
		Event.gaxis.which = Gamepad;
		Event.gaxis.axis = static_cast<Uint8>(Axis);
		Event.gaxis.value = Value;
		return Event;
	}
}

TEST_CASE("The keyboard and the mouse press the keys the game is played with", "[Sdl]")
{
	FPlayersPad Pad;
	FDeviceInput Input(Pad);
	Input.HandleEvent(KeyEvent(SDL_SCANCODE_W, SDLK_W, true));
	const FPadState First = Pad.Take();
	CHECK(First.Axis(EPadAxis::LeftY) == -1.0f);
	CHECK(First.Struck == KeyNamed("W"));
	CHECK(First.Device == EButtonStyle::Keyboard);
	// A key held is not struck again as it repeats.
	Input.HandleEvent(KeyEvent(SDL_SCANCODE_W, SDLK_W, true, true));
	CHECK(Pad.Take().Struck == NoKey);
	Input.HandleEvent(KeyEvent(SDL_SCANCODE_W, SDLK_W, false));
	CHECK(Pad.Take().Axis(EPadAxis::LeftY) == 0.0f);

	SDL_Event Click{};
	Click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
	Click.button.button = SDL_BUTTON_LEFT;
	Click.button.down = true;
	Click.button.which = SDL_TOUCH_MOUSEID;
	Input.HandleEvent(Click);
	CHECK(Pad.Take().Struck == NoKey);
	Click.button.which = 1;
	Input.HandleEvent(Click);
	CHECK(Pad.Take().Struck == KeyNamed("LeftMouseButton"));
}

TEST_CASE("A gamepad's buttons, sticks and triggers are the pad's by their places", "[Sdl]")
{
	FPlayersPad Pad;
	FDeviceInput Input(Pad);
	constexpr std::pair<SDL_GamepadButton, EPadButton> Places[] = {{SDL_GAMEPAD_BUTTON_SOUTH, EPadButton::Cross}, {SDL_GAMEPAD_BUTTON_EAST, EPadButton::Circle},
		{SDL_GAMEPAD_BUTTON_WEST, EPadButton::Square}, {SDL_GAMEPAD_BUTTON_NORTH, EPadButton::Triangle}, {SDL_GAMEPAD_BUTTON_START, EPadButton::Options},
		{SDL_GAMEPAD_BUTTON_BACK, EPadButton::TouchPad}, {SDL_GAMEPAD_BUTTON_TOUCHPAD, EPadButton::TouchPad}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, EPadButton::Left}};
	for (const auto& [Button, Meant] : Places)
	{
		Input.HandleEvent(ButtonEvent(Button, true));
		const FPadState Pressed = Pad.Take();
		CHECK(Pressed.Buttons.count() == 1);
		CHECK(Pressed.Held(Meant));
		CHECK(Pressed.Device != EButtonStyle::Keyboard);
		Input.HandleEvent(ButtonEvent(Button, false));
		CHECK(Pad.Take().Buttons.none());
	}
	// The home button is the system's.
	Input.HandleEvent(ButtonEvent(SDL_GAMEPAD_BUTTON_GUIDE, true));
	CHECK(Pad.Take().Buttons.none());

	Input.HandleEvent(AxisEvent(SDL_GAMEPAD_AXIS_LEFTX, SDL_JOYSTICK_AXIS_MIN));
	Input.HandleEvent(AxisEvent(SDL_GAMEPAD_AXIS_RIGHTY, SDL_JOYSTICK_AXIS_MAX));
	const FPadState Pushed = Pad.Take();
	CHECK(Pushed.Axis(EPadAxis::LeftX) == -1.0f);
	CHECK(Pushed.Axis(EPadAxis::RightY) == 1.0f);

	// A trigger is a button that is struck once as it is pulled, however it trembles.
	Input.HandleEvent(AxisEvent(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1000));
	CHECK(Pad.Take().Buttons.none());
	Input.HandleEvent(AxisEvent(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 25000));
	CHECK(Pad.Take().StruckButton == EPadButton::R2);
	Input.HandleEvent(AxisEvent(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 26000));
	const FPadState Pulled = Pad.Take();
	CHECK(Pulled.Held(EPadButton::R2));
	CHECK_FALSE(Pulled.StruckButton);

	// Behind another window nothing is held, and the trigger let go there may be pulled again.
	SDL_Event Lost{};
	Lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
	Input.HandleEvent(Lost);
	const FPadState Away = Pad.Take();
	CHECK(Away.Buttons.none());
	CHECK(Away.Axis(EPadAxis::LeftX) == 0.0f);
	Input.HandleEvent(AxisEvent(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 25000));
	CHECK(Pad.Take().StruckButton == EPadButton::R2);
}

TEST_CASE("The pictures of the buttons are those of the gamepad's kind, or go by its name", "[Sdl]")
{
	CHECK(StyleOfGamepad(SDL_GAMEPAD_TYPE_PS3, nullptr) == EButtonStyle::PlayStation);
	CHECK(StyleOfGamepad(SDL_GAMEPAD_TYPE_PS5, "Wireless Controller") == EButtonStyle::PlayStation);
	CHECK(StyleOfGamepad(SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO, nullptr) == EButtonStyle::Nintendo);
	CHECK(StyleOfGamepad(SDL_GAMEPAD_TYPE_XBOXONE, "Xbox One Controller") == EButtonStyle::Xbox);
	CHECK(StyleOfGamepad(SDL_GAMEPAD_TYPE_STANDARD, nullptr) == EButtonStyle::Xbox);
}

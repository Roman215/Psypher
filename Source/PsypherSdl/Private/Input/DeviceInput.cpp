#include "Input/DeviceInput.h"

#include "Input/HidGamepads.h"
#include "Input/KeyNames.h"
#include "Input/PlayersPad.h"
#include "Kit/KeyNames.h"
#include "Kit/TouchFeedback.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_touch.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace Psypher::Sdl
{
	namespace
	{
		/** A gamepad's buttons by their places; select stands for the touch pad on those without one. */
		std::optional<EPadButton> ButtonOf(uint8 Button)
		{
			switch (Button)
			{
			case SDL_GAMEPAD_BUTTON_SOUTH: return EPadButton::Cross;
			case SDL_GAMEPAD_BUTTON_EAST: return EPadButton::Circle;
			case SDL_GAMEPAD_BUTTON_WEST: return EPadButton::Square;
			case SDL_GAMEPAD_BUTTON_NORTH: return EPadButton::Triangle;
			case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return EPadButton::L1;
			case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return EPadButton::R1;
			case SDL_GAMEPAD_BUTTON_LEFT_STICK: return EPadButton::L3;
			case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return EPadButton::R3;
			case SDL_GAMEPAD_BUTTON_START: return EPadButton::Options;
			case SDL_GAMEPAD_BUTTON_BACK:
			case SDL_GAMEPAD_BUTTON_TOUCHPAD: return EPadButton::TouchPad;
			case SDL_GAMEPAD_BUTTON_DPAD_UP: return EPadButton::Up;
			case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return EPadButton::Down;
			case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return EPadButton::Left;
			case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return EPadButton::Right;
			default: return std::nullopt;
			}
		}

		EButtonStyle StyleOf(SDL_JoystickID Which) { return StyleOfGamepad(SDL_GetGamepadTypeForID(Which), SDL_GetGamepadNameForID(Which)); }
	}

	EButtonStyle StyleOfGamepad(SDL_GamepadType Type, const char* Name)
	{
		switch (Type)
		{
		case SDL_GAMEPAD_TYPE_PS3:
		case SDL_GAMEPAD_TYPE_PS4:
		case SDL_GAMEPAD_TYPE_PS5: return EButtonStyle::PlayStation;
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return EButtonStyle::Nintendo;
		default: return StyleOfPad(Name != nullptr ? Name : "");
		}
	}

	void FDeviceInput::HandleEvent(const SDL_Event& Event)
	{
		const auto Strike = [this](std::string_view Name, bool bDown)
		{
			const FKeyNumber Key = KeyNamed(Name);
			// A phone's own buttons have no names here.
			bTouched = bTouched && (Name.empty() || !bDown);
			bDown ? Pad.Press(Key) : Pad.Release(Key);
		};
		switch (Event.type)
		{
		case SDL_EVENT_KEY_DOWN:
		case SDL_EVENT_KEY_UP:
			if (Event.key.repeat) { break; }
			if (Event.key.scancode == SDL_SCANCODE_AC_BACK)
			{
				// Android's, a button or a swipe from the side.
				Pad.GoBack(Event.key.down);
				break;
			}
			Strike(SdlKit::KeyName(Event.key), Event.key.down);
			break;
		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP:
			if (Event.button.which != SDL_TOUCH_MOUSEID) { Strike(SdlKit::MouseButtonName(Event.button.button), Event.button.down); }
			break;
		case SDL_EVENT_FINGER_DOWN:
		case SDL_EVENT_FINGER_MOTION:
		case SDL_EVENT_FINGER_UP:
		case SDL_EVENT_FINGER_CANCELED: TakeFinger(Event.tfinger); break;
		case SDL_EVENT_WINDOW_FOCUS_LOST:
			// What is held is let go: its release then goes elsewhere.
			Touch.ReleaseAll();
			Pad.ReleaseAll();
			Pulled = {};
			break;
		case SDL_EVENT_GAMEPAD_ADDED:
			if (SDL_Gamepad* const Gamepad = Opened.Open(Event.gdevice))
			{
				const char* const Name = SDL_GetGamepadName(Gamepad);
				SDL_Log("A gamepad is there: %s", Name != nullptr ? Name : "without a name");
				ExpectDevice();
			}
			break;
		case SDL_EVENT_GAMEPAD_REMOVED:
			Opened.Close(Event.gdevice);
			if (Event.gdevice.which == Played)
			{
				Pad.ReleaseAll();
				Pulled = {};
				Played = 0;
			}
			ExpectDevice();
			break;
		case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
		case SDL_EVENT_GAMEPAD_BUTTON_UP: PressButton(Event.gbutton.which, Event.gbutton.button, Event.gbutton.down); break;
		case SDL_EVENT_GAMEPAD_AXIS_MOTION: MoveAxis(Event.gaxis.which, Event.gaxis.axis, Event.gaxis.value); break;
		default: break;
		}
	}

	void FDeviceInput::ExpectDevice()
	{
		if (!Pad.IsPlayed())
		{
			SDL_Gamepad* const Last = Opened.Last();
			Pad.Expect(Last != nullptr ? StyleOf(SDL_GetGamepadID(Last)) : bTouched ? EButtonStyle::PlayStation : EButtonStyle::Keyboard);
		}
	}

	void FDeviceInput::TakeFinger(const SDL_TouchFingerEvent& Event)
	{
		// A laptop's touch pad has fingers too, which point at nothing on the screen.
		if (const SDL_TouchDeviceType On = SDL_GetTouchDeviceType(Event.touchID);
			On == SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE || On == SDL_TOUCH_DEVICE_INDIRECT_RELATIVE)
		{
			return;
		}
		const float X = Event.x * Touch.Across();
		if (Event.type == SDL_EVENT_FINGER_DOWN)
		{
			// The first after another device, or in a scene, brings the pad back, and is no more than that.
			const bool bThere = std::exchange(bTouched, true) && !IsPutAway();
			SinceTouch = 0.0;
			if (bThere && Touch.Press(Event.fingerID, X, Event.y))
			{
				SdlKit::FeelTouch();
			}
		}
		else if (Event.type == SDL_EVENT_FINGER_MOTION) { Touch.Move(Event.fingerID, X, Event.y); }
		else { Touch.Release(Event.fingerID); }
	}

	void FDeviceInput::Watch(bool bIt, double Seconds)
	{
		constexpr double Fades = 0.25;
		if (!std::exchange(bWatches, bIt)) { SinceTouch = StaysFor; }
		SinceTouch = Touch.HasFingers() ? 0.0 : SinceTouch + Seconds;
		const float By = static_cast<float>(Seconds / Fades);
		There = std::clamp(There + (IsPutAway() ? -By : By), 0.0f, 1.0f);
	}

	void FDeviceInput::PressButton(SDL_JoystickID Which, uint8 Button, bool bDown)
	{
		if (const std::optional<EPadButton> Meant = ButtonOf(Button))
		{
			if (bDown)
			{
				Played = Which;
				bTouched = false;
				Pad.Press(*Meant, StyleOf(Which));
			}
			else
			{
				Pad.Release(*Meant);
			}
		}
	}

	void FDeviceInput::MoveAxis(SDL_JoystickID Which, uint8 Axis, int16 Value)
	{
		const float Along = std::max(static_cast<float>(Value) / 32767.0f, -1.0f);
		constexpr float Meant = 0.5f;
		bTouched = bTouched && std::abs(Along) < Meant;
		const auto Push = [&](EPadAxis On) { Pad.Push(On, Along, StyleOf(Which)); };
		const auto Pull = [&](EPadButton On, bool& bPulled)
		{
			const bool bNow = GamepadTriggerThreshold < Along;
			if (std::exchange(bPulled, bNow) == bNow)
			{
				return;
			}
			if (bNow)
			{
				Played = Which;
				Pad.Press(On, StyleOf(Which));
			}
			else
			{
				Pad.Release(On);
			}
		};
		// SDL's axes grow to the right and down, as the game's do.
		switch (Axis)
		{
		case SDL_GAMEPAD_AXIS_LEFTX: Push(EPadAxis::LeftX); break;
		case SDL_GAMEPAD_AXIS_LEFTY: Push(EPadAxis::LeftY); break;
		case SDL_GAMEPAD_AXIS_RIGHTX: Push(EPadAxis::RightX); break;
		case SDL_GAMEPAD_AXIS_RIGHTY: Push(EPadAxis::RightY); break;
		case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: Pull(EPadButton::L2, Pulled[0]); break;
		case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: Pull(EPadButton::R2, Pulled[1]); break;
		default: break;
		}
	}

	void FDeviceInput::Shake(uint8 Strength) { Opened.Shake(Played, static_cast<Uint16>(Strength * 257)); }
}

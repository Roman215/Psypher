#pragma once

#include "Foundation/Types.h"
#include "Input/ButtonStyle.h"
#include "Input/TouchPad.h"
#include "Kit/Gamepads.h"

#include <SDL3/SDL_events.h>

#include <array>

namespace Psypher::Sdl
{
	/** What SDL tells of the player's devices, on the pad the game reads: the keyboard, the mouse's buttons, every gamepad and a touch
	 * screen. */
	class FDeviceInput
	{
	public:
		/** The pad outlasts it. */
		explicit FDeviceInput(FPlayersPad& InPad) : Pad(InPad), Touch(InPad) {}

		void HandleEvent(const SDL_Event& Event);
		/** The large motor of the gamepad that is played with turns so strongly, of 255. */
		void Shake(uint8 Strength);
		/** The screen the fingers are on: its width in its heights, and its height in density-independent pixels. */
		void SetScreen(float Across, float Height) { Touch.Follow(Across, FTouchPad::ScaleFor(Height)); }
		/** A directional pad stands on the screen in the stick's place. */
		void SetTouchCross(bool bIt) { Touch.SetCross(bIt); }
		/** L2 and R2 stand on the screen, each where the game has something for it. */
		void SetTouchTriggers(bool bLeft, bool bRight) { Touch.SetTriggers(bLeft, bRight); }
		/** The touch pad while the game is played with it (else null): a phone's from the start, any other screen's from the first touch, until
		 * a gamepad or the keyboard is used. */
		const FTouchPad* ShownTouchPad() const { return bTouched && 0.0f < There ? &Touch : nullptr; }
		/** How far it is there, as it comes and goes. */
		float TouchShows() const { return There; }
		/** So many seconds of a scene that is only watched, or of play: in a scene the touch pad goes, and a touch brings it back for a
		 * while. */
		void Watch(bool bIt, double Seconds);

	private:
		void PressButton(SDL_JoystickID Which, uint8 Button, bool bDown);
		void MoveAxis(SDL_JoystickID Which, uint8 Axis, int16 Value);
		void TakeFinger(const SDL_TouchFingerEvent& Event);
		bool IsPutAway() const { return bWatches && StaysFor <= SinceTouch; }
		/** Until anything is pressed the gamepad that is plugged in is the one that is played with, or else the keyboard, or a phone's
		 * screen. */
		void ExpectDevice();

		FPlayersPad& Pad;
		SdlKit::FGamepads Opened;
		/** The gamepad that is played with, and its triggers that are pulled. */
		SDL_JoystickID Played = 0;
		std::array<bool, 2> Pulled{};
		FTouchPad Touch;
#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
		bool bTouched = true;
#else
		bool bTouched = false;
#endif
		/** The seconds the touch pad stays after a touch while a scene is watched. */
		static constexpr double StaysFor = 4.0;
		bool bWatches = false;
		double SinceTouch = 0.0;
		float There = 1.0f;
	};

	/** Whose buttons a gamepad shows: by its kind, or where SDL knows none, its name. */
	EButtonStyle StyleOfGamepad(SDL_GamepadType Type, const char* Name);
}

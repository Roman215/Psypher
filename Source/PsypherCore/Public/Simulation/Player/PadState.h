#pragma once

#include "Foundation/Types.h"
#include "Input/ButtonStyle.h"
#include "Input/HidGamepads.h"
#include "Input/KeyNames.h"

#include <array>
#include <bitset>
#include <optional>

namespace Psypher
{
	/** A pad's buttons, by their places and named as the game's own pictures name them. */
	enum class EPadButton : uint8
	{
		Up, Down, Left, Right,
		Triangle, Circle, Cross, Square,
		Options, TouchPad,
		L1, R1, L3, R3, L2, R2,
		Count,
	};

	/** A pad's sticks, each axis from -1 to 1: to the right and down. */
	enum class EPadAxis : uint8 { LeftX, LeftY, RightX, RightY, Count };

	/** A stick's axis as a pad is read: nothing inside its stick's dead zone, each axis apart from the other, so that a stick
	 * let go moves nothing; past it, as far as it is pushed. */
	constexpr float PadStickAxis(EPadAxis Axis, float Value)
	{
		const float Zone = Axis == EPadAxis::LeftX || Axis == EPadAxis::LeftY ? GamepadLeftStickDeadZone : GamepadRightStickDeadZone;
		return Value < -Zone || Zone < Value ? Value : 0.0f;
	}

	/** What a pad holds at one moment, whatever the device it is read from. */
	struct FPadState
	{
		std::bitset<static_cast<std::size_t>(EPadButton::Count)> Buttons;
		std::array<float, static_cast<std::size_t>(EPadAxis::Count)> Axes{};
		/** The buttons of the device it was last played with; and a key and a pad's button struck since the last moment (none: none
		 * was), whatever they stand for. */
		EButtonStyle Device = EButtonStyle::PlayStation;
		FKeyNumber Struck = NoKey;
		std::optional<EPadButton> StruckButton;
		/** It is moved with by a finger on a screen, which slides off its way unfelt: in the menus it has the one way it clearly points (none:
		 * none), whatever its stick and its directional pad say. */
		bool bByFinger = false;
		std::optional<EPadButton> Points;
		/** A phone's own way back is held, which no pad has: it leaves a menu, and pauses where there is none. */
		bool bGoesBack = false;

		bool Held(EPadButton Button) const { return Buttons.test(static_cast<std::size_t>(Button)); }
		void Hold(EPadButton Button, bool bHeld = true) { Buttons.set(static_cast<std::size_t>(Button), bHeld); }
		/** Both shoulders, select and start held at once: the old way back to the title from anywhere. */
		bool AsksReset() const
		{
			return Held(EPadButton::L1) && Held(EPadButton::R1) && Held(EPadButton::TouchPad) && Held(EPadButton::Options);
		}
		float Axis(EPadAxis Which) const { return Axes[static_cast<std::size_t>(Which)]; }
		void Push(EPadAxis Which, float Value) { Axes[static_cast<std::size_t>(Which)] = Value; }
	};
}

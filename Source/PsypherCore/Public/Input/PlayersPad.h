#pragma once

#include "Foundation/Types.h"
#include "Input/ButtonStyle.h"
#include "Input/KeyBindings.h"
#include "Input/KeyNames.h"
#include "Input/PadButtons.h"
#include "Simulation/Player/PadState.h"

#include <array>
#include <bitset>
#include <cstddef>
#include <optional>
#include <set>
#include <utility>

namespace Psypher
{
	/**
	 * The player's devices as the pad the game reads: a gamepad's buttons by their places, or as the player has given them, and the
	 * keyboard with the mouse's buttons beside it, by the keys the player has given. A key pressed and let go between two of the game's
	 * steps is still held for one of them.
	 */
	class FPlayersPad
	{
	public:
		/** The keyboard's keys and the pad's buttons; what is held is let go as they change. */
		PSYPHERCORE_API void SetBindings(const FKeyBindings& Given, const FPadButtons& GivenOnPad = {});

		/** A button of a gamepad's, and whose buttons that one shows; a key or one of the mouse's buttons. */
		PSYPHERCORE_API void Press(EPadButton Button, EButtonStyle Pad);
		PSYPHERCORE_API void Press(FKeyNumber Key);
		PSYPHERCORE_API void Release(EPadButton Button);
		PSYPHERCORE_API void Release(FKeyNumber Key);
		/** A phone's own way back is taken, or let go. */
		PSYPHERCORE_API void GoBack(bool bDown);
		/** A stick's axis moved: from -1 to 1, to the right and down. */
		PSYPHERCORE_API void Push(EPadAxis Axis, float Value, EButtonStyle Pad);
		/** A finger on a screen moves: the one way it points in the menus (none: none), until another device is played with. */
		void Point(std::optional<EPadButton> Way)
		{
			bByFinger = true;
			Points = Way;
			if (Way) { Pointed = Way; }
		}
		PSYPHERCORE_API void ReleaseAll();

		/** Whether anything has been pressed yet. Until then a pad that is plugged in is the one that is played with, or else the
		 * keyboard: whoever knows the devices tells which. */
		bool IsPlayed() const { return bPlayed; }
		PSYPHERCORE_API void Expect(EButtonStyle Device);

		/** What the pad holds for the game's next step. */
		PSYPHERCORE_API FPadState Take();
		/** The buttons of the reset have come to be held together since it was last asked. */
		bool TakeReset() { return std::exchange(bReset, false); }

		/** What the keyboard has besides the game's buttons: the game saved at once, and gone back to. */
		enum class EQuickKey : uint8 { Save, Load };
		/** The last of those keys struck since it was last asked: none is while the player has given the key to a button. */
		std::optional<EQuickKey> TakeQuick() { return std::exchange(Quick, std::nullopt); }

	private:
		/** The device something is pressed on is the one that is played with. */
		void PlayWith(EButtonStyle Style);

		using FButtons = std::bitset<static_cast<std::size_t>(EPadButton::Count)>;

		FKeyBindings Bindings;
		FPadButtons PadButtons;
		EButtonStyle Device = EButtonStyle::Keyboard;
		bool bPlayed = false;
		/** The reset's buttons are held, as the last step had it; and are newly so. */
		bool bHoldsReset = false, bReset = false;
		std::optional<EQuickKey> Quick;
		/** The last key and the pad's last button struck since the game's last step. */
		FKeyNumber Struck = NoKey;
		std::optional<EPadButton> StruckButton;
		/** What is held, and what was pressed since the last step took the pad's state. */
		FButtons HeldButtons, PressedButtons;
		std::set<FKeyNumber> HeldKeys, PressedKeys;
		bool bHeldBack = false, bPressedBack = false;
		std::array<float, static_cast<std::size_t>(EPadAxis::Count)> Axes{};
		bool bByFinger = false;
		/** The way it points, and the last it has pointed since the game's last step. */
		std::optional<EPadButton> Points, Pointed;
	};
}

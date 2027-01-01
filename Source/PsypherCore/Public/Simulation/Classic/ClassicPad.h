#pragma once

#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Player/PadState.h"

#include <array>
#include <bitset>

namespace Psypher::Simulation
{
	/** What the Classic game asks its pad for, by its own numbers: buttons by their places, then by what they do. */
	enum class EClassicButton : uint8
	{
		Options = 0x00,
		TouchPad = 0x01,
		/** The ways, of the directional pad or of the left stick. */
		Up = 0x02,
		Down = 0x03,
		Left = 0x04,
		Right = 0x05,
		Triangle = 0x06,
		Cross = 0x07,
		Square = 0x08,
		Circle = 0x09,
		/** R1 and L1. */
		NextPage = 0x0A,
		PageBefore = 0x0B,
		Strike = 0x10,
		StrikeHeld = 0x11,
		Jump = 0x12,
		Stone = 0x13,
		Bag = 0x14,
		Ring = 0x15,
		/** What takes in the menus, and what leaves them. */
		Take = 0x16,
		Cancel = 0x17,
		/** What speaks to whom she is near. */
		Speak = 0x18,
		Pause = 0x19,
		Stats = 0x1A,
		ZoneMap = 0x1B,
		Mixing = 0x1C,
		/** The touch pad, which opens and closes the board of her bags and that of her numbers as their own buttons do. */
		MixingToo = 0x24,
		StatsToo = 0x25,
		/** The strike held for the guard as the options of the third character on have it (`StrikeHeld` is that of the first two). */
		MercedesHolds = 0x26,
		OswaldHolds = 0x27,
		VelvetHolds = 0x28,
		Count = 0x29
	};

	/**
	 * The pad as the Classic game reads it: how long each button has been held. The ways are the directional pad's, or the
	 * left stick's when that is off its middle and the pad's are free.
	 */
	class FClassicPad
	{
	public:
		/** The buttons the options give to what she does. */
		PSYPHERCORE_API void TakeButtons(const FClassicFlags& Flags);
		/** A step's pad; `bCrossTakes`: cross takes in the menus and circle leaves them. */
		PSYPHERCORE_API void Advance(const FPadState& Pad, bool bCrossTakes);

		/** Held for so many steps. */
		PSYPHERCORE_API bool Held(EClassicButton Button, int32 Steps = 1) const;
		bool Pressed(EClassicButton Button) const { return HeldFor(Button, true) == 1; }
		/** Pressed, or held for so long that a menu goes on: from its step `First` after that one, each `Then` steps. */
		PSYPHERCORE_API bool Repeats(EClassicButton Button, int32 First, int32 Then) const;
		/** Up for so many steps. */
		PSYPHERCORE_API bool Released(EClassicButton Button, int32 Steps) const;
		/** How fast it is pressed again and again: a press counts for more than the steps it is up take away. */
		PSYPHERCORE_API int32 Haste(EClassicButton Button) const;
		/** Its presses so far count for nothing. */
		PSYPHERCORE_API void ForgetPresses(EClassicButton Button);
		/** One button is not read until it is let go. */
		PSYPHERCORE_API void Ignore(EClassicButton Button);
		/** One of the pad's own buttons was pressed just now, whatever it does. */
		PSYPHERCORE_API bool AnyPressed() const;
		/** Nothing of it is held. */
		PSYPHERCORE_API bool Rests() const;
		/** The key and the pad's button struck just now, whatever they stand for (none: none was). */
		FKeyNumber Struck() const { return KeyStruck; }
		std::optional<EPadButton> StruckButton() const { return ButtonStruck; }
		/** Cross takes in the menus, and circle leaves them. */
		bool CrossTakes() const { return bCrossTakesNow; }
		/** How far the right stick is pushed, across and down. */
		const std::array<float, 2>& RightStick() const { return Right; }
		/** What is held now is not read until it is let go. */
		PSYPHERCORE_API void IgnoreHeld();
		/** A button is not read at all while it is refused, whatever is held. */
		void Refuse(EClassicButton Button, bool bRefused) { Refused.set(static_cast<std::size_t>(Button), bRefused); }
		/** Nor are those of the strike, the guard, the leap and the ring of spells at home, where nobody fights. */
		void BeAtHome(bool bIt) { bAtHome = bIt; }
		/** Nothing of it is read while it is withheld: what is read then is held by the windows alone. */
		void Withhold(bool bIt) { bWithheld = bIt; }

	private:
		/** The pad's own buttons, then the left stick's four ways, and those a finger on a screen points in the menus, one at a time. */
		static constexpr std::size_t Sources = static_cast<std::size_t>(EPadButton::Count) + 8;

		std::size_t SourceOf(EClassicButton Button, bool bInMenu = false) const;
		/** The source of one of what she does, by its place among them. */
		std::size_t GivenTo(std::size_t Action) const;

		bool IsRefused(EClassicButton Button) const;
		/** The steps a button has been held, 0 while it is ignored. */
		int32 HeldFor(EClassicButton Button, bool bInMenu = false) const;

		std::array<int32, Sources> Steps{};
		/** The same of a phone's way back; and it is not heard until it is let go. */
		int32 BackSteps = 0;
		bool bBackIgnored = false;
		/** The steps each has been up, and what its presses count for. */
		std::array<int32, Sources> StepsUp{};
		std::array<int32, Sources> Presses{};
		std::array<float, 2> Right{};
		std::array<bool, Sources> Ignored{};
		/** The buttons that are not read until they are let go, whatever else the same one of the pad does. */
		std::bitset<static_cast<std::size_t>(EClassicButton::Count)> Barred;
		std::bitset<static_cast<std::size_t>(EClassicButton::Count)> Refused;
		std::array<int32, ClassicWord::AllButtons> Given{2, 1, ClassicWord::AsTheStrike, 5, 3, 4, 8, 6, 7, ClassicWord::AsTheStrike,
			ClassicWord::AsTheStrike, ClassicWord::AsTheStrike};
		bool bStick = false, bFinger = false;
		bool bWithheld = false;
		bool bAtHome = false;
		bool bCrossTakesNow = true;
		FKeyNumber KeyStruck = NoKey;
		std::optional<EPadButton> ButtonStruck;
	};
}

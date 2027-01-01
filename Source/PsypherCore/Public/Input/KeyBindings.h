#pragma once

#include "Foundation/Types.h"
#include "Input/KeyNames.h"
#include "Simulation/Player/PadState.h"

#include <array>
#include <cstddef>

namespace Psypher
{
	/** What of the pad a key stands for: its buttons in their own order, then each stick's four ways. */
	namespace PadControl
	{
		inline constexpr std::size_t LeftStickUp = static_cast<std::size_t>(EPadButton::Count), LeftStickDown = LeftStickUp + 1,
			LeftStickLeft = LeftStickUp + 2, LeftStickRight = LeftStickUp + 3, RightStickUp = LeftStickUp + 4,
			RightStickDown = LeftStickUp + 5, RightStickLeft = LeftStickUp + 6, RightStickRight = LeftStickUp + 7, Count = LeftStickUp + 8;
		constexpr std::size_t Of(EPadButton Button) { return static_cast<std::size_t>(Button); }
	}

	/** The keys the pad is played with from the keyboard and the mouse: up to two to each of its controls, and no key to two. */
	struct FKeyBindings
	{
		static constexpr std::size_t Each = 2;
		using FKeys = std::array<std::array<FKeyNumber, Each>, PadControl::Count>;

		/** As a new game has them: the left hand moves, the right hand's home row acts. */
		PSYPHERCORE_API static FKeyBindings Usual();

		FKeys Keys = Usual().Keys;

		/** A key given to a control, as its first. What was its first is its second then; whoever had the key is without it, and
		 * one left with none takes the key this control gives up. */
		PSYPHERCORE_API void Give(std::size_t Control, FKeyNumber Key);
		/** Enter goes to the button that takes in the menus and the backspace to the one that cancels, where the two have them the other
		 * way round. */
		PSYPHERCORE_API void LetEnterTake(bool bCrossTakes);
		/** The pad with a key held besides: its control's button, or a stick pushed all the way. */
		PSYPHERCORE_API void Hold(FKeyNumber Key, FPadState& Pad) const;
		/** A control has the key. */
		PSYPHERCORE_API bool Has(FKeyNumber Key) const;
		/** Each key is one there is, in one place, and every control that is usually played by keys has one. */
		PSYPHERCORE_API bool Fits() const;

		bool operator==(const FKeyBindings&) const = default;
	};
}

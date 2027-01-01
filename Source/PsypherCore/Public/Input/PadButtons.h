#pragma once

#include "Foundation/Types.h"
#include "Simulation/Player/PadState.h"

#include <array>
#include <cstddef>

namespace Psypher
{
	/** Which of a pad's buttons the player presses for each of those the game asks for: every button for one of them. */
	struct FPadButtons
	{
		static constexpr std::size_t Count = static_cast<std::size_t>(EPadButton::Count);
		using FPressed = std::array<EPadButton, Count>;

		/** Each as itself. */
		static constexpr FPressed Usual()
		{
			FPressed Made{};
			for (std::size_t Each = 0; Each < Count; ++Each) { Made[Each] = static_cast<EPadButton>(Each); }
			return Made;
		}

		FPressed Pressed = Usual();

		EPadButton For(EPadButton Asked) const { return Pressed[static_cast<std::size_t>(Asked)]; }
		/** A button given to one asked for; what had it takes the one that this gives up. */
		PSYPHERCORE_API void Give(EPadButton Asked, EPadButton Button);
		/** The pad with one of its buttons held besides, as the one the game asks for. */
		PSYPHERCORE_API void Hold(EPadButton Button, FPadState& Pad) const;
		/** Each button is there once. */
		PSYPHERCORE_API bool Fits() const;

		bool operator==(const FPadButtons&) const = default;
	};
}

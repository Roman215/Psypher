#pragma once

#include "Foundation/Types.h"

#include <array>
#include <span>

namespace Psypher
{
	/** The chain between a shot and where it was thrown from, as it is drawn. */
	struct FThrownChain
	{
		/** Where it hangs from the shot, and the places it runs through from where it began. */
		std::array<float, 2> Head{};
		std::span<const std::array<float, 2>> Places;
		/** How far its links have run along it, in texels. */
		float Run = 0.0f;
		uint8 Opacity = 255;
		/** A single stretch of whole links that fades from its middle to both its ends. */
		bool bFadesToEnds = false;
		/** Added to the picture instead of laid over it. */
		bool bAdded = false;
	};
}

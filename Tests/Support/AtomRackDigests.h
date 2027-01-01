#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** CRI's mixer whole, as the original digests each case of the core's test. */
	namespace AtomRackDigests
	{
		/** Each case's chunks (their frames and the master's eight speakers), then each voice's state and place: the
		 * original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Rack = {
			"05961d2f2803c92c", "628e20f52e08da44", "73f93927b500f554", "cacc7b68884d385e",
			"f045be010a17a76d", "ae57e62e0a49692e", "de281036481883f5", "cc7d6ff4aaccedba",
			"b4db71f6194c786e", "5af8fd9aaf8ec0f1", "d2a9c8e4ad178a79", "cfc2fcdd8396c2bd",
			"c17fd92682ca5b30", "889d316f340af81d", "07faa889de7b9f2a", "8d40564b33cbb9f4",
		};
	}
}

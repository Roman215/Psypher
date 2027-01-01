#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** CRI's reverb, as the original digests each case of the core's test. */
	namespace AtomReverbDigests
	{
		/** Each case's output channels and frames, outputs and silenced input after each step: the original's,
		 * made by the oracle. */
		inline constexpr std::array<std::string_view, 12> Reverb = {
			"4d046a8efa0d43cc", "2032fa85e12e6496", "a791bb1ade552fd5", "72e0563e67976690",
			"a437c1d7f3730231", "ebe47524fcf3b2b4", "fe7123e44b167f0c", "eadd8f73075120e9",
			"d35d87847f690c1d", "9e8d2d7b8050f542", "2313ee505485e696", "f901583d967eabd9",
		};
	}
}

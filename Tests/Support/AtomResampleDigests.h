#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** CRI's mixer's resampler, as the original digests each case of the core's test. */
	namespace AtomResampleDigests
	{
		/** Each case's state, frames and history call after call: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 48> Resample = {
			"0c0de3113617bc9f", "1e087be9ea643b7d", "6c2ca05980353287", "54bc515e1f72c3fc",
			"a727dac151701278", "0f4c6672939b6f83", "f7444a159077d3d5", "01b0a175d95304e4",
			"a0617519aeb80370", "678602f6f83542b4", "2094648b798c131f", "95de6fd893db4270",
			"d0354ef0a5117829", "5737147aeee3e310", "12778e54bc5496ee", "4212e9a5cbf103db",
			"cc7959fa69aab2d6", "2aed0331a3d88d1f", "bfc253353d9e2bb3", "694cb1b28f51bfb3",
			"da9a6a361d276f16", "b55480ac88d12a74", "881f2a750f555385", "c2bb3504cfcfcbb5",
			"58f9c22c83f42683", "4324cb537007ba7d", "6939b596ae3d1312", "9322af927056890e",
			"f7639fe418a71852", "72ef8d18450da608", "b0e394d5d8389ea4", "0ec0771b4b31e1a9",
			"5b4c8c483998d928", "e4ab7fa86efb85f1", "fe650ba2a82be75d", "66763082879897ea",
			"583c129327becf40", "26d7b025cd5ba1f9", "cf4b52bf800a2cd7", "646839660e86a3be",
			"a5dbc015971bbae3", "ccaada3fcef6e911", "5123b0e8537164a3", "0c6215eb5dcfb547",
			"48736dd71ba94f56", "598390f3e667dd73", "deb48d9618ca438a", "1fa70491efb05584",
		};
	}
}

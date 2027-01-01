#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** The console's C library's qsort, as the original digests each case of the core's test. */
	namespace LibrarySortDigests
	{
		/** Each case's elements in their sorted order (and the adversary's keys): the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 24> Sort = {
			"ef13c83f461c2538", "873a4334d587534f", "e3f115625a595e82", "5b9651a33f2eb6c9",
			"ef13c83f461c2538", "af41017066d4099a", "b5b99aac8eb04270", "04be2d4d01e8cce5",
			"b2a358f491e9d043", "e62225ff82d172ca", "9069ca78e7450a28", "8bfa53fa1d9a6ade",
			"925cfec73f2a6ced", "385e16727e836beb", "dfebfecd3ea4fa00", "92a46d320aa56863",
			"42c493b0b1bce9a0", "b94a4470f7f6013e", "6df7256bc604f209", "ff6192d79f7814b4",
			"b0921198596dcb6f", "7d3d5f872b32dce3", "d00ca3642ab02d5b", "1f34ff2b6986d2a8",
		};
	}
}

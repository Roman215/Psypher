#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/**
	 * The group buffer, as the original digests each case of the core's test (`GroupBufferCases.h`): what the PS4 build's
	 * routines ask of the GPU, made by the oracle, one digest a case.
	 */
	namespace GroupBufferDigests
	{
		inline constexpr std::array<std::string_view, 32> Group = {
			"94b063059772d80d", "2a7d8963fabd8cb2", "9faf0998d9368733", "ebdbcab57704c454",
			"8d05e1461616b41a", "055509993dc24916", "5d6ddcf64312f3a7", "aa3264932a51f5f5",
			"9e90abc860ef04c1", "a146f0e73f54cbaa", "8d561f2aa24fb986", "ff4a6e97ab45f06c",
			"3c98f3abbf718a59", "54b9b532e9894a45", "ca2a6ad37b96d2f1", "5734a5e32de8fc5d",
			"40ab14290016945b", "906bf0705d5f87a5", "d621726962038a24", "1e2a7ce10bb3efce",
			"641aecd930574f3f", "01be3b5655819c95", "a0de8d65e94795fd", "a941d444dcda1cfa",
			"959df21634bcaf9a", "fde9f266a3149291", "1c3dad70c7dbb44c", "8cbd2a6ae17ac4cb",
			"f8a607851bfbcfa8", "dee0963dab79cf9c", "54efe7dac6daf122", "ffebfd7349e8abf7",
		};
	}
}

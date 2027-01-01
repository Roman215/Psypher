#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** CRI's mixer mixing a routing into its buses, as the original digests each case of the core's test. */
	namespace AtomMixDigests
	{
		/** Each case's buses and routing after the mix: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 48> Routing = {
			"81c37ab4d79fa4fc", "ff24ea88edefd03d", "cb8528eac5ed7911", "c47334684beead1f",
			"d9d86e49a5bfceee", "da40ab8bd157d612", "199dcd377c34bf0d", "ed3c738415f862ea",
			"6cebe386b81273cd", "fae797fbbcc0a974", "1aba6b691ee37283", "6e3f062e6011f8d7",
			"e10db17f1c5a8631", "e36914b83c8c47d2", "9d5b851d6fc05510", "b61028eef147f291",
			"64a140dbb5a57b48", "b2f22fe7ea2c9d78", "945c6cfadc96869d", "ba650bdd589a6a34",
			"95db52f544d29820", "bb94e2971605588f", "4fefe9166ec6457a", "30744eeba5cdf889",
			"1e1fc0f4e1658357", "a9ea93aa1de21e68", "444faa6304c53c98", "2ba7d783b98eb954",
			"47e188c32ef4bdc6", "fd4d96cd5b12b228", "59ab4c1b66c6e89e", "4702f479b10fab7d",
			"a6b17be950b5b59d", "d423441d03b96b5b", "6dac71ffccdd8119", "6587d6ef215ad21f",
			"8f9e792e5dc5ea5c", "d643cafbe57dabe1", "0c76d4fc27875ebd", "90171eb5078b3209",
			"96118dd795183c27", "2fbc51700a9342a1", "d21d72000112ae03", "03e50a547ef6d7b6",
			"3416e11662c4e80e", "c80fb7d110ff74ee", "752c0beab2cf8592", "ffd9a994083dc3c7",
		};
	}
}

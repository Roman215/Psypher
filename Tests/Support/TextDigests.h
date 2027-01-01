#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/**
	 * The text's layout, as the original digests each case of the core's test (`TextCases.h`): the original's, made by
	 * the oracle on the PS4 build, one digest a case.
	 */
	namespace TextDigests
	{
		/** Synthetic fonts, settings and strings. */
		inline constexpr std::array<std::string_view, 32> Layout = {
			"5a197f50fab71a08", "e049fcfe0a85bef5", "13f6674211cf8cad", "771376af9e1068b0",
			"7958066085faa382", "e09457d0883207d5", "c74b98e654c82b64", "a5e0de600856c739",
			"0eb34fe7a5534e98", "e954d5d2febf359e", "dd8fd3ba41a20251", "4c4f0bd906fe3b90",
			"9e07712c85c3af87", "69c93816ff7865d6", "c76b8c6b83e017ec", "12be8fabd05ce394",
			"10acc92fe2aa8392", "e8ab6a0b46e8dfb9", "c24c1f6138548664", "43fb3c14b343d801",
			"40bf0c6cf2807a6e", "3c0caa3776217e94", "f29de7f08f00fd5b", "f7f7a97d5195c418",
			"2588189c8706fd7e", "fa4b5c2855ae506a", "dad26a5013db718d", "70d62b6b2906140c",
			"a7ea623d5c3bccc3", "5079cacdf15a163a", "c1a97c218659b91b", "e94a2a499ce9c22f",
		};

		/** The game's own messages on its own fonts, as its start-up leaves them. */
		inline constexpr std::array<std::string_view, 16> Message = {
			"82820db3e720f24f", "469896762e9fa691", "30b9ad3943028f35", "ffa84ef00aa1bae0",
			"eb1b41dea0803d3d", "a95a4e6a084809da", "8d42fe25f4bf91a3", "cdb01a2e81a6e857",
			"648441e29b919432", "a00f6f54a0cd448f", "e1adde06d7d8cef1", "26e506340d31a4b2",
			"cfd93dc2fa7eb244", "3124b579ef0a3577", "feb4292b2dffadb6", "0abdc33e961e38a3",
		};
	}
}

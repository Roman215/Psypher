#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** CRI's player whole, as the original digests each case of the core's test. */
	namespace AtomPlayerDigests
	{
		/** Each server call's player status, then each chunk the mixer made (its frames and the master's eight
		 * speakers): the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Player = {
			"dbf773c92c673b5c", "d56760cec00e4979", "996a9b03e7dea5bd", "db41e22cc7a4e808",
			"6015ff3ff155badd", "9617cf276874e629", "84bd08a166aa7514", "885b380c14cc3403",
			"f524b716fa4876af", "a46ca4df40023b27", "d552732fbe647936", "45d47ae10c8d192d",
			"bbbf6212d081c78a", "e8508cbc73498b53", "04befb605a141b13", "0167160442430744",
		};
	}
}

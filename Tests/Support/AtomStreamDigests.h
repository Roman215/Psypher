#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** CRI's library playing the music's and voices' cues on the game's stream players, as the original digests each
	 * case of the core's test. */
	namespace AtomStreamDigests
	{
		/** Each server call's playback statuses and the stream players' current players' statuses, then each chunk the
		 * mixer made (its frames and the master's eight speakers): the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 15> Stream = {
			"cd6589167699c67f", "b1f2f8d3c96deca7", "8ec870b8c3dbd2f7", "377174d07309e504",
			"a39f8fa81e0ee52a", "38a475b782e0ec9b", "b20371200b645523", "906c8b1cc334f2ca",
			"42d31686094a78db", "ed1b37b73bdd6575", "e027e0874e89341a", "2bf021586d2d4aed",
			"a0761cdc5e71ec7b", "d737b698a5705369", "3f25683eb53fc5dc",
		};
	}
}

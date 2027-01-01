#pragma once

#include "Foundation/Types.h"

namespace Psypher::Tests
{
	/**
	 * Waves of the game's sound banks played from their first sample, as the sound library's player starts a sound: a
	 * bank, the wave's id in its archive, whether it is streamed, the blocks fed (0: all), and the digest of every decode
	 * step's sample count and samples. The digests are the original's, made by the oracle running the game's own decoder.
	 */
	struct FHcaCase
	{
		const char* Bank;
		uint16 Wave;
		bool bStreamed;
		uint32 Blocks;
		const char* Digest;
	};

	inline constexpr FHcaCase HcaCases[] = {
		{"all_or", 396, false, 0, "f17ef922efb7dde0"},
		{"all_or", 232, false, 0, "49f7a116c95292f6"},
		{"all_or", 235, false, 8, "3a251677b72d3110"},
		{"all_re", 809, false, 14, "4bb181ff4e7ea7f3"},
		{"all_or", 899, false, 0, "954f15465730b9a2"},
		{"all_or", 659, false, 6, "7792d56cecd00839"},
		{"all_or", 912, false, 6, "55794e51437504b2"},
		{"all_re", 385, false, 6, "f9f2310b62da7f75"},
		{"all_re", 828, false, 6, "5415d4cbca12ff91"},
		{"all_or", 397, false, 4, "05f30d85cfba4cee"},
		{"bgm", 28, true, 4, "c7ca45b07aa3d277"},
	};
}

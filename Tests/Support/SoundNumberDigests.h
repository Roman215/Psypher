#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** The game's sound numbers looked up over each set of the core's test: the original's, made by the oracle on both
	 * programs. */
	namespace SoundNumberDigests
	{
		/** The same on both programs: Refined's cues of numbers, the special cues, the player's step sounds, the voices'
		 * cues, the rounds' music and snapshots, Classic's cues of records. */
		inline constexpr std::string_view Refined = "959440694d7cdb63";
		inline constexpr std::string_view Special = "2d101e185333ab7f";
		inline constexpr std::string_view Step = "ffe521ed455a590b";
		inline constexpr std::string_view Voice = "fd496e6cff9e2f06";
		inline constexpr std::string_view Stage = "6ef2a91810030086";
		inline constexpr std::string_view Classic = "74fb8d5761cf7093";

		/** Each build's own, the PS3's first: Classic's alternative sounds (each build's rand), its distance curve and the
		 * framework's eased progress (the PS3 fuses a multiply-add). */
		inline constexpr std::array<std::string_view, 2> Alternative = {"bc1add7d2005e302", "bc9e28a00a1d2dbe"};
		inline constexpr std::array<std::string_view, 2> Distance = {"fa9caed6cbb05b1f", "1787c813c80a41d1"};
		inline constexpr std::array<std::string_view, 2> Eased = {"190a247a8ada1d8b", "7ed04c7a8dc04015"};
	}
}

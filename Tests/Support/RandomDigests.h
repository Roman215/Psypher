#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/**
	 * The game's random generators, as the originals digest each case of the core's test: the numbers a case draws after
	 * those it skips. The Mersenne Twisters' are the same on both builds' oracles.
	 */
	namespace RandomDigests
	{
		/** The PS3 build's C library: the original's, made by the oracle, one digest a case. */
		inline constexpr std::array<std::string_view, 16> LibraryPs3 = {
			"538f200dcc7a9150", "c99e9719a536940e", "18a8c840de685747", "77602c37cba46ecb",
			"c8ee2bd599246164", "0f1cb0750ced5279", "04de8dddff218029", "646f4cdaebeaaeff",
			"13444563e88d4688", "d37fbab71a36e01a", "a6ad93fad682a4b9", "fd0aa06a84b0cd5a",
			"794a36ad79e1fc59", "b5d8e6f17d86227c", "bc40886b771b8783", "1f12b70f166f7747",
		};

		/** The PS4 build's C library: the original's, made by the oracle, one digest a case. */
		inline constexpr std::array<std::string_view, 16> LibraryPs4 = {
			"33d96a255a52e9ea", "487afe7c9b98e84c", "05cb9695bec6c7a9", "4205dd2c7fec4c8b",
			"69eebf2dd3224593", "c1d339cc74ec42db", "78ca90c5065ccd9a", "db4c46926d8717e6",
			"9090a679423a242d", "5d264e1b34c874ef", "790a7ec5b209f23d", "2f88af3e5ee16b53",
			"dd4a15062feb8ef3", "d0b23f51ef23da82", "a1d2abce64b89f0b", "4c99d6242d4e8989",
		};

		/** The framework's Mersenne Twister, never seeded: the original's, made by the oracle, one digest a case. */
		inline constexpr std::array<std::string_view, 16> FrameworkTwister = {
			"f5978ccc0428f605", "fc3e152dd56a727d", "c222a1ce50b46fbb", "5266dd7832a19f5a",
			"ef129095de3817d1", "1e6654b58872ae42", "069b67b5dbad6572", "3b39e0153603590a",
			"38607360b4edf0ef", "70161defb1453224", "f6d172f4e370bf94", "215bf7a310974424",
			"feebbbd7bed15635", "6084c7fb44be3598", "e101f19fb810346a", "5779ce99be5210b4",
		};

		/** The Classic mode's Mersenne Twister, seeded by the game: the original's, made by the oracle, one a case. */
		inline constexpr std::array<std::string_view, 16> ClassicTwister = {
			"430c21249cf603d3", "49b921f896aca9aa", "cfd19c67d031b1c5", "2fbd46249189dadf",
			"a982bc59c1d31ae8", "10d28bc2314765df", "4adba5347c204987", "3080206dc33c4b18",
			"de3f70b4fc154e25", "af97dad9ece4a419", "04a04c3245513d8d", "16671431a2a66031",
			"dd46faeecfb20c93", "97aaa0a6db5996a3", "67b24dec68c99e1b", "44a7833a305fb29f",
		};
	}
}

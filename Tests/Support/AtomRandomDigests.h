#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** CRI's sound library's random generator, as the original digests each case of the core's test. */
	namespace AtomRandomDigests
	{
		/** A generator as the library makes it, then its numbers: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Made = {
			"dca4b062e7880eb1", "6cd41d5f35927573", "2e9ebc0297e87b9f", "99834724adb49d63",
			"064aae9981f98e01", "ba6e324b671c5f03", "9f480ac33f579e98", "7226376327bf851c",
			"66adb912439f2a54", "db016f98edb5df08", "b255830d1e6fc708", "ff66b4292f89f2ea",
			"896932958f42696f", "13d6cadc64e9cd1d", "f9faeaee85316a90", "751d7a5b5cede1bf",
		};

		/** A generator seeded, its four words, then its numbers: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Seeded = {
			"847f394dcdeb20d3", "96119b6807cdc7fb", "9e7db9241e4aebf1", "87e71c3c13b346e6",
			"b630de51a868e1f1", "f9898b09de60f201", "b3cb6e37d85a264d", "b7ec3d4a89772d8d",
			"3aaa70e9505c607e", "dcf6e1c402f12a97", "91af38d475d2dc48", "2a94d920ffe5172a",
			"486727e68545c79f", "f623f7f63683fa9c", "487c5e57d1df812f", "d08f2f0c0cf57447",
		};

		/** Draws between limits, then the generator's words: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Draw = {
			"71954fd7d41afb21", "9cc44083b8772871", "5eae1e42e675cb8e", "3d5584a19236baa2",
			"601ccfeca595856d", "1ef11aa9eb3904e0", "b597887f3c872a94", "39adc7aeb1340436",
			"0a1b6315f1b4db19", "40dd40c9068d9186", "d813d04f62ba345a", "3553efd5d3e5ffba",
			"2363cd10a04a94c5", "785547cde57d4fe6", "ff23b344125c48e3", "96570b1fc2c29148",
		};

		/** Parameters' random values, then the generator's words: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Randomize = {
			"96514cd4a955843e", "4d3851fb4d0aea67", "58c644375f6cdceb", "2bede9665949bf4f",
			"587db1d3e7134e5d", "5d7db4f2ae4bf983", "f59736c0268c460a", "986f4664b776b3dd",
			"272a7054e55fcbe8", "5db993e100ea1f06", "ef39d1a2227bfa83", "1178b86dd001248f",
			"9a2d3cffb8b0191b", "aa5619d0c19de3ec", "0e33bd3496ea0d3c", "33d2dd2ba99a8ed3",
		};
	}
}

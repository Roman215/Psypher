#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/**
	 * The sprites, as the originals digest each case of the core's test (`SpriteCases.h`): the original's, made by the
	 * oracle, one digest a case.
	 */
	namespace SpriteDigests
	{
		/** The clock's integer state and events after the animation is set and after each step: the same on both builds. */
		inline constexpr std::array<std::string_view, 24> Clock = {
			"51867f3f14bf69b2", "ddf2cdd1c9bf53e9", "9cabf3464815066f", "2c7d9f0d3dfefadb",
			"5f3bc4bdfbc19491", "4798502b7f406eae", "ccf0f9252ab4d484", "402bffa68992b336",
			"0bd81321fb33503f", "755194eda9ce7281", "39d63c9eb7b9cad4", "49175e4f92ce9f09",
			"c57c35f75428efc8", "3f04131045087032", "3fc5ee1c2be04b3d", "f8e55056d941f1f9",
			"ebc0a48fdd23261d", "110e202774686117", "8b3515de5200c2cf", "fbe71839427c17d9",
			"0467d6daea435965", "60fb795e9cfbab1e", "7f2c7944c0b73912", "b1f0daf2b0858e5c",
		};

		/** The timers, each track's pose and the collision boxes after each step drawn and stepped: the PS4 build's. */
		inline constexpr std::array<std::string_view, 24> Pose = {
			"77b977194ddf5c91", "781385d379359d6e", "a193462097dde280", "549e8ffe148514b3",
			"297e992aa5e585bd", "343bf7dc535a2cb6", "26195a4e1ed6ddcb", "38b1e04b0ac5c03d",
			"9b3b8adc84495f67", "df1923f3cacba7a3", "fbe2dcf72b81d69c", "38d6221ed8a4e03b",
			"0d56e3bb917505c5", "667355d734ac521c", "df8805d4654b8c0a", "d77ebb25c8471fdd",
			"cce5111963891828", "a37d50d593e206da", "bb20f782ab94dda7", "d6b7180a9535905d",
			"d789f49d019d0ec6", "473ee56d241826e8", "4424e44c8d7c0f7c", "bd8ba46818481067",
		};

		/** The cosine and sine of each case's angles, as a keyframe's rotation makes them: the PS4 build's. */
		inline constexpr std::array<std::string_view, 4> Sine = {
			"e61e2445a83c18da", "03e3c63984f76ad0", "937716c531414619", "85b282f8dbb89c3c",
		};
	}
}

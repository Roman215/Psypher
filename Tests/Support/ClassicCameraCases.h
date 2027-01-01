#pragma once

#include "Foundation/Types.h"

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/**
	 * A fight of Classic's as its camera sees it: the foes by their kinds, their variant, her script, how far off they stand, their levels
	 * of life and strength, what comes to ail whom, the play area's number, whether she is at home and whether the doors stand open, whether
	 * the first foe is the stage's boss, the digest of the original's own run of it, and who is played (no name: Gwendolyn).
	 */
	struct FClassicCameraCase
	{
		std::string_view Name;
		std::array<uint16, 3> Kinds;
		int32 Variant;
		std::string_view Script;
		float Apart;
		std::array<int32, 2> Levels;
		std::string_view Ails;
		int32 Area;
		bool bAtHome;
		bool bDoorsOpen;
		bool bBoss;
		std::string_view Digest;
		std::string_view Who;
	};

	inline constexpr std::array ClassicCameraCases = {
		FClassicCameraCase{"one foe near", {0x1E, 0, 0}, 0, "600", 200.0f, {0, 0}, "", 1, false, false, false, "be3122e79e24358f", ""},
		FClassicCameraCase{"one foe behind her", {0x1E, 0, 0}, 0, "600", -600.0f, {0, 0}, "", 1, false, false, false, "12498b2b386d997c", ""},
		FClassicCameraCase{"one foe far off", {0x1E, 0, 0}, 0, "300 200:L 200", 1200.0f, {0, 0}, "", 1, false, false, false, "1f1cb110bd28f175", ""},
		FClassicCameraCase{"she runs from it and leaps", {0x1E, 0, 0}, 0, "20 100:R 3:X 60 100:R 5:R+X 80:R 60:L 200", -300.0f, {20, 0}, "", 1, false, false, false, "72b483f6aa3257ba", ""},
		FClassicCameraCase{"a boss's arena shows her smaller", {0x1E, 0, 0}, 0, "300 200:L 200", 1200.0f, {0, 0}, "", 10, false, false, false, "a6e656d4b4e12b50", ""},
		FClassicCameraCase{"foes on both sides", {0x1E, 0x1E, 0}, 0, "40 90:R 400", 40.0f, {20, 0}, "", 10, false, false, false, "0973c9aab0c82a25", ""},
		FClassicCameraCase{"a boss counts for ten", {0x1E, 0x4B, 0}, 1, "40 90:R 400", 40.0f, {20, 0}, "", 10, false, false, true, "4514fc96bec3758f", ""},
		FClassicCameraCase{"left to chance", {0x1E, 0x44, 0}, 0, "#3:900", 200.0f, {20, 0}, "", 11, false, false, false, "1d1f6fe667a1c353", ""},
		FClassicCameraCase{"left to chance, strong", {0x4B, 0x1E, 0}, 1, "#5:900", -200.0f, {20, 50}, "", 13, false, false, false, "308168b01b7eef2f", ""},
		FClassicCameraCase{"Mercedes sees farther ahead", {0x1E, 0, 0}, 0, "#7:600", 400.0f, {20, 0}, "", 1, false, false, false, "fd0ac08db7e9e244", "mercedes"},
		FClassicCameraCase{"an area always as large", {0x1E, 0, 0}, 0, "300", 900.0f, {0, 0}, "", 40, false, false, false, "f17d5b92e427d2bb", ""},
		FClassicCameraCase{"the area that quakes", {0x1E, 0, 0}, 0, "20 60:L 1000", 900.0f, {90, 0}, "", 18, false, false, false, "c7124a26ca11f8d5", ""},
		FClassicCameraCase{"at home nobody is looked to", {0x1E, 0, 0}, 0, "60 60:L 30 60:R 100", 300.0f, {20, 0}, "", 1, true, false, false, "439f06f38caf0c65", ""},
		FClassicCameraCase{"the doors stand open", {0x1E, 0, 0}, 0, "60 60:L 30 60:R 100", 300.0f, {20, 0}, "", 1, false, true, false, "be2368094a86e9c6", ""},
	};
}

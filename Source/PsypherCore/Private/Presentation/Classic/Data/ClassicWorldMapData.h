#pragma once

// Written from the game's programs; held to them by the project's tools. Do not edit.

#include "Foundation/Types.h"

#include <array>
#include <string_view>

namespace Psypher::ClassicWorldMapData
{
	/** A place of the map: the points of its drawing the view looks at and its mark stands on, the places up, down, left and right of
	 * it, and how much further the view may go on either side, above and below as it is near. */
	struct FPlace
	{
		uint8 Looks, Stands;
		std::array<uint8, 4> Around;
		std::array<float, 2> Across, Down;
	};
	inline constexpr std::array<FPlace, 8> Places{{
		{0, 1, {0, 1, 0, 2}, {0x1.4p+4f, 0x1.ep+3f}, {0x1.4p+5f, 0x1.9p+5f}},
		{2, 3, {0, 3, 1, 3}, {0x1.4p+4f, 0x1.ep+3f}, {0x1.4p+5f, 0x1.9p+5f}},
		{4, 5, {2, 3, 0, 5}, {0x1.4p+4f, 0x1.ep+3f}, {0x1.4p+5f, 0x1.9p+5f}},
		{6, 7, {2, 6, 1, 6}, {0x1.9p+6f, 0x1.9p+6f}, {0x1.ep+5f, 0x1.68p+6f}},
		{8, 9, {5, 7, 6, 7}, {0x1.4p+4f, 0x1.ep+3f}, {0x1.4p+5f, 0x1.9p+5f}},
		{10, 11, {5, 4, 2, 5}, {0x1.4p+4f, 0x1.ep+3f}, {0x1.ep+5f, 0x1.18p+6f}},
		{12, 13, {4, 6, 3, 7}, {0x1.9p+6f, 0x1.68p+6f}, {0x1.4p+5f, 0x1.9p+5f}},
		{14, 15, {4, 7, 6, 7}, {0x1.4p+4f, 0x1.ep+3f}, {0x1.4p+5f, 0x1.9p+5f}},
	}};

	/** A chapter's map: the names of the places among the messages, the scripts they are gone to by (empty: they are not), the one the
	 * story goes on at, and whether a line tells of them. */
	struct FChapter
	{
		std::array<uint8, 8> Names;
		std::array<std::string_view, 8> Scripts;
		uint8 Goal;
		bool bTold;
	};
	inline constexpr std::size_t ChaptersOfBook = 7;
	inline constexpr std::array<FChapter, 35> Chapters{{
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "", "", "A1_2.SSB", "", "", "", ""}, 3, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "", "", "", "", "A2_2.SSB", "", ""}, 5, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "A3_2.SSB", "", "", "", "AR2_3A.SSB", "", ""}, 1, true},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "AR3_3A.SSB", "A4_2.SSB", "", "", "AR2_3B.SSB", "", ""}, 2, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "AR3_3A.SSB", "", "", "", "AR2_3B.SSB", "", "A5_2.SSB"}, 7, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "AR3_3A.SSB", "", "", "", "AR2_3B.SSB", "A6_2.SSB", "AR5_3A.SSB"}, 6, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"A7_2.SSB", "AR3_3A.SSB", "", "", "", "AR2_3B.SSB", "AR6_3A.SSB", "AR5_3A.SSB"}, 0, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"B1_2.SSB", "", "", "", "", "", "", ""}, 0, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "", "B2_2.SSB", "", "", "", "", ""}, 2, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "", "", "", "", "B3_2.SSB", "", ""}, 5, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"BR1_3A.SSB", "B4_2.SSB", "", "", "", "BR3_3A.SSB", "", ""}, 1, true},
		{{12, 13, 14, 20, 16, 17, 18, 19}, {"BR1_3A.SSB", "BR4_3A.SSB", "", "B5_2.SSB", "", "BR3_3A.SSB", "", ""}, 3, false},
		{{12, 13, 14, 20, 16, 17, 18, 19}, {"BR1_3A.SSB", "BR4_3A.SSB", "", "", "", "BR3_3A.SSB", "", "B6_2.SSB"}, 7, false},
		{{12, 13, 14, 20, 16, 17, 18, 19}, {"BR1_3A.SSB", "BR4_3A.SSB", "", "", "B7_2.SSB", "BR3_3A.SSB", "", "BR6_3A.SSB"}, 4, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "", "", "", "", "C1_2.SSB", "", ""}, 5, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "", "", "", "", "CR1_3A.SSB", "C2_2.SSB", ""}, 6, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "C3_2.SSB", "", "", "", "CR1_3A.SSB", "", ""}, 1, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "CR3_3A.SSB", "", "", "C4_2.SSB", "CR1_3B.SSB", "", ""}, 4, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"C5_2.SSB", "CR3_3A.SSB", "", "", "CR4_3A.SSB", "CR1_3A.SSB", "", ""}, 0, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"CR5_3A.SSB", "CR3_3A.SSB", "", "", "CR4_3A.SSB", "CR1_3A.SSB", "", "C6_2.SSB"}, 7, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"CR5_3A.SSB", "CR3_3A.SSB", "", "C7_2.SSB", "CR4_3A.SSB", "CR1_3A.SSB", "", "CR6_3A.SSB"}, 3, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "", "D1_2.SSB", "", "", "", "", ""}, 2, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "", "", "D2_2.SSB", "", "", "", ""}, 3, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "", "", "", "", "D3_2.SSB", "", ""}, 5, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"D4_2.SSB", "", "", "", "", "", "", ""}, 0, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "D5_2.SSB", "", "", "", "DR3_3A.SSB", "", ""}, 1, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "DR5_3A.SSB", "", "", "D6_2.SSB", "DR3_3B.SSB", "", ""}, 4, false},
		{{12, 13, 14, 15, 16, 17, 18, 19}, {"", "DR5_3A.SSB", "", "", "DR6_3A.SSB", "DR3_3C.SSB", "", "D7_2.SSB"}, 7, false},
		{{12, 13, 14, 20, 16, 17, 18, 19}, {"E1_2.SSB", "", "", "", "", "", "", ""}, 0, false},
		{{12, 13, 14, 20, 16, 17, 18, 19}, {"ER1_3A.SSB", "", "", "", "", "", "E2_2.SSB", ""}, 6, false},
		{{12, 13, 14, 20, 16, 17, 18, 19}, {"ER1_3A.SSB", "", "", "E3_2.SSB", "", "", "ER2_3A.SSB", ""}, 3, false},
		{{12, 13, 14, 20, 16, 17, 18, 19}, {"ER1_3A.SSB", "E4_2.SSB", "", "", "", "", "ER2_3A.SSB", ""}, 1, false},
		{{12, 13, 14, 20, 16, 17, 18, 19}, {"", "", "", "", "", "E5_2.SSB", "", ""}, 5, false},
		{{12, 13, 14, 20, 16, 17, 18, 19}, {"ER1_3A.SSB", "ER4_3A.SSB", "", "", "E6_2.SSB", "ER5_3A.SSB", "ER2_3A.SSB", ""}, 4, false},
		{{12, 13, 14, 20, 16, 17, 18, 19}, {"ER1_3A.SSB", "ER4_3A.SSB", "E7_2.SSB", "", "ER6_3A.SSB", "ER5_3A.SSB", "ER2_3A.SSB", ""}, 2, false},
	}};
}

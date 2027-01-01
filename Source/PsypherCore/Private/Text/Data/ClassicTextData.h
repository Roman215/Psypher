#pragma once

// Written from the game's programs; held to them by the project's tools. Do not edit.

#include "Text/Data/TableDataTypes.h"

#include <array>
#include <span>

namespace Psypher::GameTableData
{
	/** The Classic lettering's colours @c(n) chooses, red, green, blue and alpha; both releases' programs hold the same. */
	inline constexpr uint8 ClassicPalette[][4] = {
		{255, 255, 255, 255}, {140, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 96, 255}, {255, 255, 255, 255},
		{255, 255, 255, 255}, {255, 255, 255, 255}, {255, 255, 255, 255}, {255, 255, 255, 255}, {255, 255, 255, 255},
	};

	/** The letter sizes @s(n) chooses, in elevenths of the font's; the same in both. */
	inline constexpr uint8 ClassicLetterSizes[] = {5, 8, 11, 13, 14, 17, 19, 22, 33, 44};

	/** The tempos @M(n) chooses: the steps between letters' starts, then each letter's fade; the same in both. */
	inline constexpr uint8 ClassicTempos[][2] = {{0, 6}, {1, 12}, {1, 18}, {8, 18}, {12, 20}, {18, 24}};

	/** A popping letter's steps, each its move across and up and how long it lasts; the same in both. */
	inline constexpr FClassicPopStep ClassicPop[] = {{0, 0, 1}, {1, 1, 1}, {-2, -2, 2}, {-2, 0, 2}, {0, -2, 3}, {0, 0, 2}};

	inline constexpr FClassicIconEntry PlayStation3ClassicIcons[] = {
		{5, 24}, {11, 24}, {8, 24}, {2, 24}, {26, 24}, {123, 24}, {23, 24}, {120, 24}, {14, 37}, {17, 37}, {38, 30},
		{35, 30}, {29, 30}, {32, 30}, {41, 30}, {44, 30}, {112, 30}, {53, 30}, {56, 30}, {47, 30}, {50, 30}, {59, 30},
		{62, 30}, {65, 30}, {74, 30}, {77, 30}, {68, 30}, {71, 30}, {80, 30}, {83, 30}, {86, 30}, {95, 30}, {98, 30},
		{89, 30}, {92, 30}, {101, 30}, {104, 30}, {107, 30}, {1266, 24}, {109, 24}, {118, 24}, {117, 24}, {115, 24},
		{116, 24}, {1267, 20},
	};

	inline constexpr FClassicIconEntry PlayStation4ClassicIcons[] = {
		{6, 24}, {12, 24}, {9, 24}, {3, 24}, {27, 24}, {124, 24}, {24, 24}, {121, 24}, {15, 37}, {18, 42}, {39, 30},
		{36, 30}, {30, 30}, {33, 30}, {42, 30}, {45, 30}, {113, 30}, {54, 30}, {57, 30}, {48, 30}, {51, 30}, {60, 30},
		{63, 30}, {66, 30}, {75, 30}, {78, 30}, {69, 30}, {72, 30}, {81, 30}, {84, 30}, {87, 30}, {96, 30}, {99, 30},
		{90, 30}, {93, 30}, {102, 30}, {105, 30}, {108, 30}, {1485, 24}, {109, 24}, {118, 24}, {117, 24}, {115, 24},
		{116, 24}, {1486, 20},
	};

	/** Each release's inline icons, in the order of its id: each its animation in the release's own interface
	 * sprite and its width. */
	inline constexpr std::array<std::span<const FClassicIconEntry>, 2> ClassicIcons = {
		PlayStation3ClassicIcons,
		PlayStation4ClassicIcons,
	};
}

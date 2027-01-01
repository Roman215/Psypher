#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/**
	 * The views, as the original digests each case of the core's test (`ViewDrawCases.h`): what the PS4 build's
	 * views make of their matrices, layers and scissors, made by the oracle, one digest a case.
	 */
	namespace ViewDrawDigests
	{
		inline constexpr std::array<std::string_view, 40> View = {
			"2d49402d8838d0ce", "8756cfbc514ef8ef", "90abeb4d6a1c25ab", "1bf8a94cc380bf4f",
			"9144222da942a4c3", "243ab2559d8b842a", "67c9d11563a2c718", "c1c1729fee20f05e",
			"cbc9423df92a0874", "ad95d80d01b629b2", "6b570a4267665e4a", "6e2ba791da6f0041",
			"9f494a0e3758746d", "f846e9de9441c070", "eb9d9b5df8a71c56", "d2e3262f10fef461",
			"b3f2cf9f0103b695", "bae5ed8c062ab899", "bae8abcd43b14887", "6ea06a825be8d70f",
			"4a14158921ba216c", "4eb8af690d63adf6", "7ea85714a1acbb07", "b28fe6b5ae1c3485",
			"37553bb53f874cb3", "f2a0c7837f0ebd30", "aa442884805876c8", "73a9d081809350ff",
			"8e4716bca910bdbb", "fdb21829b8db3426", "4a378872cc9616ab", "49e30b627c84dc30",
			"9272f9f3792623ab", "54233129bddd78cf", "f871a0c3ab24dd1d", "a07ed9d3952fcb41",
			"616e09145846c4ab", "1bc596136db1cde4", "5f6dddfb0f338870", "ae2f6e022a685ada",
		};
	}
}

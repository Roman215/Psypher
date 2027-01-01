#pragma once

#include "Formats/SpriteAnimation.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

namespace Psypher
{
	/**
	 * The staff roll's six letter sets, each an animation of the roll's sprite showing one letter a step from the space
	 * (0x20) on, and how far each letter advances the line: the right edge of the letter as posed. A letter the set
	 * does not draw advances by -100000, as in the original, which no line of the game's meets.
	 */
	struct FStaffRollFonts
	{
		static constexpr std::size_t Count = 6;
		std::array<std::array<float, 256>, Count> Advances{};
	};

	/** Measures the six letter sets from the staff roll's sprite (its first six animations). */
	PSYPHERCORE_API TResult<FStaffRollFonts> MeasureStaffRollFonts(const FSpriteAnimationSet& Set);

	/** One byte of a staff roll's line drawn as a letter of a set, where its line puts it. */
	struct FStaffRollLetter
	{
		float X = 0.0f;
		float Scale = 1.0f;
		/** The byte, sign-extended: past 0x7F it is below zero, and neither advances nor is drawn. */
		int32 Character = 0;
		uint32 Font = 0;
	};

	/** A line of the staff roll laid out: its letters, where it is centred, and what it brings in as it scrolls in. */
	struct FStaffRollLine
	{
		/** Where across the line is centred: at its `@C`, else half its width. */
		float Centre = 0.0f;
		/** `@A`: the roll's picture animation it starts, the n-th after the letter sets' and decorations' (-1 none). */
		int32 Picture = -1;
		/** `@I`: the decoration shown with it, the n-th after the letter sets (-1 none). */
		int32 Decoration = -1;
		/** `@f`: it brings up the ending's picture and starts the roll's last wait. */
		bool bEnding = false;
		std::vector<FStaffRollLetter> Letters;
	};

	/**
	 * Lays out a line of the staff roll as the game does. Its codes: `@A`n, `@I`n as above; `@C`, the centre at the
	 * width so far; `@F`n, the letter set of the letters that follow (0 without a number); `@S`n, their scale in
	 * hundredths (1 without a number or at 0); `@f`. An `@` before any other byte drops both. Every other byte is a
	 * letter. Refused when a code's number runs past the fifteen digits the game gathers it into.
	 */
	PSYPHERCORE_API TResult<FStaffRollLine> LayOutStaffRollLine(std::string_view Line, const FStaffRollFonts& Fonts);
}

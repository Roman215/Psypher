#pragma once

#include <array>
#include <vector>

namespace Psypher::Presentation
{
	/** A letter of the buttons' pictures as a pen draws it: each stroke from point to point, from its top left, a capital 1
	 * high. */
	struct FButtonLetter
	{
		std::vector<std::vector<std::array<float, 2>>> Strokes;
		float Width = 0.0f;
	};

	/** Capitals, digits and the keys' signs, with 'u', 'd', 'l' and 'r' the arrows; a question mark for any other. */
	const FButtonLetter& ButtonLetter(char Letter);
}

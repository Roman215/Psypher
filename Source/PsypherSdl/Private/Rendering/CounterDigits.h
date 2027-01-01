#pragma once

#include "Foundation/Types.h"
#include "Presentation/FramePlan.h"

#include <vector>

namespace Psypher::Sdl
{
	/** A number as squares of a picture's pixels: its digits, and their shadow, which is drawn first. */
	struct FCounterDigits
	{
		std::vector<Presentation::FPixelBox> Shadow, Lit;
	};

	/** The number in the upper right corner of a picture, as large as that asks for (below nothing: none). */
	FCounterDigits CounterDigits(int32 Number, int32 Width, int32 Height);
}

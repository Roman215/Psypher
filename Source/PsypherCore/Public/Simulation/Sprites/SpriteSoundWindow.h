#pragma once

#include "Foundation/Types.h"

namespace Psypher::Simulation
{
	struct FSprite;

	/** A half-open interval of authored cue steps for one sequence. Empty when no cue can fire. */
	struct FSpriteSoundWindow
	{
		int64 First = 0, End = 0;
		bool Contains(uint16 Step) const { return First <= Step && Step < End; }
	};

	PSYPHERCORE_API FSpriteSoundWindow SpriteSoundWindow(const FSprite& Sprite, uint8 Sequence, float PreviousTime);
}

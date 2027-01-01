#pragma once

#include "Simulation/Sprites/Sprite.h"

#include <array>
#include <optional>

namespace Psypher
{
	/** A colour a body flashes with: red, green, blue, and how strongly (0-255). */
	using FFlashColour = std::array<uint8, 4>;

	namespace FlashColour
	{
		inline constexpr FFlashColour Struck{0xFF, 0x00, 0x00, 0x80}, StruckByMercedes{0xFF, 0x80, 0x80, 0x80},
			Armoured{0x00, 0xFF, 0xFF, 0x80}, Guarded{0x00, 0x00, 0xFF, 0x80}, Healed{0x00, 0xFF, 0x00, 0x80},
			Countering{0xFF, 0xFF, 0xFF, 0xFF}, Unseen{0x20, 0x20, 0x20, 0xFF};
	}

	/**
	 * The colours a body flashes with as it is struck, guards, is healed or ails, and what they make of its sprites as
	 * they are drawn: a shade laid over each, or (the bodies of some kinds) their own colour changed.
	 */
	class FBodyFlashes
	{
	public:
		struct FFlash
		{
			int32 Frames = 0, Length = 0;
			FFlashColour Colour{};
			/** It changes the sprites' own colour instead of being laid over them. */
			bool bTints = false;

			void Begin(int32 InFrames, const FFlashColour& InColour)
			{
				Frames = Length = InFrames;
				Colour = InColour;
			}
		};
		/** A colour laid over a sprite, and how far it covers the sprite's own (0-255). */
		struct FShade
		{
			uint8 Cover = 0;
			FFlashColour Colour{};
		};

		/** A flash that fades out over its frames, and one that is on and off by twos, which the first covers. */
		FFlash Fading, Blinking;
		/** A flash of one frame, on the body's own sprite alone. */
		std::optional<FFlashColour> Moment;

		/** A frame gone by; while the stage's objects are held, for the fading one alone. */
		PSYPHERCORE_API void CountDown(bool bHeld);
		/** The shade for one of the body's sprites this frame, whose own colour a tint changes or gives back. */
		PSYPHERCORE_API FShade ShadeOf(FSpriteColour& Own, bool bBodysOwn);
	};
}

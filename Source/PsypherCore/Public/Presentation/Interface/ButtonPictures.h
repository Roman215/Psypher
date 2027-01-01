#pragma once

#include "Formats/SpriteAnimation.h"
#include "Formats/Texture.h"
#include "Input/ButtonStyle.h"
#include "Input/KeyBindings.h"
#include "Input/PadButtons.h"

#include <array>

namespace Psypher::Presentation
{
	/** The numbers the game's texts name the pad's parts by: its buttons, then each stick and the directional pad up, down,
	 * left and right (the right stick left, right, up and down), up with down, left with right, and every way. */
	namespace ButtonNumber
	{
		inline constexpr int32 Circle = 0, Cross = 1, Triangle = 2, Square = 3, L1 = 4, R1 = 5, L2 = 6, R2 = 7, LeftStick = 8,
			RightStick = 15, Options = 22, TouchPad = 23, Pad = 24;
		inline constexpr int32 UpAndDown = 4, LeftAndRight = 5, EveryWay = 6;
		/** The sticks' own buttons, past all the texts name: the game has no pictures of them. */
		inline constexpr int32 L3 = 43, R3 = 44, Count = 45;
		constexpr int32 Of(EPadButton Button)
		{
			constexpr std::array<int32, FPadButtons::Count> Numbers{Pad, Pad + 1, Pad + 2, Pad + 3, Triangle, Circle, Cross, Square, Options, TouchPad,
				L1, R1, L3, R3, L2, R2};
			return Numbers[static_cast<std::size_t>(Button)];
		}
	}

	/**
	 * Pictures of buttons of the port's own drawing, in the manner of the game's: an animation each, which moves as the game's
	 * own do, and the page they lie on.
	 */
	struct FButtonPictures
	{
		FSpriteAnimationSet Sprites;
		FTexture Page;
		/** The animation of each of the game's numbers; -1 for one the game's own picture is right for. */
		std::array<int16, ButtonNumber::Count> ByNumber;
		/** The keyboard's alone: each control's keys (-1: it has none there). */
		std::array<std::array<int16, FKeyBindings::Each>, PadControl::Count> ByControl;
	};

	/** The buttons of a family of pads that are not among the game's own pictures, moving as one animation of its sheet. */
	PSYPHERCORE_API FButtonPictures DrawPadButtons(EButtonStyle Style, const FSpriteAnimationSet& Game, int32 MovesAs);
	/** The keys the pad's controls are given to. */
	PSYPHERCORE_API FButtonPictures DrawKeys(const FKeyBindings& Bindings, const FSpriteAnimationSet& Game, int32 MovesAs);
}

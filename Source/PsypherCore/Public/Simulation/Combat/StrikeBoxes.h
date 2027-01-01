#pragma once

#include "Foundation/Types.h"

#include <array>
#include <span>

namespace Psypher
{
	namespace Simulation { struct FSprite; }

	/** An axis-aligned box (x0, y0, x1, y1), empty as (100000, 100000, -100000, -100000), and its depth word. */
	struct FStrikeBox
	{
		float X0 = 100000.0f, Y0 = 100000.0f, X1 = -100000.0f, Y1 = -100000.0f;
		float Depth = 0.0f;

		bool Empty() const { return X0 == 100000.0f && X1 == -100000.0f && Y0 == 100000.0f && Y1 == -100000.0f; }
		/** Placed at a position (an empty box stays empty). */
		PSYPHERCORE_API FStrikeBox At(float X, float Y) const;
		/** The overlap of two boxes, or none. */
		PSYPHERCORE_API static bool Overlap(const FStrikeBox& A, const FStrikeBox& B, FStrikeBox& Result);
		/** A box of a size about a centre. */
		PSYPHERCORE_API static FStrikeBox Centred(float X, float Y, float Width, float Height);
	};

	/** The kinds of box an object's sprites carry, by the box records' kind word. */
	namespace StrikeKind
	{
		/** Attack (kind word 1), body (2), a light that breaks shields (7); the fourth kind is left alone; the fifth is
		 * all of them. */
		constexpr std::size_t Attack = 0, Body = 1, Light = 2, Fourth = 3, Bounds = 4;
	}

	/** An object's boxes by kind, relative to its position. */
	struct FStrikeBoxes
	{
		std::array<FStrikeBox, 5> Kinds;

		/**
		 * The union of the sprites' boxes of each kind (their corners placed by each track's matrix, relative to where
		 * each sprite is drawn: its placement without its translation), and of everything into the bounds; the sprites'
		 * own extent joins the bounds.
		 */
		PSYPHERCORE_API static FStrikeBoxes Measure(std::span<const Simulation::FSprite* const> Sprites);
	};

	/** Whether a sprite's last pose holds a box of a kind word. */
	PSYPHERCORE_API bool SpriteHasBox(const Simulation::FSprite& Sprite, uint32 Kind);
	/** How many boxes of a kind word the sprite's pose places. */
	PSYPHERCORE_API uint32 SpriteBoxCount(const Simulation::FSprite& Sprite, uint32 Kind);

	/**
	 * Whether some box of one kind word of one sprite overlaps some box of another kind word of another, each a
	 * convex polygon of its four corners placed by its track's matrix (the second moved by an offset along x).
	 */
	PSYPHERCORE_API bool SpriteBoxesOverlap(const Simulation::FSprite& A, uint32 KindA, const Simulation::FSprite& B,
		uint32 KindB, float OffsetX);
}

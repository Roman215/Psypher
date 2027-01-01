#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <vector>

namespace Psypher::PlayStation4
{
	/** The PS4 GPU's tile modes, by their index in its table, that the game's pictures use. */
	enum class ETileMode : uint8
	{
		/** Micro tiles of 8 x 8 elements in rows across the pitch: "thin 1D". */
		Thin1d = 13,
	};

	/** A surface's elements, as the GPU lays them out: an element is a pixel, or a 4 x 4 block of a compressed format. */
	struct FTiledSurface
	{
		ETileMode Mode = ETileMode::Thin1d;
		uint32 ElementBytes = 0;
		uint32 Width = 0;
		uint32 Height = 0;
		/** The elements a row is laid out across, at least the width. */
		uint32 Pitch = 0;
	};

	/** The bytes the GPU's layout of the surface takes: its pitch and height padded to whole micro tiles. */
	PSYPHERCORE_API std::size_t TiledSize(const FTiledSurface& Surface);

	/**
	 * Undoes the GPU's layout: the surface's elements in rows from the top left, without the padding. In thin 1D each
	 * micro tile holds 8 x 8 elements, its elements ordered by an index whose bits interleave the element's x and y
	 * within the tile (x0 y0 x1 y1 x2 y2, lowest first) whatever the element's size, and the micro tiles follow one
	 * another across the padded pitch, then down.
	 */
	PSYPHERCORE_API TResult<std::vector<uint8>> Untile(const FTiledSurface& Surface, std::span<const uint8> Tiled);
}

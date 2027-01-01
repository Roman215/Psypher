#pragma once

#include "Formats/Texture.h"

#include <array>
#include <vector>

namespace Psypher
{
	/** Where a picture is opaque throughout, by squares of its pixels. */
	class FPictureOpacity
	{
	public:
		PSYPHERCORE_API explicit FPictureOpacity(const FTexture& Texture);

		/** Whether it is everywhere between these edges, as far around them as a bilinear read takes in too: left, top, right and
		 * bottom, as shares of its size. Beyond its own edges it repeats. */
		PSYPHERCORE_API bool IsOpaque(const std::array<float, 4>& Edges) const;

	private:
		/** The squares from the first to the last of each way. */
		bool AreOpaque(int32 Left, int32 Top, int32 Right, int32 Bottom) const;

		int32 Width = 0, Height = 0, Columns = 0;
		/** For each square, how many across and down from it on are opaque, itself the first: all of so many by so many. */
		std::vector<uint8> Opaque;
	};
}

#include "Platforms/PlayStation4/GpuTiling.h"

#include <algorithm>
#include <array>

namespace Psypher::PlayStation4
{
	namespace
	{
		constexpr uint32 MicroTile = 8;

		constexpr uint32 AlignUp(uint32 Value, uint32 To)
		{
			return (Value + To - 1) / To * To;
		}

		/** An element's place within its micro tile, by its x and y there: the bits interleaved, x's lowest first. */
		constexpr std::array<uint8, MicroTile * MicroTile> ThinOrder = []
		{
			std::array<uint8, MicroTile * MicroTile> Order{};
			for (uint32 Y = 0; Y < MicroTile; ++Y)
			{
				for (uint32 X = 0; X < MicroTile; ++X)
				{
					uint32 Index = 0;
					for (uint32 Bit = 0; Bit < 3; ++Bit)
					{
						Index |= ((X >> Bit) & 1) << (2 * Bit) | ((Y >> Bit) & 1) << (2 * Bit + 1);
					}
					Order[Y * MicroTile + X] = static_cast<uint8>(Index);
				}
			}
			return Order;
		}();
	}

	std::size_t TiledSize(const FTiledSurface& Surface)
	{
		return std::size_t{AlignUp(Surface.Pitch, MicroTile)} * AlignUp(Surface.Height, MicroTile) * Surface.ElementBytes;
	}

	TResult<std::vector<uint8>> Untile(const FTiledSurface& Surface, std::span<const uint8> Tiled)
	{
		if (Surface.Mode != ETileMode::Thin1d || Surface.Pitch < Surface.Width || Surface.ElementBytes == 0)
		{
			return MakeError("tiled surface: not a thin 1D layout this reader knows");
		}
		if (Tiled.size() < TiledSize(Surface))
		{
			return MakeError("tiled surface: shorter than its layout");
		}
		const std::size_t Element = Surface.ElementBytes;
		const std::size_t TileBytes = MicroTile * MicroTile * Element;
		const std::size_t TilesAcross = AlignUp(Surface.Pitch, MicroTile) / MicroTile;
		std::vector<uint8> Rows(std::size_t{Surface.Width} * Surface.Height * Element);
		for (uint32 Y = 0; Y < Surface.Height; ++Y)
		{
			for (uint32 X = 0; X < Surface.Width; ++X)
			{
				const std::size_t Tile = (Y / MicroTile) * TilesAcross + X / MicroTile;
				const std::size_t From = Tile * TileBytes + ThinOrder[(Y % MicroTile) * MicroTile + X % MicroTile] * Element;
				std::copy_n(Tiled.begin() + From, Element, Rows.begin() + (std::size_t{Y} * Surface.Width + X) * Element);
			}
		}
		return Rows;
	}
}

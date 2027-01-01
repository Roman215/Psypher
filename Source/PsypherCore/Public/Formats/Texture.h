#pragma once

#include "Foundation/Types.h"

#include <memory>
#include <string>
#include <vector>

namespace Psypher
{
	/** The formats the game's pictures are stored in, on either console. */
	enum class ETextureFormat : uint8
	{
		/** DXT1: 4 x 4 blocks of colour and a one-bit alpha, 8 bytes a block. */
		Bc1,
		/** DXT3: 4 x 4 blocks of colour and a four-bit alpha, 16 bytes a block. */
		Bc2,
		/** DXT5: 4 x 4 blocks of colour and an interpolated alpha, 16 bytes a block. */
		Bc3,
		/** Uncompressed: red, green, blue and alpha, a byte each. */
		Rgba8,
	};

	/** The pixels an element of the format covers across and down: a block's 4, or a single pixel. */
	constexpr uint32 ElementPixels(ETextureFormat Format)
	{
		return Format == ETextureFormat::Rgba8 ? 1 : 4;
	}

	constexpr uint32 ElementBytes(ETextureFormat Format)
	{
		switch (Format)
		{
		case ETextureFormat::Bc1: return 8;
		case ETextureFormat::Rgba8: return 4;
		default: return 16;
		}
	}

	/** The elements a mipmap level of a texture of this size spans, across or down. */
	constexpr uint32 LevelElements(ETextureFormat Format, uint32 Pixels, uint32 Level)
	{
		const uint32 LevelPixels = Pixels >> Level;
		return ((LevelPixels > 0 ? LevelPixels : 1) + ElementPixels(Format) - 1) / ElementPixels(Format);
	}

	/**
	 * A texture in neutral form, whichever console's form it was read from: its format, its size in pixels, and each
	 * mipmap level's elements (blocks or pixels) in rows from the top left.
	 */
	struct FTexture
	{
		std::string Name;
		ETextureFormat Format = ETextureFormat::Bc1;
		uint32 Width = 0;
		uint32 Height = 0;
		std::vector<std::vector<uint8>> Levels;
		/** A picture of the player's own that is drawn in its place, of whatever size: Width and Height are still the size that all is
		 * laid out by. */
		std::shared_ptr<const FTexture> Instead;
	};
}

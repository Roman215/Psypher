#include "Platforms/PlayStation3/Gtf.h"

#include "Foundation/BigEndian.h"

#include <bit>
#include <optional>

namespace Psypher::PlayStation3
{
	namespace
	{
		constexpr uint32 Version = 0x02010100;
		constexpr std::size_t HeaderSize = 0x30;
		constexpr uint8 LinearFlag = 0x20;
		constexpr uint8 UnnormalizedFlag = 0x40;
		constexpr uint8 TwoDimensions = 2;
		/** Each channel read from its own source: the remap that changes nothing. */
		constexpr uint32 IdentityRemap = 0xAAE4;
		constexpr uint8 A8R8G8B8 = 0x85;

		std::optional<ETextureFormat> FormatOf(uint8 Format)
		{
			switch (Format & ~(LinearFlag | UnnormalizedFlag))
			{
			case 0x86: return ETextureFormat::Bc1;
			case 0x87: return ETextureFormat::Bc2;
			case 0x88: return ETextureFormat::Bc3;
			case A8R8G8B8: return ETextureFormat::Rgba8;
			default: return std::nullopt;
			}
		}

		/**
		 * An uncompressed level as the RSX keeps it swizzled: a texel's index interleaves the bits of its x and y, x's
		 * lowest first, while both have bits left, then the larger dimension's alone. Its texels are stored alpha, red,
		 * green, blue; the level comes back in rows of red, green, blue and alpha.
		 */
		std::vector<uint8> UnswizzleArgb(std::span<const uint8> Level, uint32 Width, uint32 Height)
		{
			std::vector<uint32> XBits(Width);
			std::vector<uint32> YBits(Height);
			uint32 Bit = 0;
			for (uint32 XBit = 0, YBit = 0; (1u << XBit) < Width || (1u << YBit) < Height;)
			{
				if ((1u << XBit) < Width)
				{
					for (uint32 X = 0; X < Width; ++X)
					{
						XBits[X] |= ((X >> XBit) & 1) << Bit;
					}
					++XBit;
					++Bit;
				}
				if ((1u << YBit) < Height)
				{
					for (uint32 Y = 0; Y < Height; ++Y)
					{
						YBits[Y] |= ((Y >> YBit) & 1) << Bit;
					}
					++YBit;
					++Bit;
				}
			}
			std::vector<uint8> Rows(std::size_t{Width} * Height * 4);
			for (uint32 Y = 0; Y < Height; ++Y)
			{
				for (uint32 X = 0; X < Width; ++X)
				{
					const std::size_t From = std::size_t{XBits[X] | YBits[Y]} * 4;
					uint8* To = &Rows[(std::size_t{Y} * Width + X) * 4];
					To[0] = Level[From + 1];
					To[1] = Level[From + 2];
					To[2] = Level[From + 3];
					To[3] = Level[From];
				}
			}
			return Rows;
		}
	}

	TResult<FTexture> ReadGtf(std::span<const uint8> Gtf)
	{
		if (Gtf.size() < HeaderSize)
		{
			return MakeError("GTF texture: shorter than its header");
		}
		if (BigEndian::ReadU32(Gtf, 0) != Version || BigEndian::ReadU32(Gtf, 8) != 1)
		{
			return MakeError("GTF texture: not version 2.1.1 with one texture");
		}
		const uint32 DataOffset = BigEndian::ReadU32(Gtf, 0x10);
		const uint32 DataSize = BigEndian::ReadU32(Gtf, 0x14);
		if (DataOffset > Gtf.size() || DataSize > Gtf.size() - DataOffset)
		{
			return MakeError("GTF texture: its data lies past its end");
		}
		const uint8 FormatCode = Gtf[0x18];
		const std::optional<ETextureFormat> Format = FormatOf(FormatCode);
		const uint8 Mipmaps = Gtf[0x19];
		if (!Format || Gtf[0x1A] != TwoDimensions || Gtf[0x1B] != 0 || BigEndian::ReadU32(Gtf, 0x1C) != IdentityRemap
			|| Mipmaps == 0)
		{
			return MakeError("GTF texture: not a plain 2D texture of a format the game's pictures use");
		}

		FTexture Texture;
		Texture.Format = *Format;
		Texture.Width = BigEndian::ReadU16(Gtf, 0x20);
		Texture.Height = BigEndian::ReadU16(Gtf, 0x22);
		const bool bSwizzled = Texture.Format == ETextureFormat::Rgba8;
		if (bSwizzled && ((FormatCode & LinearFlag) != 0 || !std::has_single_bit(Texture.Width)
			|| !std::has_single_bit(Texture.Height)))
		{
			return MakeError("GTF texture: an uncompressed texture not swizzled, or not a power of two in size");
		}
		std::size_t At = DataOffset;
		for (uint32 Level = 0; Level < Mipmaps; ++Level)
		{
			const uint32 Across = LevelElements(Texture.Format, Texture.Width, Level);
			const uint32 Down = LevelElements(Texture.Format, Texture.Height, Level);
			const std::size_t Size = std::size_t{Across} * Down * ElementBytes(Texture.Format);
			if (Size > DataOffset + DataSize - At)
			{
				return MakeError("GTF texture: its mipmaps run past its data");
			}
			const std::span<const uint8> Data = Gtf.subspan(At, Size);
			Texture.Levels.push_back(bSwizzled ? UnswizzleArgb(Data, Across, Down) : std::vector<uint8>(Data.begin(), Data.end()));
			At += Size;
		}
		return Texture;
	}
}

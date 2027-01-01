#include "Formats/BlockPixels.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <array>
#include <span>

namespace Psypher
{
	namespace
	{
		using FPixel = std::array<uint8, 4>;
		using FBlock = std::array<FPixel, 16>;

		FPixel Widened(uint16 Colour)
		{
			const int32 Red = Colour >> 11 & 31, Green = Colour >> 5 & 63, Blue = Colour & 31;
			return {static_cast<uint8>(Red << 3 | Red >> 2), static_cast<uint8>(Green << 2 | Green >> 4), static_cast<uint8>(Blue << 3 | Blue >> 2),
				0xFF};
		}

		/** Two colours and two between them; with a one-bit alpha and the first not the greater, one between them and a clear one. */
		void ReadColours(std::span<const uint8> Bytes, bool bMayBeClear, FBlock& Into)
		{
			const uint16 First = LittleEndian::ReadU16(Bytes, 0), Second = LittleEndian::ReadU16(Bytes, 2);
			std::array<FPixel, 4> Colours{Widened(First), Widened(Second)};
			const bool bClear = bMayBeClear && First <= Second;
			for (std::size_t Channel = 0; Channel < 3; ++Channel)
			{
				const int32 A = Colours[0][Channel], B = Colours[1][Channel];
				Colours[2][Channel] = static_cast<uint8>(bClear ? (A + B) / 2 : (2 * A + B + 1) / 3);
				Colours[3][Channel] = static_cast<uint8>(bClear ? 0 : (A + 2 * B + 1) / 3);
			}
			Colours[2][3] = 0xFF;
			Colours[3][3] = bClear ? 0 : 0xFF;
			const uint32 Choices = LittleEndian::ReadU32(Bytes, 4);
			for (std::size_t Pixel = 0; Pixel < Into.size(); ++Pixel)
			{
				Into[Pixel] = Colours[Choices >> Pixel * 2 & 3];
			}
		}

		void ReadFourBitAlpha(std::span<const uint8> Bytes, FBlock& Into)
		{
			for (std::size_t Pixel = 0; Pixel < Into.size(); ++Pixel)
			{
				Into[Pixel][3] = static_cast<uint8>((Bytes[Pixel / 2] >> Pixel % 2 * 4 & 15) * 17);
			}
		}

		/** Two alphas and six between them; or four between them, none and the whole. */
		void ReadBetweenAlpha(std::span<const uint8> Bytes, FBlock& Into)
		{
			const int32 First = Bytes[0], Second = Bytes[1];
			std::array<uint8, 8> Alphas{Bytes[0], Bytes[1]};
			const int32 Parts = First > Second ? 7 : 5;
			for (int32 Each = 1; Each < Parts; ++Each)
			{
				Alphas[static_cast<std::size_t>(Each) + 1] = static_cast<uint8>(((Parts - Each) * First + Each * Second + Parts / 2) / Parts);
			}
			if (First <= Second)
			{
				Alphas[6] = 0;
				Alphas[7] = 0xFF;
			}
			uint64 Choices = 0;
			for (std::size_t Byte = 0; Byte < 6; ++Byte)
			{
				Choices |= uint64{Bytes[Byte + 2]} << Byte * 8;
			}
			for (std::size_t Pixel = 0; Pixel < Into.size(); ++Pixel)
			{
				Into[Pixel][3] = Alphas[Choices >> Pixel * 3 & 7];
			}
		}
	}

	bool IsElementOpaque(ETextureFormat Format, std::span<const uint8> Element)
	{
		switch (Format)
		{
		case ETextureFormat::Rgba8: return Element[3] == 0xFF;
		case ETextureFormat::Bc1:
		{
			// The clear one is the last of the four, and only there with the first colour not the greater.
			const uint32 Choices = LittleEndian::ReadU32(Element, 4);
			return LittleEndian::ReadU16(Element, 0) > LittleEndian::ReadU16(Element, 2) || (Choices & Choices >> 1 & 0x55555555) == 0;
		}
		case ETextureFormat::Bc2: return LittleEndian::ReadU64(Element, 0) == ~uint64{0};
		case ETextureFormat::Bc3: break;
		}
		const uint8 First = Element[0], Second = Element[1];
		if (LittleEndian::ReadU64(Element, 0) >> 16 == 0 || (Second < First && First < 0xFF))
		{
			return First == 0xFF;
		}
		FBlock Block{};
		ReadBetweenAlpha(Element, Block);
		return std::ranges::all_of(Block, [](const FPixel& Pixel) { return Pixel[3] == 0xFF; });
	}

	std::vector<uint8> PlainPixels(const FTexture& Texture)
	{
		const std::size_t Width = Texture.Width, Height = Texture.Height;
		std::vector<uint8> Pixels(Width * Height * 4);
		if (Texture.Levels.empty())
		{
			return Pixels;
		}
		const std::span<const uint8> Stored = Texture.Levels.front();
		if (Texture.Format == ETextureFormat::Rgba8)
		{
			std::copy_n(Stored.begin(), std::min(Stored.size(), Pixels.size()), Pixels.begin());
			return Pixels;
		}
		const std::size_t Size = ElementBytes(Texture.Format), Across = LevelElements(Texture.Format, Texture.Width, 0);
		for (std::size_t Index = 0; (Index + 1) * Size <= Stored.size(); ++Index)
		{
			const std::span<const uint8> Bytes = Stored.subspan(Index * Size, Size);
			FBlock Block{};
			ReadColours(Bytes.last(8), Texture.Format == ETextureFormat::Bc1, Block);
			if (Texture.Format == ETextureFormat::Bc2) { ReadFourBitAlpha(Bytes, Block); }
			if (Texture.Format == ETextureFormat::Bc3) { ReadBetweenAlpha(Bytes, Block); }
			const std::size_t Left = Index % Across * 4, Top = Index / Across * 4;
			for (std::size_t Pixel = 0; Pixel < Block.size(); ++Pixel)
			{
				const std::size_t X = Left + Pixel % 4, Y = Top + Pixel / 4;
				if (X < Width && Y < Height)
				{
					std::ranges::copy(Block[Pixel], Pixels.begin() + static_cast<std::ptrdiff_t>((Y * Width + X) * 4));
				}
			}
		}
		return Pixels;
	}
}

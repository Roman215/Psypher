#include "Platforms/PlayStation4/Gnf.h"

#include "Foundation/LittleEndian.h"
#include "Platforms/PlayStation4/GpuTiling.h"

#include <array>

namespace Psypher::PlayStation4
{
	namespace
	{
		constexpr std::array<uint8, 4> Signature = {'G', 'N', 'F', ' '};
		constexpr uint8 Version = 2;
		constexpr std::size_t DescriptionAt = 0x10;
		constexpr std::size_t DescriptionWords = 8;
		constexpr uint32 TwoDimensions = 9;
		/** Red, green, blue and alpha each read from their own channel. */
		constexpr uint32 IdentityChannels = 4 | 5 << 3 | 6 << 6 | 7 << 9;

		/** The GPU's data format of every texture of the game's pictures: BC3. */
		constexpr uint32 Bc3DataFormat = 0x25;

		uint32 Bits(uint32 Word, uint32 Low, uint32 Count)
		{
			return (Word >> Low) & ((1u << Count) - 1);
		}
	}

	TResult<FTexture> ReadGnf(std::span<const uint8> Gnf)
	{
		if (Gnf.size() < DescriptionAt + DescriptionWords * 4 || !std::equal(Signature.begin(), Signature.end(), Gnf.begin()))
		{
			return MakeError("GNF texture: no GNF header");
		}
		if (Gnf[8] != Version || Gnf[9] != 1)
		{
			return MakeError("GNF texture: not version 2 with one texture");
		}
		std::array<uint32, DescriptionWords> Word{};
		for (std::size_t Index = 0; Index < DescriptionWords; ++Index)
		{
			Word[Index] = LittleEndian::ReadU32(Gnf, DescriptionAt + Index * 4);
		}
		const std::size_t DataAt = 8 + std::size_t{LittleEndian::ReadU32(Gnf, 4)};
		const std::size_t DataSize = Word[7];
		if (DataAt > Gnf.size() || DataSize > Gnf.size() - DataAt)
		{
			return MakeError("GNF texture: its data lies past its end");
		}
		const uint32 FirstLevel = Bits(Word[3], 12, 4);
		const uint32 LastLevel = Bits(Word[3], 16, 4);
		if (Bits(Word[1], 20, 6) != Bc3DataFormat || Bits(Word[3], 28, 4) != TwoDimensions
			|| Bits(Word[3], 0, 12) != IdentityChannels || FirstLevel != 0
			|| Bits(Word[3], 20, 5) != static_cast<uint32>(ETileMode::Thin1d))
		{
			return MakeError("GNF texture: not a plain 2D BC3 texture in the thin 1D layout");
		}

		FTexture Texture;
		Texture.Format = ETextureFormat::Bc3;
		Texture.Width = Bits(Word[2], 0, 14) + 1;
		Texture.Height = Bits(Word[2], 14, 14) + 1;
		const uint32 Pitch = Bits(Word[4], 13, 14) + 1;
		const std::span<const uint8> Data = Gnf.subspan(DataAt, DataSize);
		std::size_t At = 0;
		for (uint32 Level = 0; Level <= LastLevel; ++Level)
		{
			const FTiledSurface Surface{ETileMode::Thin1d, ElementBytes(Texture.Format),
				LevelElements(Texture.Format, Texture.Width, Level), LevelElements(Texture.Format, Texture.Height, Level),
				LevelElements(Texture.Format, Pitch, Level)};
			const std::size_t Size = TiledSize(Surface);
			if (Size > Data.size() - At)
			{
				return MakeError("GNF texture: its mipmaps run past its data");
			}
			TResult<std::vector<uint8>> Rows = Untile(Surface, Data.subspan(At, Size));
			if (!Rows)
			{
				return Rows.Error();
			}
			Texture.Levels.push_back(std::move(*Rows));
			At += Size;
		}
		return Texture;
	}
}

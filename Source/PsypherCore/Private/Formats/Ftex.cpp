#include "Formats/Ftex.h"

#include "Foundation/LittleEndian.h"
#include "Platforms/PlayStation3/Gtf.h"
#include "Platforms/PlayStation4/Gnf.h"

#include <algorithm>
#include <array>

namespace Psypher
{
	namespace
	{
		constexpr std::array<uint8, 4> Signature = {'F', 'T', 'E', 'X'};
		constexpr std::array<uint8, 4> GtfKind = {'g', 't', 'f', 0};
		constexpr std::array<uint8, 4> GnfKind = {'F', 'T', 'X', '0'};
		constexpr std::size_t EntriesAt = 0x20;
		constexpr std::size_t EntrySize = 0x30;
		constexpr std::size_t NameSize = 32;
		constexpr std::size_t ChunkHeaderSize = 12;

		bool StartsWith(std::span<const uint8> Bytes, const std::array<uint8, 4>& Prefix)
		{
			return Bytes.size() >= Prefix.size() && std::equal(Prefix.begin(), Prefix.end(), Bytes.begin());
		}

		std::string NameAt(std::span<const uint8> Bytes, std::size_t Offset)
		{
			const auto Begin = Bytes.begin() + Offset;
			return std::string(Begin, std::find(Begin, Begin + NameSize, uint8{0}));
		}
	}

	TResult<std::vector<FTexture>> ReadFtex(std::span<const uint8> Bytes)
	{
		if (Bytes.size() < EntriesAt || !StartsWith(Bytes, Signature))
		{
			return MakeError("picture: not an FTEX file");
		}
		const std::size_t Count = LittleEndian::ReadU16(Bytes, 0xC);
		if (EntriesAt + Count * EntrySize > Bytes.size())
		{
			return MakeError("picture: its entries run past its end");
		}
		std::vector<FTexture> Textures;
		std::size_t At = LittleEndian::ReadU32(Bytes, 8);
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			if (At > Bytes.size() || Bytes.size() - At < ChunkHeaderSize)
			{
				return MakeError("picture: a texture lies past its end");
			}
			const std::size_t Size = LittleEndian::ReadU32(Bytes, At + 4);
			const std::size_t HeaderSize = LittleEndian::ReadU32(Bytes, At + 8);
			if (HeaderSize > Bytes.size() - At || Size > Bytes.size() - At - HeaderSize)
			{
				return MakeError("picture: a texture runs past its end");
			}
			const std::span<const uint8> Chunk = Bytes.subspan(At, HeaderSize + Size);
			const std::span<const uint8> Body = Chunk.subspan(HeaderSize);
			TResult<FTexture> Texture = StartsWith(Chunk, GtfKind) ? PlayStation3::ReadGtf(Body)
				: StartsWith(Chunk, GnfKind)                       ? PlayStation4::ReadGnf(Body)
																   : TResult<FTexture>(MakeError("an unknown kind of texture"));
			const std::string Name = NameAt(Bytes, EntriesAt + Index * EntrySize);
			if (!Texture)
			{
				return MakeError("picture: texture " + Name + ": " + Texture.Error().Message);
			}
			Texture->Name = Name;
			Textures.push_back(std::move(*Texture));
			At += HeaderSize + Size;
		}
		return Textures;
	}
}

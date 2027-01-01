#include "Formats/Cri/HcaHeader.h"

#include "Foundation/BigEndian.h"

#include <bit>
#include <string_view>

namespace Psypher::Cri
{
	namespace
	{
		constexpr uint32 NameMask = 0x7F7F7F7F;

		/** A chunk's name as the header stores it: four bytes, a three-letter name ended by a zero. */
		constexpr uint32 Name(std::string_view Text)
		{
			uint32 Value = 0;
			for (std::size_t Index = 0; Index < 4; ++Index)
			{
				Value = Value << 8 | (Index < Text.size() ? static_cast<uint8>(Text[Index]) : 0u);
			}
			return Value;
		}

		/** A chunk's name at At, its mask dropped; 0 past the header's bytes. */
		uint32 ChunkName(std::span<const uint8> Bytes, std::size_t At)
		{
			return At + 4 <= Bytes.size() ? BigEndian::ReadU32(Bytes, At) & NameMask : 0;
		}
	}

	int32 FHcaHeader::HighGroups() const
	{
		if (static_cast<int32>(HighGroupBands) <= 0)
		{
			return 0;
		}
		const int32 High = static_cast<int32>(TotalBands) - static_cast<int32>(BaseBands) - static_cast<int32>(StereoBands);
		const int32 Groups = static_cast<int32>(HighGroupBands);
		return High / Groups + (High % Groups > 0 ? 1 : 0);
	}

	TResult<FHcaHeader> FHcaHeader::Parse(std::span<const uint8> Bytes)
	{
		if (Bytes.size() < 8 || ChunkName(Bytes, 0) != Name("HCA"))
		{
			return MakeError("HCA: not an HCA header");
		}
		FHcaHeader Header;
		Header.Version = BigEndian::ReadU16(Bytes, 4);
		Header.HeaderSize = BigEndian::ReadU16(Bytes, 6);
		if (Header.Version < 0x102 || Header.Version > 0x200)
		{
			return MakeError("HCA: a version the decoder does not take");
		}
		if (Header.HeaderSize > Bytes.size() || Header.HeaderSize < 0x24 || ChunkName(Bytes, 8) != Name("fmt"))
		{
			return MakeError("HCA: no format chunk");
		}
		Header.Channels = Bytes[0xC];
		Header.Rate = static_cast<uint32>(Bytes[0xD]) << 16 | static_cast<uint32>(Bytes[0xE]) << 8 | Bytes[0xF];
		Header.Blocks = BigEndian::ReadU32(Bytes, 0x10);
		Header.Delay = BigEndian::ReadU16(Bytes, 0x14);
		Header.Padding = BigEndian::ReadU16(Bytes, 0x16);
		std::size_t At = 0;
		if (ChunkName(Bytes, 0x18) == Name("dec"))
		{
			Header.BlockSize = BigEndian::ReadU16(Bytes, 0x1C);
			Header.MinResolution = Bytes[0x1E];
			Header.MaxResolution = Bytes[0x1F];
			Header.TotalBands = Bytes[0x20] + 1u;
			Header.BaseBands = Header.TotalBands;
			if (Bytes[0x23] != 0)
			{
				Header.BaseBands = Bytes[0x21] + 1u;
				Header.StereoBands = Header.TotalBands - Header.BaseBands;
			}
			Header.Tracks = Bytes[0x22] >> 4;
			Header.Arrangement = Bytes[0x22] & 0xFu;
			At = 0x24;
		}
		else if (ChunkName(Bytes, 0x18) == Name("comp") && Bytes.size() >= 0x28)
		{
			Header.BlockSize = BigEndian::ReadU16(Bytes, 0x1C);
			Header.MinResolution = Bytes[0x1E];
			Header.MaxResolution = Bytes[0x1F];
			Header.Tracks = Bytes[0x20];
			Header.Arrangement = Bytes[0x21];
			Header.TotalBands = Bytes[0x22];
			Header.BaseBands = Bytes[0x23];
			Header.StereoBands = Bytes[0x24];
			Header.HighGroupBands = Bytes[0x25];
			At = 0x28;
		}
		else if (ChunkName(Bytes, 0x18) == Name("pcm"))
		{
			Header.BlockSize = BigEndian::ReadU16(Bytes, 0x1C);
			Header.MinResolution = 1;
			Header.MaxResolution = 15;
			Header.bPlain = Header.BlockSize == HcaPlainBlockSize(Header.Channels);
			if (!Header.bPlain)
			{
				return MakeError("HCA: a block of plain samples of another size");
			}
			At = 0x20;
		}
		else
		{
			return MakeError("HCA: no compression chunk");
		}
		if (Header.Tracks == 0)
		{
			Header.Tracks = 1;
		}
		if (ChunkName(Bytes, At) == Name("ath"))
		{
			At += 6;
		}
		if (ChunkName(Bytes, At) == Name("loop") && At + 16 <= Bytes.size())
		{
			Header.LoopStart = BigEndian::ReadU32(Bytes, At + 4);
			Header.LoopEnd = BigEndian::ReadU32(Bytes, At + 8);
			Header.LoopStartDelay = BigEndian::ReadU16(Bytes, At + 12);
			Header.LoopEndPadding = BigEndian::ReadU16(Bytes, At + 14);
			Header.bHasLoop = true;
			At += 16;
		}
		if (ChunkName(Bytes, At) == Name("ciph") && At + 6 <= Bytes.size())
		{
			Header.Cipher = BigEndian::ReadU16(Bytes, At + 4);
			At += 6;
		}
		if (ChunkName(Bytes, At) == Name("rva") && At + 8 <= Bytes.size())
		{
			Header.Volume = std::bit_cast<float>(BigEndian::ReadU32(Bytes, At + 4));
		}

		// The decoder's checks, in its order.
		const auto Signed = [](uint32 Value) { return static_cast<int32>(Value); };
		if (Header.Channels < 1 || Header.Channels > HcaMaxChannels || Header.Channels < Header.Tracks)
		{
			return MakeError("HCA: a channel count the decoder refuses");
		}
		if (Header.Rate < 1 || Header.Rate > 0x7FFFFF)
		{
			return MakeError("HCA: a rate the decoder refuses");
		}
		if (Header.BlockSize < 8)
		{
			return MakeError("HCA: a block size the decoder refuses");
		}
		if (Signed(Header.Blocks) < 0 || Signed(Header.LoopStart) < 0 || Header.MaxResolution >= 32 ||
			Header.MaxResolution < Header.MinResolution)
		{
			return MakeError("HCA: a block count or resolution the decoder refuses");
		}
		if (Signed(Header.LoopEnd) < Signed(Header.LoopStart) || (Signed(Header.Blocks) >= 1 && Signed(Header.LoopEnd) >= Signed(Header.Blocks)))
		{
			return MakeError("HCA: a loop the decoder refuses");
		}
		if (Header.Cipher != 0 && Header.Cipher != 1 && Header.Cipher != 56)
		{
			return MakeError("HCA: a cipher the decoder does not know");
		}
		return Header;
	}
}

#include "Formats/Cri/Afs2Archive.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>

namespace Psypher::Cri
{
	namespace
	{
		constexpr std::size_t IdsOffset = 0x10;

		uint64 ReadWidth(std::span<const uint8> Bytes, std::size_t At, uint8 Width)
		{
			switch (Width)
			{
			case 2:
				return LittleEndian::ReadU16(Bytes, At);
			case 4:
				return LittleEndian::ReadU32(Bytes, At);
			default:
				return LittleEndian::ReadU64(Bytes, At);
			}
		}
	}

	TResult<FAfs2Archive> FAfs2Archive::Parse(std::span<const uint8> Bytes)
	{
		if (Bytes.size() < IdsOffset || !std::equal(Bytes.begin(), Bytes.begin() + 4, "AFS2"))
		{
			return MakeError("wave archive: not an AFS2 archive");
		}
		const uint8 OffsetWidth = Bytes[5];
		const uint8 IdWidth = Bytes[6];
		if ((OffsetWidth != 2 && OffsetWidth != 4 && OffsetWidth != 8) || IdWidth != 2)
		{
			return MakeError("wave archive: field widths it cannot read");
		}
		const uint64 Count = LittleEndian::ReadU32(Bytes, 8);
		const uint16 Alignment = LittleEndian::ReadU16(Bytes, 12);
		const uint64 OffsetsAt = IdsOffset + Count * IdWidth;
		if (Alignment == 0 || OffsetsAt + (Count + 1) * OffsetWidth > Bytes.size())
		{
			return MakeError("wave archive: the header runs past its bytes");
		}

		FAfs2Archive Archive;
		Archive.ArchiveVersion = Bytes[4];
		Archive.WaveAlignment = Alignment;
		Archive.Entries.reserve(static_cast<std::size_t>(Count));
		uint64 Offset = ReadWidth(Bytes, static_cast<std::size_t>(OffsetsAt), OffsetWidth);
		for (uint64 Index = 0; Index < Count; ++Index)
		{
			const uint64 Next = ReadWidth(Bytes, static_cast<std::size_t>(OffsetsAt + (Index + 1) * OffsetWidth), OffsetWidth);
			const uint64 Start = (Offset + Alignment - 1) / Alignment * Alignment;
			if (Start > Next)
			{
				return MakeError("wave archive: a wave ends before it starts");
			}
			const uint16 Id = LittleEndian::ReadU16(Bytes, static_cast<std::size_t>(IdsOffset + Index * IdWidth));
			Archive.Entries.push_back({Id, Start, Next});
			Offset = Next;
		}
		return Archive;
	}

	const FAfs2Wave* FAfs2Archive::Find(uint16 Id) const
	{
		const auto Found = std::find_if(Entries.begin(), Entries.end(), [Id](const FAfs2Wave& Wave) { return Wave.Id == Id; });
		return Found == Entries.end() ? nullptr : &*Found;
	}
}

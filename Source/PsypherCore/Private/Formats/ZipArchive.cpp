#include "Formats/ZipArchive.h"

#include "Formats/Inflate.h"
#include "Foundation/Crc32.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <span>

namespace Psypher
{
	namespace
	{
		using namespace LittleEndian;

		constexpr uint32 EntryMark = 0x02014B50, OwnMark = 0x04034B50, EndMark = 0x06054B50, LargeEndMark = 0x06064B50, LargePlaceMark = 0x07064B50;
		constexpr std::size_t EntrySize = 46, OwnSize = 30, EndSize = 22, LargeEndSize = 56, LargePlaceSize = 20, LongestRemark = 0xFFFF;
		constexpr uint32 InLargeForm = 0xFFFFFFFF;
		constexpr uint16 Stored = 0, Deflated = 8, Encrypted = 1;
		/** More than any mod's file holds: what claims to is damaged. */
		constexpr uint64 MostBytes = uint64{1} << 31;


		/** The numbers too large for their places, in the order they are missed there. */
		void ReadLarge(std::span<const uint8> Extra, FZipEntry& Entry)
		{
			constexpr uint16 LargeForm = 1;
			for (std::size_t At = 0; At + 4 <= Extra.size();)
			{
				const std::size_t Size = ReadU16(Extra, At + 2);
				if (Extra.size() - At - 4 < Size) { return; }
				if (ReadU16(Extra, At) == LargeForm)
				{
					std::span<const uint8> Numbers = Extra.subspan(At + 4, Size);
					for (uint64* const Each : {&Entry.Size, &Entry.PackedSize, &Entry.HeaderAt})
					{
						if (*Each == InLargeForm && 8 <= Numbers.size())
						{
							*Each = ReadU64(Numbers, 0);
							Numbers = Numbers.subspan(8);
						}
					}
				}
				At += 4 + Size;
			}
		}
	}

	TResult<FZipArchive> FZipArchive::Open(FByteSourcePtr Bytes)
	{
		const FError NoZip = MakeError("not a zip file, or a damaged one");
		// The end is told at the very end, before a remark of any length.
		const uint64 Whole = Bytes->Size(), TailSize = std::min<uint64>(Whole, EndSize + LongestRemark);
		const auto Tail = ReadBytes(*Bytes, Whole - TailSize, TailSize);
		if (!Tail) { return Tail.Error(); }
		std::size_t EndAt = Tail->size();
		for (std::size_t At = EndSize; At <= Tail->size() && EndAt == Tail->size(); ++At)
		{
			if (ReadU32(*Tail, Tail->size() - At) == EndMark) { EndAt = Tail->size() - At; }
		}
		if (EndAt == Tail->size()) { return NoZip; }
		uint64 Size = ReadU32(*Tail, EndAt + 12), Start = ReadU32(*Tail, EndAt + 16);
		if (LargePlaceSize <= EndAt && ReadU32(*Tail, EndAt - LargePlaceSize) == LargePlaceMark)
		{
			const auto Large = ReadBytes(*Bytes, ReadU64(*Tail, EndAt - LargePlaceSize + 8), LargeEndSize);
			if (!Large || ReadU32(*Large, 0) != LargeEndMark) { return NoZip; }
			Size = ReadU64(*Large, 40);
			Start = ReadU64(*Large, 48);
		}
		const auto List = ReadBytes(*Bytes, Start, Size);
		if (!List) { return NoZip; }
		FZipArchive Made(std::move(Bytes));
		for (std::size_t At = 0; At + EntrySize <= List->size() && ReadU32(*List, At) == EntryMark;)
		{
			const std::size_t NameSize = ReadU16(*List, At + 28), ExtraSize = ReadU16(*List, At + 30), RemarkSize = ReadU16(*List, At + 32);
			if (List->size() - At - EntrySize < NameSize + ExtraSize + RemarkSize) { return NoZip; }
			FZipEntry Entry;
			Entry.Path.assign(List->begin() + static_cast<std::ptrdiff_t>(At + EntrySize), List->begin() + static_cast<std::ptrdiff_t>(At + EntrySize + NameSize));
			std::ranges::replace(Entry.Path, '\\', '/');
			Entry.Method = ReadU16(*List, At + 10);
			Entry.Check = ReadU32(*List, At + 16);
			Entry.PackedSize = ReadU32(*List, At + 20);
			Entry.Size = ReadU32(*List, At + 24);
			Entry.HeaderAt = ReadU32(*List, At + 42);
			ReadLarge(std::span<const uint8>(*List).subspan(At + EntrySize + NameSize, ExtraSize), Entry);
			const bool bRead = (ReadU16(*List, At + 8) & Encrypted) == 0 && (Entry.Method == Stored || Entry.Method == Deflated);
			if (bRead && !Entry.Path.empty() && Entry.Path.back() != '/') { Made.Files.push_back(std::move(Entry)); }
			At += EntrySize + NameSize + ExtraSize + RemarkSize;
		}
		return Made;
	}

	TResult<std::vector<uint8>> FZipArchive::Read(const FZipEntry& Entry) const
	{
		// Its own header tells how far its bytes lie from it.
		const auto Own = ReadBytes(*Bytes, Entry.HeaderAt, OwnSize);
		if (!Own) { return Own.Error(); }
		if (ReadU32(*Own, 0) != OwnMark || MostBytes < Entry.Size) { return MakeError(Entry.Path + " is damaged in its zip file"); }
		auto Packed = ReadBytes(*Bytes, Entry.HeaderAt + OwnSize + ReadU16(*Own, 26) + ReadU16(*Own, 28), Entry.PackedSize);
		if (!Packed) { return Packed.Error(); }
		std::vector<uint8> Whole;
		if (Entry.Method == Stored)
		{
			Whole = std::move(*Packed);
		}
		else
		{
			Whole.resize(static_cast<std::size_t>(Entry.Size));
			if (auto Failed = Inflate(*Packed, Whole)) { return MakeError(Entry.Path + ": " + Failed->Message); }
		}
		if (Whole.size() != Entry.Size || Crc32(Whole) != Entry.Check) { return MakeError(Entry.Path + " is damaged in its zip file"); }
		return Whole;
	}

	std::vector<uint8> WriteZip(std::span<const FZippedFile> Files)
	{
		// The version of the form that reads folders; names in UTF-8; and the first day the form knows.
		constexpr uint16 Form = 20, NamesInUtf8 = 1 << 11, FirstDay = 1 << 5 | 1;
		std::vector<uint8> Zip, List;
		const auto Put = [](std::vector<uint8>& Into, uint64 Number, std::size_t Bytes)
		{
			for (std::size_t Each = 0; Each < Bytes; ++Each) { Into.push_back(static_cast<uint8>(Number >> Each * 8)); }
		};
		for (const FZippedFile& File : Files)
		{
			const std::size_t At = Zip.size();
			// What an entry's own header and that in the list have alike.
			const auto Tell = [&Put, &File](std::vector<uint8>& Into)
			{
				Put(Into, Form, 2);
				Put(Into, NamesInUtf8, 2);
				Put(Into, Stored, 2);
				Put(Into, uint64{FirstDay} << 16, 4);
				Put(Into, Crc32(File.Bytes), 4);
				Put(Into, File.Bytes.size(), 4);
				Put(Into, File.Bytes.size(), 4);
				Put(Into, File.Path.size(), 2);
				Put(Into, 0, 2);
			};
			Put(Zip, OwnMark, 4);
			Tell(Zip);
			Zip.insert(Zip.end(), File.Path.begin(), File.Path.end());
			Zip.insert(Zip.end(), File.Bytes.begin(), File.Bytes.end());
			Put(List, EntryMark, 4);
			Put(List, Form, 2);
			Tell(List);
			// No remark, on the first disk, nothing of the system's.
			Put(List, 0, 10);
			Put(List, At, 4);
			List.insert(List.end(), File.Path.begin(), File.Path.end());
		}
		const std::size_t ListAt = Zip.size();
		Zip.insert(Zip.end(), List.begin(), List.end());
		Put(Zip, EndMark, 4);
		Put(Zip, 0, 4);
		Put(Zip, Files.size(), 2);
		Put(Zip, Files.size(), 2);
		Put(Zip, List.size(), 4);
		Put(Zip, ListAt, 4);
		Put(Zip, 0, 2);
		return Zip;
	}
}

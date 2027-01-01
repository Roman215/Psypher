#include "Platforms/PlayStation3/SystemResource.h"

#include "Formats/Inflate.h"
#include "Foundation/BigEndian.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace Psypher::PlayStation3
{
	namespace
	{
		constexpr std::array<uint8, 4> Magic{'F', 'R', 'P', 0};
		/** The header's words: where its tables lie, and its sections, each an offset and a size. */
		constexpr std::size_t TextTable = 0x18, SoundTable = 0x1C, PictureTable = 0x24;
		constexpr std::size_t TextSection = 0x38, LabelSection = 0x40, PictureSection = 0x80, SoundSection = 0x88;
		/** The tables lie packed behind the header: their size so, unpacked, and the packed bytes. */
		constexpr std::size_t HeaderSize = 0xA4, PackedAt = 0xB0;
		constexpr uint32 NoTable = 0xFFFFFFFF;
		constexpr std::size_t EntrySize = 0x28, OwnAt = 0x24, MostUnpacked = 1 << 24;

		/** A packed piece of a file, unpacked. */
		TResult<std::vector<uint8>> Unpack(std::span<const uint8> Packed, std::size_t Size)
		{
			if (MostUnpacked < Size)
			{
				return MakeError("a damaged PS3 system resource");
			}
			std::vector<uint8> Bytes(Size);
			if (auto Failed = InflateZlib(Packed, Bytes))
			{
				return *Failed;
			}
			return Bytes;
		}

		FError Damaged(std::string_view Label)
		{
			return MakeError("the PS3's system resource has no whole " + std::string(Label));
		}

		/** A picture of the system's (GIM), of DXT5 blocks in rows: its blocks nested, the picture's own within the first's. */
		TResult<FTexture> ReadPicture(std::span<const uint8> Bytes)
		{
			constexpr std::array<uint8, 8> Mark{'.', 'G', 'I', 'M', '1', '.', '0', '0'};
			constexpr std::size_t FirstBlock = 16, BlockHeader = 16;
			constexpr uint16 Root = 2, Picture = 3, Image = 4, Dxt5 = 10;
			if (Bytes.size() < FirstBlock + BlockHeader || !std::equal(Mark.begin(), Mark.end(), Bytes.begin()))
			{
				return MakeError("not a picture of the PS3's system");
			}
			for (std::size_t At = FirstBlock; At + BlockHeader <= Bytes.size();)
			{
				const uint16 Kind = BigEndian::ReadU16(Bytes, At);
				const std::size_t Size = BigEndian::ReadU32(Bytes, At + 4), DataAt = At + BigEndian::ReadU32(Bytes, At + 12);
				if (Kind == Root || Kind == Picture)
				{
					At += BlockHeader;
					continue;
				}
				if (Kind != Image || Bytes.size() < DataAt + 0x2C)
				{
					At += std::max(Size, BlockHeader);
					continue;
				}
				FTexture Read;
				Read.Format = ETextureFormat::Bc3;
				Read.Width = BigEndian::ReadU16(Bytes, DataAt + 8);
				Read.Height = BigEndian::ReadU16(Bytes, DataAt + 10);
				const std::size_t Pixels = DataAt + BigEndian::ReadU32(Bytes, DataAt + 28);
				const std::size_t Needed = std::size_t{LevelElements(Read.Format, Read.Width, 0)} * LevelElements(Read.Format, Read.Height, 0)
					* ElementBytes(Read.Format);
				if (BigEndian::ReadU16(Bytes, DataAt + 4) != Dxt5 || Read.Width == 0 || Read.Height == 0 || Bytes.size() < Pixels
					|| Bytes.size() - Pixels < Needed)
				{
					break;
				}
				const std::span<const uint8> Blocks = Bytes.subspan(Pixels, Needed);
				Read.Levels.emplace_back(Blocks.begin(), Blocks.end());
				return Read;
			}
			return MakeError("a picture of the PS3's system of a kind not read");
		}

		/** A sound of the system's (VAG): blocks of 28 samples, each a difference from what the two before foretell. */
		TResult<FSystemSound> ReadSound(std::span<const uint8> Bytes)
		{
			constexpr std::size_t Header = 0x30, Block = 16;
			constexpr uint8 Over = 7;
			constexpr std::array<std::array<int32, 2>, 5> Foretold{{{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}}};
			if (Bytes.size() < Header || std::memcmp(Bytes.data(), "VAGp", 4) != 0)
			{
				return MakeError("not a sound of the PS3's system");
			}
			FSystemSound Read;
			Read.Rate = BigEndian::ReadU32(Bytes, 0x10);
			int32 Last = 0, BeforeLast = 0;
			for (std::size_t At = Header; At + Block <= Bytes.size() && Bytes[At + 1] != Over; At += Block)
			{
				const std::size_t Filter = std::min<std::size_t>(Bytes[At] >> 4, Foretold.size() - 1);
				const int32 Shift = Bytes[At] & 15;
				for (std::size_t Sample = 0; Sample < 28; ++Sample)
				{
					const uint8 Pair = Bytes[At + 2 + Sample / 2];
					const int32 Nibble = Sample % 2 == 0 ? Pair & 15 : Pair >> 4;
					const int32 Told = (Last * Foretold[Filter][0] + BeforeLast * Foretold[Filter][1] + 32) >> 6;
					const int32 Now = std::clamp((((Nibble ^ 8) - 8) * 4096 >> Shift) + Told, -32768, 32767);
					BeforeLast = std::exchange(Last, Now);
					Read.Samples.push_back(static_cast<float>(Now) / 32768.0f);
				}
			}
			return Read;
		}

		/** The system's messages are in UTF-16. */
		void AddLetter(std::string& Text, uint32 Letter)
		{
			if (Letter < 0x80)
			{
				Text.push_back(static_cast<char>(Letter));
				return;
			}
			if (0x800 <= Letter)
			{
				Text.push_back(static_cast<char>(0xE0 | Letter >> 12));
				Text.push_back(static_cast<char>(0x80 | (Letter >> 6 & 0x3F)));
			}
			else
			{
				Text.push_back(static_cast<char>(0xC0 | Letter >> 6));
			}
			Text.push_back(static_cast<char>(0x80 | (Letter & 0x3F)));
		}
	}

	TResult<FSystemResource> FSystemResource::Open(std::vector<uint8> Bytes)
	{
		constexpr uint32 Zlib = 0x10;
		if (Bytes.size() < PackedAt || !std::equal(Magic.begin(), Magic.end(), Bytes.begin()) || (BigEndian::ReadU32(Bytes, 12) & 0xF0) != Zlib)
		{
			return MakeError("not a resource of the PS3's system");
		}
		const std::size_t Packed = BigEndian::ReadU32(Bytes, HeaderSize);
		if (Bytes.size() - PackedAt < Packed)
		{
			return MakeError("a damaged PS3 system resource");
		}
		auto Unpacked = Unpack(std::span(Bytes).subspan(PackedAt, Packed), BigEndian::ReadU32(Bytes, HeaderSize + 4));
		if (!Unpacked)
		{
			return Unpacked.Error();
		}
		FSystemResource Resource;
		Resource.Tables.assign(Bytes.begin(), Bytes.begin() + HeaderSize);
		Resource.Tables.insert(Resource.Tables.end(), Unpacked->begin(), Unpacked->end());
		Resource.File = std::move(Bytes);
		return Resource;
	}

	std::string_view FSystemResource::LabelAt(std::size_t Offset) const
	{
		const std::size_t At = BigEndian::ReadU32(Tables, LabelSection) + Offset;
		if (Tables.size() <= At)
		{
			return {};
		}
		const auto End = std::find(Tables.begin() + static_cast<std::ptrdiff_t>(At), Tables.end(), uint8{0});
		return {reinterpret_cast<const char*>(Tables.data() + At), static_cast<std::size_t>(End - Tables.begin()) - At};
	}

	std::vector<FSystemResource::FEntry> FSystemResource::EntriesOf(std::size_t Table) const
	{
		std::vector<FEntry> Entries;
		const std::size_t First = BigEndian::ReadU32(Tables, Table);
		if (First == NoTable || Tables.size() < First + EntrySize)
		{
			return Entries;
		}
		const uint32 Count = BigEndian::ReadU32(Tables, First + 0x10);
		std::size_t At = First + EntrySize;
		for (uint32 Index = 0; Index < Count && At + EntrySize <= Tables.size(); ++Index)
		{
			const std::size_t Next = BigEndian::ReadU32(Tables, At + 0x14);
			Entries.push_back({At, Next != 0 ? std::min(At + Next, Tables.size()) : Tables.size()});
			if (Next == 0)
			{
				break;
			}
			At += Next;
		}
		return Entries;
	}

	std::span<const uint8> FSystemResource::Own(std::size_t Table, std::string_view Label) const
	{
		for (const FEntry& Entry : EntriesOf(Table))
		{
			if (LabelAt(BigEndian::ReadU32(Tables, Entry.At + 4)) == Label)
			{
				return std::span(Tables).subspan(Entry.At + OwnAt, Entry.End - Entry.At - OwnAt);
			}
		}
		return {};
	}

	TResult<FTexture> FSystemResource::Picture(std::string_view Label) const
	{
		const std::span<const uint8> Words = Own(PictureTable, Label);
		if (Words.size() < 0x18)
		{
			return Damaged(Label);
		}
		const std::size_t At = std::size_t{BigEndian::ReadU32(Tables, PictureSection)} + BigEndian::ReadU32(Words, 0x0C);
		const std::size_t Size = BigEndian::ReadU32(Words, 0x08);
		if (File.size() < At || File.size() - At < Size)
		{
			return Damaged(Label);
		}
		const std::span<const uint8> Stored = std::span(File).subspan(At, Size);
		constexpr uint8 Zlib = 1;
		if (Words[7] != Zlib)
		{
			return ReadPicture(Stored);
		}
		const auto Bytes = Unpack(Stored, BigEndian::ReadU32(Words, 0x14));
		return Bytes ? ReadPicture(*Bytes) : TResult<FTexture>(Bytes.Error());
	}

	TResult<FSystemSound> FSystemResource::Sound(std::string_view Label) const
	{
		const std::span<const uint8> Words = Own(SoundTable, Label);
		if (Words.size() < 0x10)
		{
			return Damaged(Label);
		}
		const std::size_t At = std::size_t{BigEndian::ReadU32(Tables, SoundSection)} + BigEndian::ReadU32(Words, 0x0C);
		const std::size_t Size = BigEndian::ReadU32(Words, 0x08);
		if (File.size() < At || File.size() - At < Size)
		{
			return Damaged(Label);
		}
		return ReadSound(std::span(File).subspan(At, Size));
	}

	TResult<std::string> FSystemResource::Message(std::string_view Label, uint32 Language) const
	{
		// The languages' texts lie one after another, in the order of their tables.
		std::size_t At = BigEndian::ReadU32(Tables, TextSection);
		for (const FEntry& Entry : EntriesOf(TextTable))
		{
			if (File.size() < At + 16 || Entry.End < Entry.At + 0x30)
			{
				break;
			}
			const std::size_t Block = BigEndian::ReadU32(File, At + 4), Packed = BigEndian::ReadU32(File, At + 8);
			if (BigEndian::ReadU16(Tables, Entry.At + 0x28) != Language)
			{
				At += Block;
				continue;
			}
			if (File.size() - At - 16 < Packed)
			{
				break;
			}
			const auto Texts = Unpack(std::span(File).subspan(At + 16, Packed), BigEndian::ReadU32(File, At + 12));
			if (!Texts)
			{
				return Texts.Error();
			}
			const uint32 Count = BigEndian::ReadU32(Tables, Entry.At + 0x2C);
			for (std::size_t Place = Entry.At + 0x30; Place + 12 <= Entry.End && Place < Entry.At + 0x30 + std::size_t{Count} * 12; Place += 12)
			{
				if (LabelAt(BigEndian::ReadU32(Tables, Place)) != Label)
				{
					continue;
				}
				const std::size_t From = BigEndian::ReadU32(Tables, Place + 8), Size = BigEndian::ReadU32(Tables, Place + 4);
				std::string Text;
				for (std::size_t Letter = From; Letter + 2 <= std::min(From + Size, Texts->size()); Letter += 2)
				{
					if (const uint16 Now = BigEndian::ReadU16(*Texts, Letter))
					{
						AddLetter(Text, Now);
					}
				}
				return Text;
			}
			break;
		}
		return Damaged(Label);
	}
}

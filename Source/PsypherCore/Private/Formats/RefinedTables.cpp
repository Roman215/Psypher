#include "Formats/RefinedTables.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <bit>

namespace Psypher
{
	namespace
	{
		/** The file's numbers in its console's byte order and pointer width. */
		struct FConsoleReader
		{
			std::span<const uint8> Bytes;
			bool bBigEndian = false;

			std::size_t PointerWidth() const { return bBigEndian ? 4 : 8; }

			uint16 U16(std::size_t At) const
			{
				return bBigEndian ? BigEndian::ReadU16(Bytes, At) : LittleEndian::ReadU16(Bytes, At);
			}

			uint32 U32(std::size_t At) const
			{
				return bBigEndian ? BigEndian::ReadU32(Bytes, At) : LittleEndian::ReadU32(Bytes, At);
			}

			float F32(std::size_t At) const { return std::bit_cast<float>(U32(At)); }

			uint64 Pointer(std::size_t At) const
			{
				return bBigEndian ? BigEndian::ReadU32(Bytes, At) : LittleEndian::ReadU64(Bytes, At);
			}
		};

		FConsoleReader ReaderFor(std::span<const uint8> Bytes, EPlatform Platform)
		{
			return FConsoleReader{Bytes, Platform == EPlatform::PlayStation3};
		}

		/** One record of a relocatable table: where its elements start, how many, how large. */
		struct FRecord
		{
			std::size_t First = 0;
			std::size_t Count = 0;
			std::size_t Size = 0;
			bool bCounted = false;
		};

		TResult<std::vector<FRecord>> ReadRecords(const FConsoleReader& Reader)
		{
			const std::size_t Width = Reader.PointerWidth();
			if (Reader.Bytes.size() < 8 + Width)
			{
				return MakeError("table: too short for its header");
			}
			const std::size_t Count = Reader.U32(0);
			const uint64 Table = Reader.Pointer(8);
			if (Count > Reader.Bytes.size() / 16 || Table < 8 + Width + Count * Width || Table > Reader.Bytes.size() ||
				Reader.Bytes.size() - Table < Count * 16)
			{
				return MakeError("table: its records' table does not fit");
			}
			std::vector<FRecord> Records;
			for (std::size_t Index = 0; Index < Count; ++Index)
			{
				const std::size_t Entry = static_cast<std::size_t>(Table) + Index * 16;
				const std::size_t At = Reader.U32(Entry);
				FRecord Record{At, Reader.U32(Entry + 4), Reader.U32(Entry + 8), false};
				const uint32 Flags = Reader.U32(Entry + 12);
				if ((Flags & ~1u) != 0)
				{
					return MakeError("table: a record of unknown flags");
				}
				if ((Flags & 1u) != 0)
				{
					if (At > Reader.Bytes.size() - 4 || Reader.U32(At) != Record.Count)
					{
						return MakeError("table: a record's count is not its entry's");
					}
					Record.First = At + 2 * Width;
					Record.bCounted = true;
				}
				if (Record.First > Reader.Bytes.size() || Record.Size == 0 ||
					(Reader.Bytes.size() - Record.First) / Record.Size < Record.Count)
				{
					return MakeError("table: a record runs past the file's end");
				}
				Records.push_back(Record);
			}
			return Records;
		}
	}

	TResult<FScoreTable> ReadScoreTable(std::span<const uint8> Bytes, EPlatform Platform)
	{
		const FConsoleReader Reader = ReaderFor(Bytes, Platform);
		const TResult<std::vector<FRecord>> Records = ReadRecords(Reader);
		if (!Records)
		{
			return Records.Error();
		}
		const std::vector<FRecord>& Parts = *Records;
		if (Parts.size() != 3 || Parts[0].Size != FScoreTable::Tallies * 4 || Parts[0].Count < FScoreTable::Levels + 1 ||
			Parts[1].Size != 16 || Parts[1].Count < FScoreTable::Levels || Parts[2].Size != 25 ||
			Parts[2].Count < FScoreTable::Levels * 5)
		{
			return MakeError("score table: not the score's three records");
		}
		FScoreTable Table;
		for (std::size_t Row = 0; Row < Parts[0].Count; ++Row)
		{
			std::array<float, FScoreTable::Tallies>& Weights = Table.Weights.emplace_back();
			for (std::size_t Tally = 0; Tally < FScoreTable::Tallies; ++Tally)
			{
				Weights[Tally] = Reader.F32(Parts[0].First + Row * Parts[0].Size + Tally * 4);
			}
		}
		for (std::size_t Row = 0; Row < Parts[1].Count; ++Row)
		{
			std::array<uint32, 4>& Thresholds = Table.Thresholds.emplace_back();
			for (std::size_t Grade = 0; Grade < 4; ++Grade)
			{
				Thresholds[Grade] = Reader.U32(Parts[1].First + Row * 16 + Grade * 4);
			}
		}
		for (std::size_t Row = 0; Row < Parts[2].Count; ++Row)
		{
			std::array<uint8, 25>& Rewards = Table.Rewards.emplace_back();
			const auto From = Bytes.begin() + static_cast<std::ptrdiff_t>(Parts[2].First + Row * 25);
			std::copy(From, From + 25, Rewards.begin());
		}
		return Table;
	}

	TResult<FExchangeTable> ReadExchangeTable(std::span<const uint8> Bytes, EPlatform Platform)
	{
		const FConsoleReader Reader = ReaderFor(Bytes, Platform);
		const TResult<std::vector<FRecord>> Records = ReadRecords(Reader);
		if (!Records)
		{
			return Records.Error();
		}
		FExchangeTable Table;
		for (const FRecord& Record : *Records)
		{
			if (Record.Size != 8 || !Record.bCounted || Record.Count == 0)
			{
				return MakeError("exchange table: a level's list is not one");
			}
			std::vector<FExchangeEntry>& Level = Table.Levels.emplace_back();
			for (std::size_t Index = 0; Index < Record.Count; ++Index)
			{
				const std::size_t At = Record.First + Index * 8;
				Level.push_back({Reader.U32(At), Bytes[At + 4], Bytes[At + 5], Bytes[At + 6]});
			}
		}
		return Table;
	}

	TResult<std::vector<std::pair<uint32, uint32>>> ReadSecondGameItems(std::span<const uint8> Bytes, EPlatform Platform)
	{
		if (Bytes.size() % 8 != 0)
		{
			return MakeError("second game items: not whole pairs");
		}
		const FConsoleReader Reader = ReaderFor(Bytes, Platform);
		std::vector<std::pair<uint32, uint32>> Pairs;
		for (std::size_t At = 0; At < Bytes.size(); At += 8)
		{
			Pairs.emplace_back(Reader.U32(At), Reader.U32(At + 4));
		}
		return Pairs;
	}

	TResult<std::vector<std::array<FMandraDraw, 5>>> ReadMandraTable(std::span<const uint8> Bytes)
	{
		if (Bytes.size() % 15 != 0)
		{
			return MakeError("Mandragora table: not whole records");
		}
		std::vector<std::array<FMandraDraw, 5>> Records(Bytes.size() / 15);
		for (std::size_t Index = 0; Index < Bytes.size() / 3; ++Index)
		{
			Records[Index / 5][Index % 5] = {Bytes[Index * 3], Bytes[Index * 3 + 1], Bytes[Index * 3 + 2]};
		}
		return Records;
	}

	TResult<std::vector<std::array<FRoundInfoEntry, 9>>> ReadRoundInfo(std::span<const uint8> Bytes, EPlatform Platform)
	{
		constexpr std::size_t RecordSize = 9 * 8;
		if (Bytes.size() % RecordSize != 0)
		{
			return MakeError("round list: not whole records");
		}
		const FConsoleReader Reader = ReaderFor(Bytes, Platform);
		std::vector<std::array<FRoundInfoEntry, 9>> Records(Bytes.size() / RecordSize);
		for (std::size_t Index = 0; Index < Bytes.size() / 8; ++Index)
		{
			const std::size_t At = Index * 8;
			Records[Index / 9][Index % 9] = {Reader.U32(At), Reader.U16(At + 4), Reader.U16(At + 6)};
		}
		return Records;
	}

	TResult<std::vector<FMapArea>> ReadMapAreas(std::span<const uint8> Bytes, EPlatform Platform)
	{
		constexpr std::size_t AreaSize = 32;
		if (Bytes.size() < 0x14 || Bytes[0] != 'M' || Bytes[1] != 'P' || Bytes[2] != 'D' || Bytes[3] != 0)
		{
			return MakeError("map areas: not an MPD file");
		}
		const FConsoleReader Reader = ReaderFor(Bytes, Platform);
		const std::size_t Body = LittleEndian::ReadU32(Bytes, 4);
		const std::size_t Header = LittleEndian::ReadU32(Bytes, 8);
		const std::size_t Count = Reader.U32(0x10);
		if (Header < 0x14 || Header > Bytes.size() || Bytes.size() - Header != Body || Count > Body / AreaSize)
		{
			return MakeError("map areas: its areas do not fit");
		}
		std::vector<FMapArea> Areas;
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			const std::size_t At = Header + Index * AreaSize;
			FMapArea& Area = Areas.emplace_back();
			Area.Index = Reader.U32(At);
			Area.TextureIndex = Reader.U16(At + 4);
			Area.Orientation = Reader.U16(At + 6);
			for (std::size_t Corner = 0; Corner < 4; ++Corner)
			{
				Area.Corners[Corner] = Reader.F32(At + 8 + Corner * 4);
				Area.Picture[Corner] = Reader.U16(At + 24 + Corner * 2);
			}
		}
		return Areas;
	}
}

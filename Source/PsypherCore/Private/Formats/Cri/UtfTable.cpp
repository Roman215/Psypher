#include "Formats/Cri/UtfTable.h"

#include "Foundation/BigEndian.h"

#include <algorithm>
#include <bit>

namespace Psypher::Cri
{
	namespace
	{
		constexpr uint8 Signature[4] = {'@', 'U', 'T', 'F'};
		constexpr std::size_t HeaderSize = 0x20;
		/** Offsets inside the table count from here, past the signature and the size. */
		constexpr std::size_t Base = 8;

		constexpr uint8 Constant = 0x20;
		constexpr uint8 PerRow = 0x40;

		enum EType : uint8
		{
			U8 = 0x0, S8 = 0x1, U16 = 0x2, S16 = 0x3, U32 = 0x4, S32 = 0x5, U64 = 0x6, S64 = 0x7,
			Float = 0x8, Double = 0x9, String = 0xA, Data = 0xB, Guid = 0xC,
		};

		std::optional<std::size_t> TypeSize(uint8 Type)
		{
			switch (Type)
			{
			case U8: case S8: return 1;
			case U16: case S16: return 2;
			case U32: case S32: case Float: case String: return 4;
			case U64: case S64: case Double: case Data: return 8;
			case Guid: return 16;
			default: return std::nullopt;
			}
		}

		/** CRI's mask: each byte XORed with the low byte of a multiplicative stream that starts at the table. */
		void Unmask(std::span<uint8> Bytes)
		{
			uint32 Key = 0x655F;
			for (uint8& Byte : Bytes)
			{
				Byte ^= static_cast<uint8>(Key);
				Key = (Key * 0x4115) & 0xFFFF;
			}
		}

		bool IsSigned(std::span<const uint8> Bytes)
		{
			return Bytes.size() >= 4 && std::equal(Bytes.begin(), Bytes.begin() + 4, Signature);
		}
	}

	std::optional<std::size_t> FUtfTable::StoredSize(std::span<const uint8> Bytes)
	{
		if (Bytes.size() < Base)
		{
			return std::nullopt;
		}
		std::vector<uint8> Head(Bytes.begin(), Bytes.begin() + Base);
		if (!IsSigned(Head))
		{
			Unmask(Head);
			if (!IsSigned(Head))
			{
				return std::nullopt;
			}
		}
		return Base + BigEndian::ReadU32(Head, 4);
	}

	TResult<FUtfTable> FUtfTable::Parse(std::span<const uint8> Bytes)
	{
		const std::optional<std::size_t> Size = StoredSize(Bytes);
		if (!Size || *Size < HeaderSize || *Size > Bytes.size())
		{
			return MakeError("not a CRI table, or a table cut short");
		}
		FUtfTable Table;
		Table.Bytes.assign(Bytes.begin(), Bytes.begin() + static_cast<std::ptrdiff_t>(*Size));
		if (!IsSigned(Table.Bytes))
		{
			Unmask(Table.Bytes);
		}
		const std::span<const uint8> Raw(Table.Bytes);
		if (Raw.size() < HeaderSize)
		{
			return MakeError("a CRI table too small for its header");
		}
		Table.RowsOffset = Base + BigEndian::ReadU16(Raw, 0x0A);
		Table.StringsOffset = Base + BigEndian::ReadU32(Raw, 0x0C);
		Table.DataOffset = Base + BigEndian::ReadU32(Raw, 0x10);
		const std::size_t ColumnCount = BigEndian::ReadU16(Raw, 0x18);
		Table.RowWidth = BigEndian::ReadU16(Raw, 0x1A);
		Table.Rows = BigEndian::ReadU32(Raw, 0x1C);
		if (Table.StringsOffset > Raw.size() || Table.DataOffset > Raw.size()
			|| Table.RowsOffset + Table.RowWidth * Table.Rows > Raw.size())
		{
			return MakeError("a CRI table whose parts lie outside it");
		}
		Table.TableName = std::string(Table.StringAt(BigEndian::ReadU32(Raw, 0x14)));

		std::size_t Cursor = HeaderSize;
		std::size_t RowCursor = 0;
		for (std::size_t Index = 0; Index < ColumnCount; ++Index)
		{
			if (Cursor + 5 > Raw.size())
			{
				return MakeError("a CRI table's columns run past its end");
			}
			FColumn Column;
			Column.Storage = Raw[Cursor] & 0xF0;
			Column.Type = Raw[Cursor] & 0x0F;
			Column.Name = std::string(Table.StringAt(BigEndian::ReadU32(Raw, Cursor + 1)));
			Cursor += 5;
			const std::optional<std::size_t> Width = TypeSize(Column.Type);
			if (!Width)
			{
				return MakeError("a CRI table column of unknown type");
			}
			if (Column.Storage & Constant)
			{
				Column.Offset = Cursor;
				Cursor += *Width;
			}
			else if (Column.Storage & PerRow)
			{
				Column.Offset = RowCursor;
				RowCursor += *Width;
			}
			Table.Columns.push_back(std::move(Column));
		}
		if (Cursor > Raw.size() || RowCursor > Table.RowWidth)
		{
			return MakeError("a CRI table whose columns do not fit it");
		}
		return Table;
	}

	std::string_view FUtfTable::StringAt(uint32 Offset) const
	{
		const std::size_t Start = StringsOffset + Offset;
		if (Start >= Bytes.size())
		{
			return {};
		}
		const auto End = std::find(Bytes.begin() + static_cast<std::ptrdiff_t>(Start), Bytes.end(), uint8{0});
		return std::string_view(reinterpret_cast<const char*>(Bytes.data() + Start),
			static_cast<std::size_t>(End - Bytes.begin()) - Start);
	}

	const FUtfTable::FColumn* FUtfTable::FindColumn(std::string_view Column) const
	{
		const auto Found = std::find_if(Columns.begin(), Columns.end(), [Column](const FColumn& C) { return C.Name == Column; });
		return Found == Columns.end() ? nullptr : &*Found;
	}

	bool FUtfTable::HasColumn(std::string_view Column) const
	{
		return FindColumn(Column) != nullptr;
	}

	std::optional<std::size_t> FUtfTable::ValueOffset(std::size_t Row, const FColumn& Column) const
	{
		if (Row >= Rows)
		{
			return std::nullopt;
		}
		if (Column.Storage & Constant)
		{
			return Column.Offset;
		}
		if (Column.Storage & PerRow)
		{
			return RowsOffset + Row * RowWidth + Column.Offset;
		}
		return std::nullopt;
	}

	std::optional<uint64> FUtfTable::Integer(std::size_t Row, std::string_view Name) const
	{
		const FColumn* Column = FindColumn(Name);
		if (Column == nullptr)
		{
			return std::nullopt;
		}
		const std::optional<std::size_t> At = ValueOffset(Row, *Column);
		if (!At)
		{
			return std::nullopt;
		}
		const std::span<const uint8> Raw(Bytes);
		switch (Column->Type)
		{
		case U8: case S8: return Raw[*At];
		case U16: case S16: return BigEndian::ReadU16(Raw, *At);
		case U32: case S32: return BigEndian::ReadU32(Raw, *At);
		case U64: case S64: return static_cast<uint64>(BigEndian::ReadU32(Raw, *At)) << 32 | BigEndian::ReadU32(Raw, *At + 4);
		default: return std::nullopt;
		}
	}

	std::optional<float> FUtfTable::Float(std::size_t Row, std::string_view Name) const
	{
		const FColumn* Column = FindColumn(Name);
		if (Column == nullptr || Column->Type != EType::Float)
		{
			return std::nullopt;
		}
		const std::optional<std::size_t> At = ValueOffset(Row, *Column);
		if (!At)
		{
			return std::nullopt;
		}
		return std::bit_cast<float>(BigEndian::ReadU32(Bytes, *At));
	}

	std::optional<std::string_view> FUtfTable::Text(std::size_t Row, std::string_view Name) const
	{
		const FColumn* Column = FindColumn(Name);
		if (Column == nullptr || Column->Type != String)
		{
			return std::nullopt;
		}
		const std::optional<std::size_t> At = ValueOffset(Row, *Column);
		if (!At)
		{
			return std::nullopt;
		}
		return StringAt(BigEndian::ReadU32(Bytes, *At));
	}

	std::optional<std::span<const uint8>> FUtfTable::Data(std::size_t Row, std::string_view Name) const
	{
		const FColumn* Column = FindColumn(Name);
		if (Column == nullptr || Column->Type != EType::Data)
		{
			return std::nullopt;
		}
		const std::optional<std::size_t> At = ValueOffset(Row, *Column);
		if (!At)
		{
			return std::nullopt;
		}
		const std::size_t Start = DataOffset + BigEndian::ReadU32(Bytes, *At);
		const std::size_t Size = BigEndian::ReadU32(Bytes, *At + 4);
		if (Start + Size > Bytes.size())
		{
			return std::nullopt;
		}
		return std::span<const uint8>(Bytes).subspan(Start, Size);
	}
}

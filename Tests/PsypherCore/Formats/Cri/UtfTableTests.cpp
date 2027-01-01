#include "Formats/Cri/UtfTable.h"

#include "Foundation/BigEndian.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;

namespace
{
	/**
	 * A table named "Files" with three columns: "Version", a constant 16-bit 7; "Name", a string in each row; "Size", a
	 * 32-bit value in each row. Two rows: ("a.ftx", 10) and ("b.mbs", 20).
	 */
	std::vector<uint8> SampleTable()
	{
		const std::string Strings = std::string("Files\0Version\0Name\0Size\0a.ftx\0b.mbs\0", 37);
		std::vector<uint8> Schema;
		auto Column = [&Schema](uint8 FlagsType, uint32 NameAt) {
			Schema.push_back(FlagsType);
			for (int Shift = 24; Shift >= 0; Shift -= 8)
			{
				Schema.push_back(static_cast<uint8>(NameAt >> Shift));
			}
		};
		Column(0x32, 6);
		Schema.push_back(0x00);
		Schema.push_back(0x07);
		Column(0x5A, 14);
		Column(0x54, 19);
		const std::vector<uint8> Rows{0, 0, 0, 24, 0, 0, 0, 10, 0, 0, 0, 30, 0, 0, 0, 20};

		const std::size_t RowsAt = 0x20 + Schema.size();
		const std::size_t StringsAt = RowsAt + Rows.size();
		const std::size_t DataAt = StringsAt + Strings.size();
		std::vector<uint8> Table(DataAt);
		std::copy(Schema.begin(), Schema.end(), Table.begin() + 0x20);
		std::copy(Rows.begin(), Rows.end(), Table.begin() + static_cast<std::ptrdiff_t>(RowsAt));
		std::copy(Strings.begin(), Strings.end(), Table.begin() + static_cast<std::ptrdiff_t>(StringsAt));
		Table[0] = '@';
		Table[1] = 'U';
		Table[2] = 'T';
		Table[3] = 'F';
		BigEndian::WriteU32(Table, 4, static_cast<uint32>(DataAt - 8));
		BigEndian::WriteU16(Table, 8, 1);
		BigEndian::WriteU16(Table, 0x0A, static_cast<uint16>(RowsAt - 8));
		BigEndian::WriteU32(Table, 0x0C, static_cast<uint32>(StringsAt - 8));
		BigEndian::WriteU32(Table, 0x10, static_cast<uint32>(DataAt - 8));
		BigEndian::WriteU32(Table, 0x14, 0);
		BigEndian::WriteU16(Table, 0x18, 3);
		BigEndian::WriteU16(Table, 0x1A, 8);
		BigEndian::WriteU32(Table, 0x1C, 2);
		return Table;
	}

	std::vector<uint8> Masked(std::vector<uint8> Bytes)
	{
		uint32 Key = 0x655F;
		for (uint8& Byte : Bytes)
		{
			Byte ^= static_cast<uint8>(Key);
			Key = (Key * 0x4115) & 0xFFFF;
		}
		return Bytes;
	}

	void CheckSample(const FUtfTable& Table)
	{
		CHECK(Table.Name() == "Files");
		CHECK(Table.RowCount() == 2);
		CHECK(Table.Integer(0, "Version") == 7u);
		CHECK(Table.Integer(1, "Version") == 7u);
		CHECK(Table.Text(0, "Name") == "a.ftx");
		CHECK(Table.Text(1, "Name") == "b.mbs");
		CHECK(Table.Integer(0, "Size") == 10u);
		CHECK(Table.Integer(1, "Size") == 20u);
		CHECK_FALSE(Table.Integer(0, "Missing").has_value());
		CHECK_FALSE(Table.Integer(2, "Size").has_value());
		CHECK_FALSE(Table.Integer(0, "Name").has_value());
	}
}

TEST_CASE("A CRI table reads its constants, strings and each row's values", "[Formats][Cri]")
{
	const std::vector<uint8> Bytes = SampleTable();
	TResult<FUtfTable> Table = FUtfTable::Parse(Bytes);
	REQUIRE(Table);
	CheckSample(*Table);
	CHECK(FUtfTable::StoredSize(Bytes) == Bytes.size());
}

TEST_CASE("A masked CRI table reads the same as a plain one", "[Formats][Cri]")
{
	const std::vector<uint8> Bytes = Masked(SampleTable());
	REQUIRE(Bytes[0] != '@');
	TResult<FUtfTable> Table = FUtfTable::Parse(Bytes);
	REQUIRE(Table);
	CheckSample(*Table);
}

TEST_CASE("A CRI table cut short is refused", "[Formats][Cri]")
{
	std::vector<uint8> Bytes = SampleTable();
	Bytes.resize(Bytes.size() - 4);
	CHECK_FALSE(FUtfTable::Parse(Bytes));
	CHECK_FALSE(FUtfTable::Parse(std::vector<uint8>{'C', 'P', 'K', ' '}));
}

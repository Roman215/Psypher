#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::Cri
{
	/**
	 * One of the typed tables CRI's middleware keeps its archives' headers and tables of contents in: named columns, each
	 * holding nothing, one value for every row, or a value in each row. Big-endian whatever the console; a table may be
	 * masked by CRI's byte stream, and is unmasked when parsed.
	 */
	class FUtfTable
	{
	public:
		/** Parses the table at the start of Bytes, masked or not. */
		PSYPHERCORE_API static TResult<FUtfTable> Parse(std::span<const uint8> Bytes);

		/** The table's size as stored, from its signature through its last byte. */
		PSYPHERCORE_API static std::optional<std::size_t> StoredSize(std::span<const uint8> Bytes);

		std::string_view Name() const { return TableName; }
		std::size_t RowCount() const { return Rows; }
		PSYPHERCORE_API bool HasColumn(std::string_view Column) const;

		/** A column's integer value in a row: none when the column is absent, holds no value or is not an integer. */
		PSYPHERCORE_API std::optional<uint64> Integer(std::size_t Row, std::string_view Column) const;
		/** A column's single-precision value in a row: none when the column is absent, holds no value or is not one. */
		PSYPHERCORE_API std::optional<float> Float(std::size_t Row, std::string_view Column) const;
		PSYPHERCORE_API std::optional<std::string_view> Text(std::size_t Row, std::string_view Column) const;
		PSYPHERCORE_API std::optional<std::span<const uint8>> Data(std::size_t Row, std::string_view Column) const;

	private:
		struct FColumn
		{
			std::string Name;
			uint8 Storage = 0;
			uint8 Type = 0;
			/** Where the column's value is: in the schema for a constant, else from the row's start. */
			std::size_t Offset = 0;
		};

		FUtfTable() = default;
		const FColumn* FindColumn(std::string_view Column) const;
		std::optional<std::size_t> ValueOffset(std::size_t Row, const FColumn& Column) const;
		std::string_view StringAt(uint32 Offset) const;

		std::vector<uint8> Bytes;
		std::vector<FColumn> Columns;
		std::string TableName;
		std::size_t RowsOffset = 0;
		std::size_t RowWidth = 0;
		std::size_t Rows = 0;
		std::size_t StringsOffset = 0;
		std::size_t DataOffset = 0;
	};
}

#pragma once

#include "Formats/Cri/UtfTable.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace Psypher::Cri
{
	/**
	 * The tables of a file whose header (@UTF, one row) holds its other tables in columns, as CRI's sound files do, read
	 * with every column they need: a missing column, or a table that does not parse, marks the file damaged.
	 */
	class FHeaderTables
	{
	public:
		explicit FHeaderTables(const FUtfTable& InHeader) : Header(InHeader) {}

		/** The table in a column of the header; none when the column is empty (or damaged, which is marked). */
		std::optional<FUtfTable> Table(std::string_view Column)
		{
			const std::optional<std::span<const uint8>> Bytes = Header.Data(0, Column);
			if (!Bytes || Bytes->empty())
			{
				return std::nullopt;
			}
			TResult<FUtfTable> Table = FUtfTable::Parse(*Bytes);
			if (!Table)
			{
				bDamaged = true;
				return std::nullopt;
			}
			return std::move(*Table);
		}

		uint64 Integer(const FUtfTable& Table, std::size_t Row, std::string_view Column)
		{
			const std::optional<uint64> Value = Table.Integer(Row, Column);
			bDamaged |= !Value;
			return Value.value_or(0);
		}

		float Float(const FUtfTable& Table, std::size_t Row, std::string_view Column)
		{
			const std::optional<float> Value = Table.Float(Row, Column);
			bDamaged |= !Value;
			return Value.value_or(0.0f);
		}

		std::string Text(const FUtfTable& Table, std::size_t Row, std::string_view Column)
		{
			const std::optional<std::string_view> Value = Table.Text(Row, Column);
			bDamaged |= !Value;
			return std::string(Value.value_or(""));
		}

		std::span<const uint8> Data(const FUtfTable& Table, std::size_t Row, std::string_view Column)
		{
			const std::optional<std::span<const uint8>> Value = Table.Data(Row, Column);
			bDamaged |= !Value;
			return Value.value_or(std::span<const uint8>{});
		}

		bool bDamaged = false;

	private:
		const FUtfTable& Header;
	};
}

#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <memory>
#include <string_view>
#include <vector>

namespace Psypher::Tests
{
	/** Bytes in memory read as a file's. */
	class FMemorySource final : public IByteSource
	{
	public:
		explicit FMemorySource(std::vector<uint8> InBytes) : Bytes(std::move(InBytes)) {}

		uint64 Size() const override { return Bytes.size(); }

		std::optional<FError> Read(uint64 Offset, std::span<uint8> Into) const override
		{
			if (Bytes.size() < Offset || Bytes.size() - Offset < Into.size())
			{
				return MakeError("past the end");
			}
			std::copy_n(Bytes.begin() + static_cast<std::ptrdiff_t>(Offset), Into.size(), Into.begin());
			return std::nullopt;
		}

	private:
		std::vector<uint8> Bytes;
	};

	/** A small disc image put together by hand: its root folder at sector 18, whatever else where it is put. */
	struct FDiscBuilder
	{
		static constexpr std::size_t Sector = 0x800, Root = 18;
		static constexpr uint8 Folder = 2, GoesOn = 0x80;
		std::vector<uint8> Bytes;

		explicit FDiscBuilder(std::size_t Sectors) : Bytes(Sectors * Sector)
		{
			constexpr std::string_view Mark("\1CD001", 6);
			std::copy(Mark.begin(), Mark.end(), Bytes.begin() + 16 * Sector);
			Record(16 * Sector + 156, std::string_view("\0", 1), Root, Sector, Folder);
			Begin(Root, Root);
		}

		/** A folder's sector with the entries every folder begins with: itself and the one above. */
		void Begin(std::size_t At, std::size_t Above)
		{
			Next = At * Sector;
			Add(std::string_view("\0", 1), At, Sector, Folder);
			Add(std::string_view("\1", 1), Above, Sector, Folder);
		}

		/** An entry more in the folder begun last. */
		void Add(std::string_view Name, std::size_t At, std::size_t Size, uint8 Flags = 0) { Next = Record(Next, Name, At, Size, Flags); }

		void Put(std::size_t At, std::string_view Text) { std::copy(Text.begin(), Text.end(), Bytes.begin() + static_cast<std::ptrdiff_t>(At * Sector)); }

	private:
		std::size_t Record(std::size_t Place, std::string_view Name, std::size_t At, std::size_t Size, uint8 Flags)
		{
			const std::size_t Length = (33 + Name.size() + 1) & ~std::size_t{1};
			Bytes[Place] = static_cast<uint8>(Length);
			LittleEndian::WriteU32(Bytes, Place + 2, static_cast<uint32>(At));
			LittleEndian::WriteU32(Bytes, Place + 10, static_cast<uint32>(Size));
			Bytes[Place + 25] = Flags;
			Bytes[Place + 32] = static_cast<uint8>(Name.size());
			std::copy(Name.begin(), Name.end(), Bytes.begin() + static_cast<std::ptrdiff_t>(Place + 33));
			return Place + Length;
		}

		std::size_t Next = 0;
	};
}

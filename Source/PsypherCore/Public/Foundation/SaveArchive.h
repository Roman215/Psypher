#pragma once

#include "Foundation/Types.h"

#include <array>
#include <bit>
#include <bitset>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace Psypher
{
	/**
	 * The bytes of something kept, written and read by one and the same list of its fields: each is written as it is, or
	 * read into, the lowest byte first. Once a read has gone past the end, or met a value that cannot be, it has failed and
	 * changes nothing more.
	 */
	class FSaveArchive
	{
	public:
		/** To write. */
		FSaveArchive() = default;
		/** To read. */
		explicit FSaveArchive(std::span<const uint8> Bytes) : In(Bytes), bReads(true) {}

		bool Reads() const { return bReads; }
		bool Failed() const { return bFailed; }
		void Fail() { bFailed = true; }
		/** All of it has been read, and none of it failed. */
		bool IsThrough() const { return !bFailed && At == In.size(); }
		std::vector<uint8> TakeWritten() { return std::move(Out); }

		template <typename T>
			requires(std::is_arithmetic_v<T> || std::is_enum_v<T>)
		void Value(T& Field)
		{
			using FBits = std::conditional_t<sizeof(T) == 1, uint8, std::conditional_t<sizeof(T) == 2, uint16,
				std::conditional_t<sizeof(T) == 4, uint32, uint64>>>;
			if constexpr (std::is_same_v<T, bool>)
			{
				uint8 Byte = Field ? 1 : 0;
				Within(Byte, uint8{0}, uint8{1});
				Field = Byte != 0;
			}
			else
			{
				FBits Bits = std::bit_cast<FBits>(Field);
				if (!bReads)
				{
					for (std::size_t Byte = 0; Byte < sizeof(T); ++Byte)
					{
						Out.push_back(static_cast<uint8>(static_cast<uint64>(Bits) >> (Byte * 8)));
					}
					return;
				}
				if (bFailed || In.size() - At < sizeof(T))
				{
					bFailed = true;
					return;
				}
				uint64 Read = 0;
				for (std::size_t Byte = 0; Byte < sizeof(T); ++Byte)
				{
					Read |= static_cast<uint64>(In[At++]) << (Byte * 8);
				}
				Bits = static_cast<FBits>(Read);
				Field = std::bit_cast<T>(Bits);
			}
		}
		/** A value that has to lie between two. */
		template <typename T>
		void Within(T& Field, T Least, T Most)
		{
			T Found = Field;
			Value(Found);
			if (bReads && (Found < Least || Most < Found))
			{
				bFailed = true;
			}
			if (!bFailed)
			{
				Field = Found;
			}
		}
		/** A place in a list, or a count, below a most. */
		void Index(std::size_t& Field, std::size_t Most)
		{
			uint32 Found = static_cast<uint32>(Field);
			Within(Found, 0u, static_cast<uint32>(Most));
			Field = bFailed ? Field : Found;
		}
		template <typename T, std::size_t Count>
		void Value(std::array<T, Count>& Fields)
		{
			for (T& Field : Fields)
			{
				Value(Field);
			}
		}
		template <std::size_t Count>
		void Value(std::bitset<Count>& Flags)
		{
			for (std::size_t First = 0; First < Count; First += 8)
			{
				uint8 Byte = 0;
				for (std::size_t Bit = First; Bit < Count && Bit < First + 8; ++Bit)
				{
					Byte = static_cast<uint8>(Byte | (Flags.test(Bit) ? 1u << (Bit - First) : 0u));
				}
				Value(Byte);
				if (bReads && Count - First < 8 && Byte >> (Count - First) != 0)
				{
					bFailed = true;
				}
				for (std::size_t Bit = First; bReads && !bFailed && Bit < Count && Bit < First + 8; ++Bit)
				{
					Flags.set(Bit, (Byte >> (Bit - First) & 1) != 0);
				}
			}
		}
		/** A list of at most so many, each by what is given for it. */
		template <typename TList, typename TEach>
		void List(TList& Entries, std::size_t Most, TEach&& Each)
		{
			std::size_t Count = Entries.size();
			Index(Count, Most);
			if (bReads)
			{
				Entries.clear();
				Entries.resize(bFailed ? 0 : Count);
			}
			for (auto& Entry : Entries)
			{
				Each(Entry);
			}
		}
		template <typename T, typename TEach>
		void Maybe(std::optional<T>& Field, TEach&& Each)
		{
			bool bThere = Field.has_value();
			Value(bThere);
			if (bReads)
			{
				Field = bThere && !bFailed ? std::optional<T>(std::in_place) : std::nullopt;
			}
			if (Field)
			{
				Each(*Field);
			}
		}

	private:
		std::vector<uint8> Out;
		std::span<const uint8> In;
		std::size_t At = 0;
		bool bReads = false, bFailed = false;
	};
}

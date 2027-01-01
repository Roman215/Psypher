#include "Formats/Inflate.h"

#include "DeflateTables.h"
#include "Foundation/BigEndian.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace Psypher
{
	using namespace DeflateTables;

	namespace
	{
		constexpr int32 MostBits = 15;
		/** Codes this long or shorter are decoded by one table lookup; longer ones bit by bit. */
		constexpr int32 FastBits = 10;
		constexpr int32 LiteralCodes = 288;
		constexpr int32 DistanceCodes = 30;

		/**
		 * A canonical Huffman code: how many codes each length has and the symbols in code order, for the slow walk;
		 * and for the short codes, a table indexed by the next bits as they arrive (a code's bits reversed), each entry
		 * its length above 12 bits and its symbol below, or 0 where no short code begins.
		 */
		struct FCode
		{
			std::array<uint16, MostBits + 1> Counts{};
			std::array<uint16, LiteralCodes> Symbols{};
			std::array<uint16, 1 << FastBits> Fast{};
		};

		bool BuildCode(FCode& Code, std::span<const uint8> Lengths)
		{
			Code.Counts.fill(0);
			for (const uint8 Length : Lengths)
			{
				++Code.Counts[Length];
			}
			Code.Counts[0] = 0;
			std::array<uint16, MostBits + 2> Offsets{};
			int32 Left = 1;
			for (int32 Length = 1; Length <= MostBits; ++Length)
			{
				Left = (Left << 1) - Code.Counts[static_cast<std::size_t>(Length)];
				if (Left < 0)
				{
					return false;
				}
				Offsets[static_cast<std::size_t>(Length + 1)] = static_cast<uint16>(Offsets[static_cast<std::size_t>(Length)] + Code.Counts[static_cast<std::size_t>(Length)]);
			}
			for (std::size_t Symbol = 0; Symbol < Lengths.size(); ++Symbol)
			{
				if (Lengths[Symbol] != 0)
				{
					Code.Symbols[Offsets[Lengths[Symbol]]++] = static_cast<uint16>(Symbol);
				}
			}
			Code.Fast.fill(0);
			uint32 Next = 0;
			std::size_t Index = 0;
			for (int32 Length = 1; Length <= FastBits; ++Length)
			{
				for (uint16 Count = 0; Count < Code.Counts[static_cast<std::size_t>(Length)]; ++Count, ++Index, ++Next)
				{
					const uint16 Entry = static_cast<uint16>(Length << 12 | Code.Symbols[Index]);
					for (uint32 Fill = Reverse(Next, Length); Fill < Code.Fast.size(); Fill += 1u << Length)
					{
						Code.Fast[Fill] = Entry;
					}
				}
				Next <<= 1;
			}
			return true;
		}

		class FInflater
		{
		public:
			FInflater(std::span<const uint8> InInput, std::span<uint8> InOutput) : Input(InInput), Output(InOutput) {}
			/** Into bytes that grow as they are needed. */
			FInflater(std::span<const uint8> InInput, std::vector<uint8>& InGrown, std::size_t InAtMost)
				: Input(InInput), Output(InGrown), Grown(&InGrown), AtMost(InAtMost) {}

			bool Run()
			{
				bool bLast = false;
				while (!bLast)
				{
					bLast = Bits(1) == 1;
					const uint32 Kind = Bits(2);
					const bool bDone = Kind == 0 ? Stored() : Kind == 1 ? Fixed() : Kind == 2 ? Dynamic() : false;
					if (!bDone || bDamaged)
					{
						return false;
					}
				}
				if (Grown != nullptr)
				{
					Grown->resize(Written);
					return true;
				}
				return Written == Output.size();
			}

			/** Where the compressed data ended: the first whole byte after it. */
			std::size_t End() const { return At - static_cast<std::size_t>(Count / 8); }

		private:
			bool HasRoom(std::size_t Bytes)
			{
				if (Bytes <= Output.size() - Written)
				{
					return true;
				}
				if (Grown == nullptr || AtMost - Written < Bytes)
				{
					return false;
				}
				Grown->resize(std::min(AtMost, std::max(Output.size() * 2, Written + Bytes)));
				Output = *Grown;
				return true;
			}

			void Refill()
			{
				while (Count <= 56 && At < Input.size())
				{
					Buffer |= static_cast<uint64>(Input[At++]) << Count;
					Count += 8;
				}
			}

			uint32 Bits(int32 Wanted)
			{
				if (Count < Wanted)
				{
					Refill();
					if (Count < Wanted)
					{
						bDamaged = true;
						return 0;
					}
				}
				const uint32 Value = static_cast<uint32>(Buffer & ((uint64{1} << Wanted) - 1));
				Buffer >>= Wanted;
				Count -= Wanted;
				return Value;
			}

			int32 Decode(const FCode& Code)
			{
				Refill();
				const uint16 Entry = Code.Fast[static_cast<std::size_t>(Buffer & ((1u << FastBits) - 1))];
				if (Entry != 0 && (Entry >> 12) <= Count)
				{
					Buffer >>= Entry >> 12;
					Count -= Entry >> 12;
					return Entry & 0x0FFF;
				}
				int32 First = 0;
				int32 Index = 0;
				int32 Value = 0;
				for (int32 Length = 1; Length <= MostBits; ++Length)
				{
					Value |= static_cast<int32>(Bits(1));
					const int32 OfLength = Code.Counts[static_cast<std::size_t>(Length)];
					if (Value - OfLength < First)
					{
						return Code.Symbols[static_cast<std::size_t>(Index + Value - First)];
					}
					Index += OfLength;
					First = (First + OfLength) << 1;
					Value <<= 1;
				}
				bDamaged = true;
				return -1;
			}

			bool Stored()
			{
				// A stored block's length starts at the next whole byte.
				Bits(Count % 8);
				const uint32 Length = Bits(16);
				const uint32 Check = Bits(16);
				if (bDamaged || (Length ^ 0xFFFF) != Check || !HasRoom(Length))
				{
					return false;
				}
				uint32 Copied = 0;
				for (; Copied < Length && Count >= 8; ++Copied)
				{
					Output[Written++] = static_cast<uint8>(Bits(8));
				}
				const std::size_t Rest = Length - Copied;
				if (Rest > Input.size() - At)
				{
					return false;
				}
				std::memcpy(Output.data() + Written, Input.data() + At, Rest);
				Written += Rest;
				At += Rest;
				return true;
			}

			bool Fixed()
			{
				std::array<uint8, LiteralCodes + DistanceCodes> Lengths{};
				for (std::size_t Symbol = 0; Symbol < LiteralCodes; ++Symbol)
				{
					Lengths[Symbol] = Symbol < 144 ? 8 : Symbol < 256 ? 9 : Symbol < 280 ? 7 : 8;
				}
				std::fill(Lengths.begin() + LiteralCodes, Lengths.end(), uint8{5});
				BuildCode(Literals, std::span(Lengths).first(LiteralCodes));
				BuildCode(Distances, std::span(Lengths).subspan(LiteralCodes));
				return Codes();
			}

			bool Dynamic()
			{
				const int32 LiteralCount = static_cast<int32>(Bits(5)) + 257;
				const int32 DistanceCount = static_cast<int32>(Bits(5)) + 1;
				const int32 LengthCount = static_cast<int32>(Bits(4)) + 4;
				if (LiteralCount > 286 || DistanceCount > DistanceCodes)
				{
					return false;
				}
				std::array<uint8, 19> LengthLengths{};
				for (int32 Index = 0; Index < LengthCount; ++Index)
				{
					LengthLengths[LengthOrder[static_cast<std::size_t>(Index)]] = static_cast<uint8>(Bits(3));
				}
				FCode& LengthCode = Literals;
				if (!BuildCode(LengthCode, LengthLengths))
				{
					return false;
				}
				std::array<uint8, 286 + DistanceCodes> Lengths{};
				const int32 Total = LiteralCount + DistanceCount;
				int32 Filled = 0;
				while (Filled < Total && !bDamaged)
				{
					const int32 Symbol = Decode(LengthCode);
					if (Symbol < 0)
					{
						return false;
					}
					if (Symbol < 16)
					{
						Lengths[static_cast<std::size_t>(Filled++)] = static_cast<uint8>(Symbol);
						continue;
					}
					if (Symbol == 16 && Filled == 0)
					{
						return false;
					}
					const uint8 Repeated = Symbol == 16 ? Lengths[static_cast<std::size_t>(Filled - 1)] : 0;
					const int32 Times = static_cast<int32>(Symbol == 16 ? 3 + Bits(2) : Symbol == 17 ? 3 + Bits(3) : 11 + Bits(7));
					if (Filled + Times > Total)
					{
						return false;
					}
					std::fill_n(Lengths.begin() + Filled, Times, Repeated);
					Filled += Times;
				}
				if (bDamaged)
				{
					return false;
				}
				const std::span<const uint8> All(Lengths);
				return BuildCode(Literals, All.first(static_cast<std::size_t>(LiteralCount)))
					&& BuildCode(Distances, All.subspan(static_cast<std::size_t>(LiteralCount), static_cast<std::size_t>(DistanceCount))) && Codes();
			}

			bool Codes()
			{
				while (!bDamaged)
				{
					const int32 Symbol = Decode(Literals);
					if (Symbol < 0)
					{
						return false;
					}
					if (Symbol < EndOfBlock)
					{
						if (!HasRoom(1))
						{
							return false;
						}
						Output[Written++] = static_cast<uint8>(Symbol);
						continue;
					}
					if (Symbol == EndOfBlock)
					{
						return true;
					}
					const std::size_t Length = static_cast<std::size_t>(Symbol - 257);
					if (Length >= LengthBase.size())
					{
						return false;
					}
					// A length's extra bits come before its distance's code.
					const std::size_t Copies = LengthBase[Length] + Bits(LengthExtra[Length]);
					const int32 DistanceSymbol = Decode(Distances);
					if (DistanceSymbol < 0 || DistanceSymbol >= DistanceCodes)
					{
						return false;
					}
					const std::size_t Back = DistanceBase[static_cast<std::size_t>(DistanceSymbol)] + Bits(DistanceExtra[static_cast<std::size_t>(DistanceSymbol)]);
					if (Back > Written || !HasRoom(Copies))
					{
						return false;
					}
					// The copy may overlap what it writes: byte by byte, as the format means it.
					for (std::size_t Copied = 0; Copied < Copies; ++Copied, ++Written)
					{
						Output[Written] = Output[Written - Back];
					}
				}
				return false;
			}

			std::span<const uint8> Input;
			std::span<uint8> Output;
			std::vector<uint8>* Grown = nullptr;
			std::size_t AtMost = 0;
			std::size_t At = 0;
			std::size_t Written = 0;
			uint64 Buffer = 0;
			int32 Count = 0;
			bool bDamaged = false;
			FCode Literals;
			FCode Distances;
		};
	}

	uint32 DeflateTables::Adler32(std::span<const uint8> Bytes)
	{
		constexpr uint32 Modulus = 65521;
		// The largest run whose sums cannot overflow before they are reduced.
		constexpr std::size_t Run = 5552;
		uint32 A = 1;
		uint32 B = 0;
		while (!Bytes.empty())
		{
			const std::size_t Take = std::min(Run, Bytes.size());
			for (const uint8 Byte : Bytes.first(Take))
			{
				A += Byte;
				B += A;
			}
			A %= Modulus;
			B %= Modulus;
			Bytes = Bytes.subspan(Take);
		}
		return B << 16 | A;
	}

	namespace
	{
		std::optional<FError> CheckHeader(std::span<const uint8> Stream)
		{
			constexpr uint8 DeflateMethod = 8;
			constexpr uint8 PresetDictionary = 0x20;
			if (Stream.size() < 6 || (Stream[0] & 0x0F) != DeflateMethod || (Stream[0] >> 4) > 7 || (Stream[0] << 8 | Stream[1]) % 31 != 0
				|| (Stream[1] & PresetDictionary) != 0)
			{
				return MakeError("compressed data without zlib's header");
			}
			return std::nullopt;
		}

		/** The data unpacked, checked by what follows its packed bytes. */
		std::optional<FError> Check(std::span<const uint8> Stream, std::size_t PackedEnd, std::span<const uint8> Unpacked)
		{
			const std::size_t End = 2 + PackedEnd;
			if (End + 4 > Stream.size() || BigEndian::ReadU32(Stream, End) != Adler32(Unpacked))
			{
				return MakeError("compressed data that unpacks wrongly");
			}
			return std::nullopt;
		}
	}

	std::optional<FError> Inflate(std::span<const uint8> Deflated, std::span<uint8> Into)
	{
		FInflater Inflater(Deflated, Into);
		if (!Inflater.Run())
		{
			return MakeError("compressed data that does not unpack");
		}
		return std::nullopt;
	}

	std::optional<FError> InflateZlib(std::span<const uint8> Stream, std::span<uint8> Into)
	{
		if (auto Failed = CheckHeader(Stream))
		{
			return Failed;
		}
		FInflater Inflater(Stream.subspan(2), Into);
		if (!Inflater.Run())
		{
			return MakeError("compressed data that does not unpack");
		}
		return Check(Stream, Inflater.End(), Into);
	}

	TResult<std::vector<uint8>> InflateZlib(std::span<const uint8> Stream, std::size_t AtMost)
	{
		if (auto Failed = CheckHeader(Stream))
		{
			return *Failed;
		}
		std::vector<uint8> Bytes;
		FInflater Inflater(Stream.subspan(2), Bytes, AtMost);
		if (!Inflater.Run())
		{
			return MakeError("compressed data that does not unpack");
		}
		if (auto Failed = Check(Stream, Inflater.End(), Bytes))
		{
			return *Failed;
		}
		return Bytes;
	}
}

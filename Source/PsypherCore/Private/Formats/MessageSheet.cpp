#include "Formats/MessageSheet.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <array>

namespace Psypher
{
	namespace
	{
		constexpr std::array<uint8, 4> Signature = {'F', 'M', 'S', 'B'};
		constexpr std::size_t HeaderSize = 0x20;
		constexpr std::size_t ClassicHeaderSize = 0x40;
		constexpr uint8 ByteStrings = 3;

		std::size_t PointerWidth(EPlatform Platform)
		{
			return Platform == EPlatform::PlayStation3 ? 4 : 8;
		}

		/** Count strings, each ended by a zero byte, from the start of Strings. */
		TResult<FMessageSheet> ReadStrings(std::span<const uint8> Strings, std::size_t Count)
		{
			FMessageSheet Sheet;
			Sheet.Messages.reserve(std::min(Count, Strings.size()));
			auto At = Strings.begin();
			for (std::size_t Index = 0; Index < Count; ++Index)
			{
				const auto End = std::find(At, Strings.end(), uint8{0});
				if (End == Strings.end())
				{
					return MakeError("message sheet: message " + std::to_string(Index) + " runs past its end");
				}
				Sheet.Messages.emplace_back(At, End);
				At = End + 1;
			}
			return Sheet;
		}
	}

	TResult<FMessageSheet> ReadClassicMessageSheet(std::span<const uint8> Bytes)
	{
		if (Bytes.size() < ClassicHeaderSize)
		{
			return MakeError("message sheet: too short for its header");
		}
		return ReadStrings(Bytes.subspan(ClassicHeaderSize), LittleEndian::ReadU32(Bytes, 0x10));
	}

	TResult<FMessageSheet> ReadMessageSheet(std::span<const uint8> Bytes, EPlatform Platform)
	{
		if (Bytes.size() < HeaderSize || !std::equal(Signature.begin(), Signature.end(), Bytes.begin()))
		{
			return MakeError("message sheet: not an FMSB file");
		}
		if (LittleEndian::ReadU32(Bytes, 8) != HeaderSize)
		{
			return MakeError("message sheet: an unknown header");
		}
		if (Bytes[0x18] != ByteStrings)
		{
			return MakeError("message sheet: an unknown encoding");
		}
		const std::size_t BodySize = LittleEndian::ReadU32(Bytes, 4);
		if (BodySize > Bytes.size() - HeaderSize)
		{
			return MakeError("message sheet: its body runs past its end");
		}
		const std::span<const uint8> Body = Bytes.subspan(0, HeaderSize + BodySize);
		const std::size_t Count = LittleEndian::ReadU32(Bytes, 0x14);
		if (Count > BodySize / PointerWidth(Platform))
		{
			return MakeError("message sheet: its table runs past its end");
		}

		return ReadStrings(Body.subspan(HeaderSize + Count * PointerWidth(Platform)), Count);
	}
}

#include "Formats/RefinedParameters.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <array>
#include <bit>
#include <utility>

namespace Psypher
{
	namespace
	{
		constexpr std::array<uint8, 4> Tag{'D', 'R', 'G', 0};
		constexpr std::size_t HeaderSize = Tag.size();

		/** Parameters a file lacks: the first one's number, and how many follow it. */
		struct FLack
		{
			uint16 First, Count;
		};
		/** The Japanese release's, as it came out and with its update. */
		constexpr FLack OfFirst[] = {{121, 7}, {433, 2}, {445, 1}, {2532, 31}, {3816, 2}, {5363, 1}, {5750, 36}, {6654, 4}};
		constexpr FLack OfUpdated[] = {{122, 6}, {433, 2}, {5750, 36}, {6654, 4}};
		/** Those of them that are not nothing: the angle and the turn of a dwarf's air bomb, and the size of the help's plate. */
		constexpr std::array<std::pair<std::size_t, float>, 3> GivenThen{{{3816u, 90.0f}, {3817u, 0.3f}, {5752u, 1.0f}}};

		constexpr std::size_t CountWithout(std::span<const FLack> Lacks)
		{
			std::size_t Count = FRefinedParameters::Count;
			for (const FLack& Lack : Lacks) { Count -= Lack.Count; }
			return Count;
		}
	}

	TResult<FRefinedParameters> ReadRefinedParameters(std::span<const uint8> Bytes, EPlatform Platform)
	{
		if (Bytes.size() < HeaderSize || !std::equal(Tag.begin(), Tag.end(), Bytes.begin()))
		{
			return MakeError("parameters: not a DRG file");
		}
		std::span<const FLack> Lacks;
		const std::size_t Count = (Bytes.size() - HeaderSize) / 4;
		if (Count == CountWithout(OfFirst)) { Lacks = OfFirst; }
		else if (Count == CountWithout(OfUpdated)) { Lacks = OfUpdated; }
		if (Bytes.size() != HeaderSize + CountWithout(Lacks) * 4)
		{
			return MakeError("parameters: not the game's count of parameters");
		}
		const bool bBigEndian = Platform == EPlatform::PlayStation3;
		FRefinedParameters Parameters;
		Parameters.Values.reserve(FRefinedParameters::Count);
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			if (!Lacks.empty() && Lacks.front().First == Parameters.Values.size())
			{
				Parameters.Values.resize(Parameters.Values.size() + Lacks.front().Count);
				Lacks = Lacks.subspan(1);
			}
			const std::size_t At = HeaderSize + Index * 4;
			const uint32 Bits = bBigEndian ? BigEndian::ReadU32(Bytes, At) : LittleEndian::ReadU32(Bytes, At);
			Parameters.Values.push_back(std::bit_cast<float>(Bits));
		}
		if (Count != FRefinedParameters::Count)
		{
			for (const auto& [Index, Value] : GivenThen)
			{
				float& Own = Parameters.Values[Index];
				Own = Own == 0.0f ? Value : Own;
			}
		}
		return Parameters;
	}
}

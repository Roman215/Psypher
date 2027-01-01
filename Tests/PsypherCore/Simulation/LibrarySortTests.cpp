#include "Simulation/LibrarySort.h"

#include "Support/LibrarySortDigests.h"
#include "Support/Outcome.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <span>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 CaseSeed = 0x51534F52u;
	constexpr std::array<uint32, 12> Sizes = {0, 1, 2, 3, 31, 32, 33, 41, 42, 72, 100, 256};
	constexpr std::array<uint32, 3> Spreads = {2, 8, 256};
	constexpr uint32 None = 0xFFFFFFFFu;

	/**
	 * McIlroy's adversary: every element is gas (greater than any fixed key) until the sort's comparisons make it the
	 * pivot candidate, then it is fixed at the next key.
	 */
	struct FAdversary
	{
		uint32 Gas = 0;
		std::vector<uint32> Keys;
		uint32 Fixed = 0;
		uint32 Candidate = 0;

		explicit FAdversary(uint32 Count) : Gas(Count), Keys(Count, Count) {}

		int Compare(uint32 A, uint32 B)
		{
			if (Keys[A] == Gas && Keys[B] == Gas)
			{
				Keys[A == Candidate ? A : B] = Fixed++;
			}
			if (Keys[A] == Gas)
			{
				Candidate = A;
			}
			else if (Keys[B] == Gas)
			{
				Candidate = B;
			}
			return static_cast<int>(Keys[A]) - static_cast<int>(Keys[B]);
		}
	};

	/** A case drawn and sorted as the oracle's script draws it and the console's qsort sorts it. */
	std::string DigestCase(uint32 Index)
	{
		FXorShift32 Random(CaseSeed + Index);
		const uint32 Count
			= Random.Below(2) == 0 ? Sizes[Random.Below(static_cast<uint32>(Sizes.size()))] : Random.Below(257);
		const uint32 Kind = Random.Below(4);
		std::vector<uint32> Elements;
		FOutcome Out;
		if (Kind == 3)
		{
			FAdversary Adversary(Count);
			for (uint32 Element = 0; Element < Count; ++Element)
			{
				Elements.push_back(Element);
			}
			Simulation::SortAsLibrary(std::span(Elements),
				[&Adversary](uint32 A, uint32 B) { return Adversary.Compare(A, B); });
			for (const uint32 Element : Elements)
			{
				Out.U32(Element);
			}
			for (const uint32 Key : Adversary.Keys)
			{
				Out.U32(Key);
			}
			return Out.Digest();
		}
		const uint32 Nones = Random.Below(3);
		for (uint32 Element = 0; Element < Count; ++Element)
		{
			if (Nones != 0 && Random.Below(Nones == 1 ? 8 : 2) == 0)
			{
				Elements.push_back(None);
			}
			else
			{
				Elements.push_back(Random.Below(Count));
			}
		}
		std::vector<uint32> Keys(Count);
		for (uint32& Key : Keys)
		{
			Key = Random.Below(Spreads[Kind]);
		}
		Simulation::SortAsLibrary(std::span(Elements), [&Keys](uint32 A, uint32 B) {
			if (A == B)
			{
				return 0;
			}
			if (A == None)
			{
				return 1;
			}
			if (B == None)
			{
				return -1;
			}
			return static_cast<int>(Keys[B]) - static_cast<int>(Keys[A]);
		});
		for (const uint32 Element : Elements)
		{
			Out.U32(Element);
		}
		return Out.Digest();
	}
}

TEST_CASE("The sort orders elements as the console's C library's qsort", "[Simulation]")
{
	for (uint32 Index = 0; Index < LibrarySortDigests::Sort.size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(DigestCase(Index) == LibrarySortDigests::Sort[Index]);
	}
}

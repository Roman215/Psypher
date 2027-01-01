#include "Formats/Cri/AtomRandom.h"

#include "Support/AtomRandomDigests.h"
#include "Support/Outcome.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <bit>
#include <string>
#include <string_view>

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 CaseSeed = 0x41544F4Du;

	enum class EKind : uint32
	{
		Made,
		Seeded,
		Draw,
		Randomize,
	};

	/** The limits of the parameters the banks' commands draw: the pitch, the volume, the pan, a chance, one wider. */
	constexpr std::array<std::array<float, 2>, 5> Limits = {{{-2400.0f, 2400.0f}, {0.0f, 1.0f}, {-360.0f, 360.0f},
		{0.0f, 100.0f}, {-1000.0f, 1000.0f}}};

	int32 Shifted(FXorShift32& Random)
	{
		const int32 Value = static_cast<int32>(Random.Next());
		return Value >> (1 + Random.Below(31));
	}

	void Words(FOutcome& Out, const FAtomRandom& Generator)
	{
		for (const uint32 Word : {Generator.X, Generator.Y, Generator.Z, Generator.W})
		{
			Out.U32(Word);
		}
	}

	/** A case drawn and run as the oracle's script draws and runs it. */
	std::string DigestCase(EKind Kind, uint32 Index)
	{
		FXorShift32 Random(CaseSeed + static_cast<uint32>(Kind) * 0x100u + Index);
		FOutcome Out;
		if (Kind == EKind::Made || Kind == EKind::Seeded)
		{
			FAtomRandom Generator = Kind == EKind::Made ? FAtomRandom() : FAtomRandom::Seeded(Random.Next());
			const uint32 Count = 1 + Random.Below(64);
			Words(Out, Generator);
			for (uint32 Number = 0; Number < Count; ++Number)
			{
				Out.U32(Generator.Next());
			}
			return Out.Digest();
		}
		FAtomRandom Generator = FAtomRandom::Seeded(Random.Next());
		const uint32 Count = 1 + Random.Below(Kind == EKind::Draw ? 64 : 32);
		for (uint32 Item = 0; Item < Count; ++Item)
		{
			if (Kind == EKind::Draw)
			{
				int32 Least = 0;
				int32 Greatest = 0x7FFFFFFF;
				if (Item % 4 == 1)
				{
					Greatest = static_cast<int32>(Random.Below(101));
				}
				else if (Item % 4 > 1)
				{
					Least = Shifted(Random);
					Greatest = Shifted(Random);
				}
				Out.U32(static_cast<uint32>(Generator.Draw(Least, Greatest)));
				continue;
			}
			const std::array<float, 2> Limit = Limits[Random.Below(static_cast<uint32>(Limits.size()))];
			const float Base = static_cast<float>(static_cast<int32>(Random.Below(60001)) - 30000) / 8.0f;
			const float Range = Random.Below(4) == 0 ? 0.0f : static_cast<float>(Random.Below(20001)) / 8.0f;
			Out.U32(std::bit_cast<uint32>(RandomizeParameter(Base, Range, Limit[0], Limit[1], Generator)));
		}
		Words(Out, Generator);
		return Out.Digest();
	}

	void CheckCases(EKind Kind, const std::array<std::string_view, 16>& Expected)
	{
		for (uint32 Index = 0; Index < Expected.size(); ++Index)
		{
			INFO("case " << Index);
			CHECK(DigestCase(Kind, Index) == Expected[Index]);
		}
	}
}

TEST_CASE("CRI's sound generator is made and seeded as the original makes and seeds it", "[Formats][Cri][AtomRandom]")
{
	CheckCases(EKind::Made, AtomRandomDigests::Made);
	CheckCases(EKind::Seeded, AtomRandomDigests::Seeded);
}

TEST_CASE("CRI's sound generator draws between limits as the original", "[Formats][Cri][AtomRandom]")
{
	CheckCases(EKind::Draw, AtomRandomDigests::Draw);
}

TEST_CASE("A parameter's random range draws the original's values", "[Formats][Cri][AtomRandom]")
{
	CheckCases(EKind::Randomize, AtomRandomDigests::Randomize);
}

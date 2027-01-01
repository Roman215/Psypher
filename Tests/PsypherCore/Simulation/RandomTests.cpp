#include "Simulation/Random/LibraryRandom.h"
#include "Simulation/Random/MersenneTwister.h"

#include "Support/Outcome.h"
#include "Support/RandomDigests.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <string_view>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 CaseSeed = 0x52414E44u;
	constexpr uint32 ClassicSeed = 12345678u;

	enum class EGenerator : uint32
	{
		Library,
		FrameworkTwister,
		ClassicTwister,
	};

	/** A case: the generator started as the game starts it, numbers skipped, then the next ones digested. */
	template <typename TGenerator>
	std::string DigestCase(TGenerator Generator, EGenerator Kind, uint32 Index)
	{
		FXorShift32 Random(CaseSeed + static_cast<uint32>(Kind) * 0x100u + Index);
		const uint32 Skipped = Random.Below(2000);
		const uint32 Digested = 1 + Random.Below(64);
		for (uint32 Draw = 0; Draw < Skipped; ++Draw)
		{
			Generator.Next();
		}
		FOutcome Outcome;
		for (uint32 Draw = 0; Draw < Digested; ++Draw)
		{
			Outcome.U32(Generator.Next());
		}
		return Outcome.Digest();
	}

	template <typename TGenerator>
	void CheckCases(const TGenerator& Start, EGenerator Kind, const std::array<std::string_view, 16>& Expected)
	{
		for (uint32 Index = 0; Index < Expected.size(); ++Index)
		{
			INFO("case " << Index);
			CHECK(DigestCase(Start, Kind, Index) == Expected[Index]);
		}
	}
}

TEST_CASE("The PS3 build's C library generator draws as the original", "[Simulation]")
{
	CheckCases(Simulation::FShuffledCongruentialRandom(), EGenerator::Library, RandomDigests::LibraryPs3);
}

TEST_CASE("The PS4 build's C library generator draws as the original", "[Simulation]")
{
	CheckCases(Simulation::FCongruentialRandom64(), EGenerator::Library, RandomDigests::LibraryPs4);
}

TEST_CASE("The framework's Mersenne Twister draws as the original without a seed", "[Simulation]")
{
	CheckCases(Simulation::FMersenneTwister(), EGenerator::FrameworkTwister, RandomDigests::FrameworkTwister);
}

TEST_CASE("The Classic mode's Mersenne Twister draws as the original from the game's seed", "[Simulation]")
{
	Simulation::FMersenneTwister Classic;
	Classic.Seed(ClassicSeed);
	CheckCases(Classic, EGenerator::ClassicTwister, RandomDigests::ClassicTwister);
}

TEST_CASE("A generator copied mid-sequence continues it", "[Simulation]")
{
	Simulation::FMersenneTwister Twister;
	Simulation::FShuffledCongruentialRandom Shuffled;
	for (int32 Draw = 0; Draw < 700; ++Draw)
	{
		Twister.Next();
		Shuffled.Next();
	}
	Simulation::FMersenneTwister TwisterCopy = Twister;
	Simulation::FShuffledCongruentialRandom ShuffledCopy = Shuffled;
	for (int32 Draw = 0; Draw < 1000; ++Draw)
	{
		REQUIRE(TwisterCopy.Next() == Twister.Next());
		REQUIRE(ShuffledCopy.Next() == Shuffled.Next());
	}
}

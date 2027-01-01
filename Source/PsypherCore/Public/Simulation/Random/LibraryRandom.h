#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Psypher::Simulation
{
	/**
	 * The C library's rand() as the PS3 build links it, the Classic mode's main source of numbers there: a linear
	 * congruential generator (1664525, 1013904223) whose numbers pass through a table of 32, the next one taken from the
	 * slot the last one names. It starts from seed 1, never reseeded, warming up on its first draw. Numbers are 30 bits.
	 */
	class FShuffledCongruentialRandom
	{
	public:
		static constexpr uint32 Largest = 0x3FFFFFFFu;

		PSYPHERCORE_API uint32 Next();

	private:
		static constexpr int32 TableSize = 32;

		uint32 Step();

		uint32 Seed = 1;
		uint32 Last = 0;
		std::array<uint32, TableSize> Table{};
		bool bWarmedUp = false;
	};

	/**
	 * The C library's rand() as the PS4 build links it (the system library the game ships): a 64-bit linear
	 * congruential generator (6364136223846793005, 1) from state 1, never reseeded; each number is bits 32 to 61 of the
	 * new state. Numbers are 30 bits, as the PS3 build's.
	 */
	class FCongruentialRandom64
	{
	public:
		static constexpr uint32 Largest = 0x3FFFFFFFu;

		PSYPHERCORE_API uint32 Next();

	private:
		uint64 State = 1;
	};

	/** Which C library rand() a build draws from (a build rule): the PS3's shuffled one, or the PS4's 64-bit one. */
	enum class ELibraryRand : uint8
	{
		Shuffled,
		Wide,
	};

	/** The C library's rand() of a build, by its rule; the other generator is never drawn from. */
	class FLibraryRand
	{
	public:
		explicit FLibraryRand(ELibraryRand InRule) : Rule(InRule) {}

		uint32 Next() { return Rule == ELibraryRand::Shuffled ? ShuffledRandom.Next() : WideRandom.Next(); }

	private:
		ELibraryRand Rule;
		FShuffledCongruentialRandom ShuffledRandom;
		FCongruentialRandom64 WideRandom;
	};
}

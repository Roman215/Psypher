#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Psypher::Simulation
{
	/**
	 * MT19937, Matsumoto and Nishimura's 32-bit Mersenne Twister, as the game links it twice: the framework's generator,
	 * never seeded, which seeds itself with 5489 at its first draw (the Refined mode's numbers), and the Classic mode's
	 * own, seeded once at start-up. Both builds draw the same numbers from it. A plain value: a copy continues the same
	 * sequence.
	 */
	class FMersenneTwister
	{
	public:
		static constexpr int32 StateWords = 624;
		static constexpr uint32 SeedWhenUnseeded = 5489;

		/** Seeds the generator, as Matsumoto and Nishimura's init_genrand. */
		PSYPHERCORE_API void Seed(uint32 Value);

		/** The next 32-bit number. */
		PSYPHERCORE_API uint32 Next();

		/** The same state: the same numbers follow. */
		bool operator==(const FMersenneTwister&) const = default;

	private:
		void Regenerate();

		std::array<uint32, StateWords> State{};
		/** The next word to temper; one past the end when never seeded. */
		int32 Index = StateWords + 1;
	};
}

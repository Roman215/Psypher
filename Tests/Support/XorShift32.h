#pragma once

#include "Foundation/Types.h"

namespace Psypher::Tests
{
	/**
	 * Marsaglia's 32-bit xorshift. Tests held to the oracle draw their cases from it, so both sides make the same
	 * cases from the same seed.
	 */
	class FXorShift32
	{
	public:
		explicit FXorShift32(uint32 Seed) : State(Seed) {}

		uint32 Next()
		{
			State ^= State << 13;
			State ^= State >> 17;
			State ^= State << 5;
			return State;
		}

		uint32 Below(uint32 Limit) { return Next() % Limit; }

	private:
		uint32 State;
	};
}

#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Psypher::Simulation
{
	/** A colour over all that is seen (red, green, blue, alpha), going to another over some steps. */
	class FClassicFade
	{
	public:
		/** From the colour it has come to. */
		PSYPHERCORE_API void To(const std::array<uint8, 4>& Colour, int32 Steps);
		/** The colour it has in this step, then (unless all is held) one on. */
		PSYPHERCORE_API void Step(bool bHeld);
		bool Over() const { return Part == 1.0f; }
		const std::array<uint8, 4>& Colour() const { return Now; }

	private:
		std::array<uint8, 4> Now{};
		std::array<uint8, 4> Goal{};
		std::array<uint8, 4> From{};
		float Part = 0.0f;
		int32 Length = 0;
	};
}

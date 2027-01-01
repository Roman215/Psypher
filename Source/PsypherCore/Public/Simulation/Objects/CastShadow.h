#pragma once

#include "Foundation/Types.h"

#include <array>
#include <optional>

namespace Psypher
{
	namespace Simulation { struct FSprite; }
	struct FStageFloorContact;

	/** The shadow a body casts on the floor it stands on, or that lies under it. */
	struct FCastShadow
	{
		/** The floor, by whose kind it is the body's own figure or a round one. */
		const FStageFloorContact* Floor = nullptr;
		/** The figure, in the body's animation, not yet placed. */
		Simulation::FSprite* Figure = nullptr;
		/** The body's, by whose box a round one is measured, and its way across. */
		const Simulation::FSprite* Body = nullptr;
		float Facing = 1.0f;
		std::array<float, 2> Place{};
		std::array<float, 2> Scale{1.0f, 1.0f};
		float Turn = 0.0f;
		uint8 Alpha = 0;
		/** A round one's half width and half depth, and the edges of the box the body is struck by, which it goes by where
		 * its pose has none of its own (none: not for this body, or it has no such box). */
		std::array<float, 2> Radius{};
		std::optional<std::array<float, 2>> Struck;
	};
}

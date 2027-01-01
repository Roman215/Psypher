#pragma once

#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/Sprite.h"

#include <optional>

namespace Psypher::Simulation
{
	enum class ESpriteSpace { Local, World };

	struct FPosedBox
	{
		const FSpriteBoxResult& Box;
		const FMatrix44& Matrix;

		PSYPHERCORE_API std::array<float, 2> Corner(std::size_t Index, EMultiplyAdd Arithmetic) const;
	};

	/** Boxes follow the track and frame order of the most recent pose. */
	PSYPHERCORE_API std::optional<FPosedBox> FindPosedBox(const FSprite& Sprite, uint32 Kind,
		ESpriteSpace Space, uint32 Occurrence = 0);
	/** The same of any kind. */
	PSYPHERCORE_API std::optional<FPosedBox> FindPosedBox(const FSprite& Sprite, ESpriteSpace Space, uint32 Occurrence);
}

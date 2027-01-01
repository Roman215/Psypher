#pragma once

#include "Simulation/Math/Matrix44.h"

#include <array>
#include <optional>

namespace Psypher::Presentation
{
	/** The placement of a Refined object sprite, before its animation tracks apply their local transforms. */
	struct FRefinedSpritePlacement
	{
		std::array<float, 2> Position{};
		std::array<float, 2> Offset{};
		std::array<float, 3> Rotation{};
		std::array<float, 2> Scale{1.0f, 1.0f};
		/** Y into Z and Z into Y in local space. Two ones bypass this adjustment. */
		std::array<float, 2> Shear{1.0f, 1.0f};
	};

	struct FShadowHeightLimit
	{
		float GroundY;
		float MaximumDisplacement;
		float HeightRange;
	};

	PSYPHERCORE_API Simulation::FMatrix44 RefinedSpriteMatrix(const FRefinedSpritePlacement& Placement, uint32 SpriteFlags);

	/** The stage camera scaled to the shadow render target. */
	PSYPHERCORE_API Simulation::FMatrix44 ShadowViewMatrix(const Simulation::FMatrix44& StageView, float RenderScale);

	/** The shadow sprite in the offscreen view. The limited shadow uses the stage's ground height and parameters. */
	PSYPHERCORE_API Simulation::FMatrix44 RefinedSpriteShadowMatrix(FRefinedSpritePlacement Placement, uint32 SpriteFlags,
		const Simulation::FMatrix44& StageView, float RenderScale, std::optional<FShadowHeightLimit> Limit);
}

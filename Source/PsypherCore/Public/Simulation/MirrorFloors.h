#pragma once

#include "Formats/ItemTree.h"
#include "Formats/SpriteAnimation.h"
#include "Presentation/ScissorDraw.h"
#include "Simulation/Combat/StrikeBoxes.h"
#include "Simulation/Objects/BodyFlash.h"
#include "Simulation/Sprites/Sprite.h"

#include <array>
#include <optional>
#include <vector>

namespace Psypher
{
	/** A sprite as it is drawn: where, how large, and in what colours beside its own. */
	struct FSeenSprite
	{
		std::array<float, 2> Place{}, Scale{1.0f, 1.0f};
		FSpriteColour Colour{255, 255, 255, 255};
		FItemColour Fog{255, 255, 255, 0};
	};

	/**
	 * A sprite as a mirror floor shows it, to be drawn upside down: as far under the surface as it stands over it, drawn
	 * together by the floor's scale, in the floor's colour and fog, and on water wavering by a phase. Its bounds are what it
	 * takes up on the stage.
	 */
	PSYPHERCORE_API FSeenSprite ReflectInFloor(const FMirrorFloorFields& Floor, float Surface, const FStrikeBox& Bounds,
		const FSeenSprite& Seen, uint32 Phase);
	/** What of the mirror floor's view shows the reflection of something within the bounds (none: all of it). */
	PSYPHERCORE_API std::optional<Presentation::FScissorItem> ReflectionCut(const FMirrorFloorFields& Floor, float Surface,
		const FStrikeBox& Bounds);
	/** What shows of a body within the bounds that stands in the floor's water: no more than is above it (none: all of it). */
	PSYPHERCORE_API std::optional<Presentation::FScissorItem> SurfaceCut(const FMirrorFloorFields& Floor, float Surface,
		const FStrikeBox& Bounds);

	/** A body as the mirror floor it is over shows it. */
	struct FReflectedBody
	{
		/** The layer of the floor's view reflections are drawn in. */
		static constexpr int32 Layer = 5;

		/** One of its sprites, or of the body's it holds, and what is laid over it. */
		struct FPart
		{
			Simulation::FSprite Sprite;
			uint16 HiddenParts = 0;
			FBodyFlashes::FShade Shade;
		};

		std::vector<FPart> Parts;
		FItemColour Fog;
		/** The floor's view, and its sort key within the layer. */
		uint32 View = 0;
		int32 Depth = 0;
		/** Its reflection cut to what the floor takes up, and the body itself to what is above the water. */
		std::optional<Presentation::FScissorItem> Cut, BodyCut;
	};
}

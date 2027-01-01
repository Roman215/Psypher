#pragma once

#include "Foundation/Types.h"

namespace Psypher
{
	class FStageFloorCollision;
	struct FSpriteFields;
}

namespace Psypher::Simulation
{
	struct FSprite;

	/** Submit floor edges from the most recent pose. The mask indexes floor boxes, including empty slots. */
	PSYPHERCORE_API void AddSpriteFloors(FStageFloorCollision& Stage, const FSprite& Sprite, int16 Owner,
		int32 Material, bool RideThrough, uint32 BoxMask, bool UseLocalNormals);

	/** The number a scenery item's platforms go by. */
	constexpr int32 SceneryFloorOwner(int32 ItemIndex) { return ItemIndex + 1000; }
	/** Refresh an active scenery sprite's pose and register its platforms for this pass. */
	PSYPHERCORE_API void AddSceneryFloors(FStageFloorCollision& Stage, FSprite& Sprite, const FSpriteFields& Scenery, int32 ItemIndex);
}

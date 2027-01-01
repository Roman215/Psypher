#pragma once

#include "Formats/ItemTree.h"

namespace Psypher
{
	struct FSceneryResources
	{
		std::string Animation, Picture;
	};

	/** Resolve the scene item's authored resource IDs to the archive names used at stage entry. */
	PSYPHERCORE_API FSceneryResources SceneryResources(const FItemTree& Tree, const FItemSprite& Sprite);
}

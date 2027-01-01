#pragma once

#include "Formats/SceneScript.h"
#include "Simulation/Sprites/Sprite.h"

#include <optional>

namespace Psypher
{
	PSYPHERCORE_API int8 SceneTalkTrackSlot(const FScenePage& Page, std::string_view Speaker);

	struct PSYPHERCORE_API FNpcTalkState
	{
		uint8 Request = 0, Phase = 0;
		std::optional<uint16> Dispatch(uint16 Action, Simulation::FSprite& Body);
	};
}

#pragma once

#include "Foundation/Types.h"

#include <array>
#include <functional>
#include <optional>

namespace Psypher
{
	class FStageFloorCollision;
	namespace Simulation { struct FSprite; }
	struct FStageRuleBounds
	{
		std::array<float, 4> Bounds{100000,100000,-100000,-100000};
		int32 View = 0;
	};
	using FStageSceneryBoundsReader = std::function<FStageRuleBounds(int32 ItemIndex)>;

	/** Live fields read from the rule's bound stage item on its logic pass. */
	struct FStageRuleTarget
	{
		bool CameraEventEntered = false;
		bool FloorOccupied = false;
		bool SpriteDirty = false;
		bool PortalLinked = false;
		bool CharacterPresent = false;
		int32 CharacterLife = 0;
		uint16 CharacterAction = 0;
		const Simulation::FSprite* Sprite = nullptr;
	};

	struct FStageRuleInputs
	{
		std::array<std::optional<int32>, 3> Equipment{};
		bool PlayerFlag6 = false;
		std::function<FStageRuleTarget(int32 ItemIndex)> ReadTarget;
		const FStageFloorCollision* Floors = nullptr;
	};
}

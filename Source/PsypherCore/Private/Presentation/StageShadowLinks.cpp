#include "Presentation/StageShadow.h"
#include "Simulation/StageFloors.h"

namespace Psypher::Presentation
{
	std::vector<FStageShadowFloor> StageShadowFloorsOf(std::span<const FLinkedStageFloor> Linked, float Left, float Right, bool Loop)
	{
		std::vector<FStageShadowFloor> Result;
		Result.reserve(Linked.size());
		for (const auto& F : Linked)
		{
			Result.push_back(PrepareStageShadowFloor(F.Fields, F.Previous, F.Next, Left, Right, Loop));
		}
		return Result;
	}

	std::vector<FStageShadowFloor> BuildStageShadowFloors(std::span<const FFloorFields> Floors, const FShadowStageLimits& Limits)
	{
		std::vector<FStageFloorItem> Items;
		Items.reserve(Floors.size());
		for (const auto& F : Floors) { Items.push_back({F}); }
		const auto Linked = LinkStageFloors(Items, Limits.Loop, Limits.StageWidth, Limits.FloorPeriod);
		return StageShadowFloorsOf(Linked, Limits.Left, Limits.Right, Limits.Loop);
	}
}

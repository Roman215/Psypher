#include "Simulation/StageGeometry.h"

#include "Simulation/StageItems.h"
#include "Simulation/StageLayers.h"

#include <algorithm>
#include <deque>

namespace Psypher
{
	/** Two points moved by an item's offset. */
	static void MovePoints(std::array<float, 2>& Point0, std::array<float, 2>& Point1, std::array<float, 2> Offset)
	{
		for (std::size_t Axis = 0; Axis < 2; ++Axis)
		{
			Point0[Axis] += Offset[Axis];
			Point1[Axis] += Offset[Axis];
		}
	}

	template<class FActive, class FOffset>
	static TResult<FStageCameraLayout> PrepareGeometry(const FItemTree& Tree,
		FActive&& IsActive, FOffset&& OffsetOf, std::optional<FStageCameraBounds> WallBounds)
	{
		if (Tree.Root.Kind != EItemKind::StageTree || Tree.Root.Children.empty()) { return MakeError("Expected a stage tree"); }
		const auto* Definition = std::get_if<FStageFields>(&Tree.Root.Children.front().Fields);
		if (!Definition) { return MakeError("Stage tree has no stage definition"); }

		std::vector<FLaneFields> Lanes;
		std::vector<FCameraLimitFields> Limits;
		std::vector<FStageMirrorLine> Mirrors;
		std::vector<FStageFloorItem> Floors;
		// The floors where their layers have moved them, kept while the layout is built from them.
		std::deque<FFloorFields> Moved;
		VisitStageItems(Tree, [&](const FItem& Item, FStageItemAssignment Assignment) {
			if (const auto* Lane = std::get_if<FLaneFields>(&Item.Fields))
			{
				Lanes.push_back(*Lane);
			}
			else if (const auto* Floor = std::get_if<FFloorFields>(&Item.Fields))
			{
				if (IsActive(Item, Assignment.Index))
				{
					FFloorFields& Placed = Moved.emplace_back(*Floor);
					MovePoints(Placed.Point0, Placed.Point1, OffsetOf(Assignment.Index));
					Floors.push_back({Placed, Assignment.View, Assignment.UnderLane, Assignment.Index});
				}
			}
			else if (const auto* Mirror = std::get_if<FMirrorFloorFields>(&Item.Fields))
			{
				FStageMirrorLine& Line = Mirrors.emplace_back(FStageMirrorLine{{Mirror->Point0,Mirror->Point1},Assignment.Index,*Mirror});
				MovePoints(Line.Point0, Line.Point1, OffsetOf(Assignment.Index));
			}
			else if (const auto* Limit = std::get_if<FCameraLimitFields>(&Item.Fields))
			{
				if (IsActive(Item, Assignment.Index))
				{
					FCameraLimitFields& Placed = Limits.emplace_back(*Limit);
					MovePoints(Placed.Point0, Placed.Point1, OffsetOf(Assignment.Index));
				}
			}
		});
		auto Layout = BuildStageCameraLayout(*Definition, Lanes, Limits, WallBounds);
		std::stable_sort(Mirrors.begin(), Mirrors.end(), [](const auto& A, const auto& B) { return A.Point0[0] < B.Point0[0]; });
		Layout.Mirrors = std::move(Mirrors);
		if (const auto Error = Layout.BindFloors(Floors)) { return *Error; }
		auto Walls = FStageWallCollision::Build(Layout, *Definition, Floors, WallBounds.has_value());
		if (!Walls) { return Walls.Error(); }
		Layout.Walls = std::move(*Walls);
		return Layout;
	}

	TResult<FStageCameraLayout> BuildStageGeometry(const FStageLayers& Layers, std::optional<FStageCameraBounds> WallBounds)
	{
		return PrepareGeometry(Layers.Tree(), [&](const FItem&, int32 Index) { return Layers.Item(Index)->Active(); },
			[&](int32 Index) { return Layers.Item(Index)->Offset; }, WallBounds);
	}

	TResult<FStageCameraLayout> BuildStageGeometry(const FItemTree& Tree,
		const std::function<bool(const FItem&)>& IsActive, std::optional<FStageCameraBounds> WallBounds)
	{
		return PrepareGeometry(Tree, [&](const FItem& Item, int32) { return !IsActive || IsActive(Item); },
			[](int32) { return std::array<float, 2>{}; }, WallBounds);
	}
}

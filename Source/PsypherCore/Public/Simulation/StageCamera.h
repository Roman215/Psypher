#pragma once

#include "Formats/ItemTree.h"
#include "Simulation/StageFloors.h"
#include "Simulation/StageWalls.h"

#include <optional>
#include <span>
#include <vector>

namespace Psypher
{
	struct FStageCameraBounds
	{
		float Left, Top, Right, Bottom;
	};

	struct FStageCameraPose
	{
		float X, Y, Zoom;
	};

	struct FStageMirrorLine : FCameraLimitFields
	{
		int32 ItemIndex = 0;
		/** The floor's item, where the stage's file has it. */
		FMirrorFloorFields Floor;
	};

	struct FStageSurfaceHit
	{
		int32 ItemIndex;
		float Height;
	};

	struct FStageCameraLayout
	{
		FStageCameraBounds Bounds{};
		float MinimumZoom = 0;
		bool Loop = false;
		float StageWidth = 100000, StageReach = 100000;
		float FloorPeriod = 100000, FloorReach = 100000;
		/** Lanes in tree order. Lane zero draws in view one. */
		std::vector<FLaneFields> Lanes;
		std::optional<uint32> CharacterView;
		/** The view of the lane under the surface of its water or ice, which reflections are drawn in. */
		std::optional<uint32> WaterView;
		std::vector<FCameraLimitFields> Ceiling, Ground;
		std::vector<FStageMirrorLine> Mirrors;
		PSYPHERCORE_API std::optional<FStageSurfaceHit> MirrorAt(float X) const;
		/** The mirror floor of an item (none: the stage has no such floor). */
		PSYPHERCORE_API const FStageMirrorLine* MirrorOf(std::optional<int32> Item) const;
		/** One of its mirror floors is water, which ripples about the feet of those on the stage. */
		PSYPHERCORE_API bool Ripples() const;
		std::optional<FStageFloorCollision> Floors;
		FStageWallCollision Walls;
		void BeginMovingCollision()
		{
			Walls.BeginMovingWalls();
			if (Floors) { Floors->BeginMovingFloors(); }
		}

		PSYPHERCORE_API std::optional<float> CharacterLaneWidth() const;
		/** Replace the active floor list after the stage has assigned lanes and camera bounds. */
		PSYPHERCORE_API std::optional<FError> BindFloors(std::span<const FStageFloorItem> ActiveFloors);
	};

	/** Prepare the stage's lanes and active camera-limit segments. An existing wall rectangle survives
	 * a rebuild when the stage has no active limit segments. */
	PSYPHERCORE_API FStageCameraLayout BuildStageCameraLayout(const FStageFields& Stage,
		std::span<const FLaneFields> Lanes, std::span<const FCameraLimitFields> Limits,
		std::optional<FStageCameraBounds> WallBounds = {});

	/** Confine the 800 by 448 gameplay camera before presentation offsets are applied. */
	PSYPHERCORE_API FStageCameraPose ConstrainStageCamera(FStageCameraPose Pose, const FStageCameraLayout& Layout,
		bool StageActive, bool HorizontalWall);

	/** The camera a wider picture is drawn by, and how much of its width has something of the stage in it. */
	struct FWidenedCamera
	{
		FStageCameraPose Pose;
		float Shown;
	};
	/** A confined camera held within the stage by the edges of a view so many units wide, at the same zoom: a stage narrower than
	 * that stands in its middle, and one that goes round is seen once round at the most. */
	PSYPHERCORE_API FWidenedCamera WidenStageCamera(FStageCameraPose Confined, const FStageCameraLayout& Layout, bool StageActive,
		bool HorizontalWall, float Across);
}

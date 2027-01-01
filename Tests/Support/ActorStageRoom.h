#pragma once

#include "Simulation/StageGeometry.h"

#include <catch_amalgamated.hpp>

namespace Psypher::Tests
{
	inline FStageCameraLayout ActorStageRoom(bool Loop)
	{
		FStageFields Stage;
		Stage.CamLimitMin = {-400,-400};
		Stage.CamLimitMax = {400,400};
		Stage.MasterLoopTimes = 1;
		FLaneFields Lane;
		Lane.ScrollX = Lane.ScrollY = 1;
		Lane.LoopX = 800;
		Lane.LoopLane = Loop;
		Lane.CharaLane = true;
		FFloorFields Floor;
		Floor.Material = 3;
		Floor.Point0 = {-300,80};
		Floor.Point1 = {300,80};
		FItemTree Tree{{},{EItemKind::StageTree,{},0,FStageTreeFields{},{{EItemKind::Stage,{},0,Stage,
			{{EItemKind::Lane,{},0,Lane,{{EItemKind::Floor,{},0,Floor,{}}}}}}}}};
		auto Layout = BuildStageGeometry(Tree,{});
		REQUIRE(Layout);
		return std::move(*Layout);
	}
}

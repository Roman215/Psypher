#pragma once

#include "Games/GameFiles.h"
#include "Simulation/StageGeometry.h"

#include <catch_amalgamated.hpp>

namespace Psypher::Tests
{
	inline FStageCameraLayout ReadCameraLayout(FGameFiles& Files, EPlatform Platform, const char* Path)
	{
		const auto Bytes = Files.Read(Path);
		REQUIRE(Bytes);
		const auto Tree = ReadItemTree(*Bytes, Platform);
		REQUIRE(Tree);
		auto Layout = BuildStageGeometry(*Tree, {});
		REQUIRE(Layout);
		return std::move(*Layout);
	}
}

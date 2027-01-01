#include "Simulation/StageGeometry.h"
#include "Support/StageWalls.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

namespace
{
	FItem Floor(FStagePoint A, FStagePoint B, uint32 Flags)
	{
		FFloorFields F;
		F.Point0 = A;
		F.Point1 = B;
		F.Flags = Flags;
		F.Material = 3;
		return {EItemKind::Floor,{},0,F,{}};
	}

	FItemTree WallRoom(int N)
	{
		FStageFields Definition;
		Definition.CamLimitMin = {-400,-400};
		Definition.CamLimitMax = {400,400};
		Definition.MasterLoopTimes = 1;
		Definition.CameraWallOff = (N&2) != 0;
		FLaneFields Fields;
		Fields.ScrollX = Fields.ScrollY = 1;
		Fields.LoopX = 800;
		Fields.CharaLane = true;
		Fields.LoopLane = (N&1) != 0;
		FItem Lane{EItemKind::Lane,{},0,Fields,{}};
		for (float Y : {0.f,20.f,40.f,60.f,80.f}) { Lane.Children.push_back(Floor({-500,Y},{520,Y},0)); }
		for (const auto& W : {Floor({210,-170},{10,-190},0x402),Floor({12,-188},{-170,-110},0x802),
			Floor({40,170},{55,-55},2),Floor({200,100},{200,100},2)}) { Lane.Children.push_back(W); }
		if (N&4)
		{
			Lane.Children.push_back({EItemKind::CameraLimit,{},0,FCameraLimitFields{{240,-40},{-280,-60}},{}});
			Lane.Children.push_back({EItemKind::CameraLimit,{},0,FCameraLimitFields{{-280,80},{240,80}},{}});
		}
		return {{},{EItemKind::StageTree,{},0,FStageTreeFields{},{{EItemKind::Stage,{},0,Definition,{std::move(Lane)}}}}};
	}
}

TEST_CASE("Stage boundaries, ceiling extensions and stacked floor sweeps retain their list order", "[Simulation]")
{
	Tests::FOutcome Out;
	for (int N = 0; N < 16; ++N)
	{
		const auto Tree = WallRoom(N);
		std::optional<FStageCameraBounds> Bounds;
		if (N&8) { Bounds = FStageCameraBounds{-384,-512,1024,400}; }
		auto Stage = BuildStageGeometry(Tree,{},Bounds);
		REQUIRE(Stage);
		Tests::RecordWalls(Out, Stage->Walls);
		Tests::ProbeStageWalls(Out, *Stage);
		for (const auto P : {std::array{0.f,-100.f,0.f,100.f},{0.f,100.f,0.f,-100.f},{80.f,-65.f,80.f,0.f},{0.f,0.f,0.f,0.f}})
		{
			Tests::RecordMotion(Out,*Stage,{{P[0],P[1]},{P[2],P[3]},10,0,false,0,{}});
		}
	}
	CHECK(Out.Digest() == "14f8325bf52daea9");
}

TEST_CASE("A fixed floor contact supplies its support plane and moving walls reset to the static list", "[Simulation]")
{
	auto Stage = BuildStageGeometry(WallRoom(0),{});
	REQUIRE(Stage);
	FStageFloorContact Contact;
	REQUIRE(Stage->Floors->HeightAt(0,-10,{},&Contact) == 0);
	const auto Plane = Stage->Floors->SupportPlane(Contact);
	REQUIRE(Plane);
	CHECK(Plane->Start == FStagePoint{-500,0});
	CHECK(Plane->Normal == FStagePoint{0,-1});
	const auto Fixed = Stage->Walls.Segments().size();
	for (size_t I = Fixed; I < FStageWallCollision::Capacity; ++I)
	{
		REQUIRE(Stage->Walls.AddMovingWall({0,0},{0,80},{1,0},1));
	}
	CHECK_FALSE(Stage->Walls.AddMovingWall({2,0},{2,80},{1,0},1));
	Stage->Walls.EnableStationaryContacts();
	Stage->BeginMovingCollision();
	CHECK_FALSE(Stage->Walls.ChecksStationaryMotion());
	CHECK(Stage->Walls.Segments().size() == Fixed);
}

TEST_CASE("Floor support follows its stage item when the active list changes", "[Simulation]")
{
	const auto Tree = WallRoom(0);
	auto First = BuildStageGeometry(Tree,{});
	REQUIRE(First);
	FStageFloorContact Contact;
	REQUIRE(First->Floors->HeightAt(0,25,{},&Contact) == 40.f);
	auto Rebound = BuildStageGeometry(Tree,[](const FItem& I) {
		const auto* F = std::get_if<FFloorFields>(&I.Fields);
		return !F || F->Point0[1] >= 40;
	});
	REQUIRE(Rebound);
	const auto Support = Rebound->Floors->SupportPlane(Contact);
	REQUIRE(Support);
	CHECK(Support->Start[1] == 40.f);
	Rebound->Floors->RecordOccupant(Contact);
	CHECK(Rebound->Floors->IsOccupied(Contact.ItemIndex));
}

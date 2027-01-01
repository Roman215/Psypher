#include "Presentation/FramePlan.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <vector>

using namespace Psypher;
using namespace Psypher::Presentation;

namespace
{
	constexpr std::array<int16, 4> WholeScreen{0, 0, 1920, 1080};

	/** A triangle, its colour's red its number. */
	FShapeDrawItem Triangle(const std::array<FShapeVertex, 3>& Corners)
	{
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::Triangles);
		Item.Vertices = Corners;
		return Item;
	}

	FFramePlan PlanOf(FDisplayList& List)
	{
		const FDisplayFrame Frame = List.FinishFrame();
		return FFramePlan::Of(Frame, [](FTextureReference) { return FTextureSize{}; });
	}

	std::vector<EPlanStep> KindsOf(const FFramePlan& Plan)
	{
		std::vector<EPlanStep> Kinds;
		for (const FPlanStep& Step : Plan.Steps) { Kinds.push_back(Step.Kind); }
		return Kinds;
	}
}

TEST_CASE("What follows one another in one viewport and scissor is drawn in one step", "[Presentation]")
{
	const std::array<FShapeVertex, 3> Corners{};
	FDisplayList List;
	SetViewport(List.Settings[3], 0.0f, 0.0f, 1920.0f, 1080.0f);
	List.Settings[3].Flags = ViewFlags::Viewport;
	List.Settings[2].Flags = ViewFlags::ClearScreen;
	List.Queue(3, 0, 0, Triangle(Corners));
	List.Queue(3, 0, 0, Triangle(Corners));
	List.Queue(3, 0, 0, FScissorItem{static_cast<uint32>(EScissorKind::Pixels), 10.0f, 20.0f, 100.0f, 50.0f});
	List.Queue(3, 0, 0, Triangle(Corners));
	const FFramePlan Plan = PlanOf(List);
	REQUIRE(KindsOf(Plan) == std::vector{EPlanStep::Clear, EPlanStep::Meshes, EPlanStep::Meshes});
	CHECK(Plan.Steps[0].Colour == FNumbers4{0.0f, 0.0f, 0.0f, 1.0f});
	REQUIRE(Plan.Steps[1].Meshes.size() == 1);
	CHECK(Plan.Steps[1].Meshes[0].VertexCount == 6);
	CHECK(Plan.Steps[1].Scissor == FPixelBox{0, 0, 1920, 1080});
	CHECK(Plan.Steps[2].Meshes.size() == 1);
	CHECK(Plan.Steps[2].Viewport == FPixelBox{0, 0, 1920, 1080});
	CHECK(Plan.Steps[2].Scissor == FPixelBox{10, 20, 110, 70});
	CHECK(Plan.MeshVertices.size() == 3 * 3 * FPlannedMesh::VertexNumbers);
	CHECK(Plan.Steps[2].Meshes[0].FirstVertex == 6);
	CHECK(Plan.Undrawn == 0);
}

TEST_CASE("Shapes that follow one another and differ in nothing but their vertices are one draw", "[Presentation]")
{
	const std::array<FShapeVertex, 3> Corners{};
	const FShapeDrawItem Plain = Triangle(Corners);
	FShapeDrawItem Adding = Plain, Pictured = Plain, Moved = Plain, Masked = Plain, Line = Plain, Nothing = Plain;
	Adding.Blend = 1;
	Pictured.Texture = FTextureReference{3, 1};
	Moved.World.Rows[3][0] = 5.0f;
	Masked.Mask.emplace();
	Line.Kind = static_cast<uint32>(EShapeKind::Lines);
	Nothing.Vertices = {};
	FDisplayList List;
	for (const FShapeDrawItem& Item : {Plain, Plain, Nothing, Plain, Adding, Adding, Pictured, Pictured, Moved, Moved, Masked, Line, Line, Plain})
	{
		List.Queue(3, 0, 0, Item);
	}
	const FFramePlan Plan = PlanOf(List);
	REQUIRE(Plan.Steps.size() == 1);
	std::vector<uint32> Counts;
	uint32 Next = 0;
	for (const FPlannedMesh& Part : Plan.Steps[0].Meshes)
	{
		CHECK(Part.FirstVertex == Next);
		Next += Part.VertexCount;
		Counts.push_back(Part.VertexCount);
	}
	CHECK(Counts == std::vector<uint32>{9, 6, 6, 6, 3, 4, 3});
	CHECK(Plan.MeshVertices.size() == Next * FPlannedMesh::VertexNumbers);
}

TEST_CASE("Targets, copies of the screen and pictures kept of it are steps of their own", "[Presentation]")
{
	using EPass = FScreenPassItem::EPass;
	FDisplayList List;
	const std::pair<FDisplayItem, EPlanStep> Expected[] = {
		{ERenderTarget::Stage, EPlanStep::StageTarget}, {ERenderTarget::Frame, EPlanStep::FrameTarget},
		{FScreenPassItem{EPass::Take, {}}, EPlanStep::TakeScreen}, {FScreenPassItem{EPass::GiveBack, {}}, EPlanStep::GiveScreenBack},
		{FScreenPassItem{EPass::Blank, {}}, EPlanStep::TakeBlank}, {FScreenPassItem{EPass::Subtract, {}}, EPlanStep::SubtractScreen},
		{FSnapshotItem{KeptPicture, WholeScreen}, EPlanStep::Keep}};
	std::vector<EPlanStep> Kinds;
	for (const auto& [Item, Kind] : Expected)
	{
		List.Queue(0, 0, 0, Item);
		Kinds.push_back(Kind);
	}
	// Of a part of the screen no picture is kept, which is told.
	List.Queue(0, 0, 0, FSnapshotItem{KeptPicture, {0, 0, 640, 360}});
	const FFramePlan Plan = PlanOf(List);
	CHECK(KindsOf(Plan) == Kinds);
	CHECK(Plan.Undrawn == 1);
}

TEST_CASE("The game's screen stands in a window's middle as large as it fits, a wide one too", "[Presentation]")
{
	FFramePlan Plan;
	Plan.ScreenWidth = 1920.0f;
	Plan.ScreenHeight = 1080.0f;
	CHECK(Plan.PlaceIn(1280, 720) == FPixelBox{0, 0, 1280, 720});
	CHECK(Plan.PlaceIn(2560, 1080) == FPixelBox{320, 0, 2240, 1080});
	CHECK(Plan.PlaceIn(1024, 768) == FPixelBox{0, 96, 1024, 672});
	// As near as a pixel or two it fills the window: 1366 by 768 is no 16:9.
	CHECK(Plan.PlaceIn(1366, 768) == FPixelBox{0, 0, 1366, 768});
	CHECK(Plan.PlaceIn(0, 0).IsEmpty());
	Plan.ScreenWidth = 2560.0f;
	CHECK(Plan.PlaceIn(2560, 1080) == FPixelBox{0, 0, 2560, 1080});
	CHECK(Plan.PlaceIn(1280, 720) == FPixelBox{0, 90, 1280, 630});

	// Boxes grow by every pixel they touch; scissors that meet still do.
	Plan.ScreenWidth = 1920.0f;
	const FPlanScale Scale(Plan, 1366, 768);
	CHECK(Scale.Of({1, 1, 2, 2}) == FPixelBox{0, 0, 2, 2});
	CHECK(Scale.Cut({0, 0, 3, 3}).Right == Scale.Cut({3, 0, 9, 3}).Left);
	CHECK(FPixelBox{0, 0, 10, 10}.CutTo({4, 5, 20, 8}) == FPixelBox{4, 5, 10, 8});
	CHECK(FPixelBox{0, 0, 4, 4}.CutTo({4, 0, 8, 4}).IsEmpty());
}

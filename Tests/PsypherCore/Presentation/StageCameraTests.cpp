#include "Games/GameFiles.h"
#include "Presentation/DisplayList.h"
#include "Presentation/StageShadow.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/StageCamera.h"
#include "Support/StageCameraDrive.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	void Float(Tests::FOutcome& Out, float V) { Out.U32(Simulation::FloatBits(V)); }

	void CheckCamera(const FStageCameraLayout& Layout, bool HorizontalWall, std::string_view Expected)
	{
		constexpr std::array<FStageCameraPose, 6> Poses{{{-320.75f,-610.5f,0.35f}, {1700.5f,799.125f,0.875f},
			{680,60,1.25f}, {450,-330,1}, {1250,700,1}, {3500.25f,-1024,1.9f}}};
		Tests::FOutcome Out;
		const auto& B = Layout.Bounds;
		for (float V : {B.Left, B.Top, B.Right, B.Bottom, Layout.StageWidth, Layout.StageReach, Layout.FloorPeriod,
			Layout.FloorReach}) { Float(Out, V); }
		for (std::size_t I = 0; I < Layout.Lanes.size(); ++I)
		{
			Out.U32(static_cast<uint32>(I + 1));
			Float(Out, Layout.Lanes[I].LoopX);
		}
		for (std::size_t N = 0; N < Poses.size(); ++N)
		{
			FDisplayList List;
			// Distinguish an untouched view from an intentionally published identity camera.
			auto Projection = Simulation::FMatrix44::Identity();
			Projection.Rows[0][0] = 0.25f;
			for (auto& View : List.Settings)
			{
				View.View.Rows[2][2] = -3;
				SetProjection(View, Projection);
				SetViewport(View, 0, 0, 1024, 512);
			}
			constexpr std::array OffsetX{-25.f,25.f,7.25f};
			const auto Pose = ApplyStageCamera(List, Layout, {Poses[N], {OffsetX[N % 3], -35.125f + static_cast<float>(N)},
				N % 2 ? std::optional{std::array{485.125f, -82.25f}} : std::nullopt, N != 5, HorizontalWall});
			for (float V : {Pose.X, Pose.Y, Pose.Zoom}) { Float(Out, V); }
			const auto Frame = List.FinishFrame();
			for (std::size_t Id = 0; Id < Frame.Views().size(); ++Id)
			{
				const auto& Settings = Frame.Views()[Id].Settings;
				if (Settings.View.Rows[2][2] == -3) { continue; }
				Out.U32(static_cast<uint32>(Id));
				for (const auto& Row : Settings.View.Rows)
				{
					for (float V : Row) { Float(Out, V); }
				}
				CHECK(Settings.Clip.Rows == Simulation::Multiply(Settings.View, Projection).Rows);
				CHECK(Settings.Pixels.Rows == Simulation::Multiply(Settings.Clip, Settings.Viewport).Rows);
			}
		}
		CHECK(Out.Digest() == Expected);
	}

	void CheckFocusOnStage(const FStageCameraLayout& Layout, std::string_view Expected)
	{
		FDisplayList List;
		FStageCameraSequence Camera;
		FStageCameraInputs Inputs;
		Simulation::FMersenneTwister Random;
		Inputs.Player.emplace().Position = {1800, -650};
		EnterStageCamera(List, Layout, Camera, &*Inputs.Player);
		REQUIRE(Layout.CharacterView);
		Tests::FOutcome Out;
		for (int Tick = 0; Tick < 26; ++Tick)
		{
			Inputs.Player->Tracking->X = 1800.f + Tick * 3.f;
			Inputs.Player->Tracking->Y = -650.f + Tick * 0.75f;
			if (Tick == 3)
			{
				FStageCameraFocus Focus;
				Focus.Position = {1250, -900};
				Focus.Zoom = 1.375f;
				Focus.PositionIn = Focus.ZoomIn = Focus.PositionOut = Focus.ZoomOut = {0, 5};
				Camera.BeginFocus(Focus);
			}
			if (Tick == 14) { Camera.ReleaseFocus(4); }
			AdvanceStageCamera(List, Layout, Camera, Random, Inputs);
			for (float V : {Camera.Pose.X, Camera.Pose.Y, Camera.Pose.Zoom}) { Float(Out, V); }
			for (const auto& Row : List.Settings[*Layout.CharacterView].View.Rows)
			{
				for (float V : Row) { Float(Out, V); }
			}
		}
		CHECK(Out.Digest() == Expected);
	}
}

TEST_CASE("Stage camera limits and lane views match the original camera pass", "[Presentation]")
{
	constexpr std::array<std::string_view, 9> Expected{"cfff3fbdac23ef4a", "0f9f3a7d07acdcd0",
		"dd49d6f0914a1905", "b0359dd66b534b38", "d4f6cb68e0543806", "5e31659befd41b7d",
		"3a406caca26d95a8", "ad1fdfe2a03b64e4", "c4eafaec0e750692"};
	constexpr std::array<FCameraLimitFields, 5> Lines{{{{1700,-300},{850,-400}}, {{850,-400},{0,-150}},
		{{850,320},{1700,520}}, {{0,250},{850,320}}, {{850,350},{850,280}}}};
	FStageFields Stage;
	Stage.CamLimitMin = {-100, -220};
	Stage.CamLimitMax = {1800, 560};
	Stage.MinCameraZoom = 0.625f;
	Stage.MasterLoopTimes = 3;
	for (int N = 0; N < 9; ++N)
	{
		CAPTURE(N);
		std::array<FLaneFields, 4> Lanes{};
		Lanes[0].ScrollX = Lanes[0].ScrollY = 1;
		Lanes[0].LoopX = 1100.75f;
		Lanes[0].CharaLane = true;
		Lanes[0].LoopLane = N%2 != 0;
		Lanes[1].ScrollX = 0.375f;
		Lanes[1].ScrollY = -0.5f;
		Lanes[1].LoopX = 1100;
		Lanes[1].SyncCharaLane = Lanes[1].InvGameZoom = true;
		Lanes[2].ScrollX = 0.25f;
		Lanes[2].ScrollY = 0.125f;
		Lanes[2].LoopX = 600;
		Lanes[2].SyncMasterLoop = Lanes[2].AttachSpotTarget = true;
		Lanes[3].ScrollX = Lanes[3].ScrollY = 1;
		Lanes[3].LoopX = 600;
		Lanes[3].InvGameZoom = Lanes[3].AttachSpotTarget = Lanes[3].AttachPlayer = true;
		std::vector<FCameraLimitFields> Limits;
		if (N == 2 || N == 3) { Limits.assign(Lines.begin(), Lines.end()); }
		if (N == 7) { Limits = {{{1600,-100},{850,-100}}, {{850,-100},{0,-100}}}; }
		if (N == 8)
		{
			Limits = {{{1850,240},{850,240}}, {{850,-333},{-100,-333}},
				{{850,1024},{1850,1024}}, {{-100,256},{850,256}}};
		}
		const auto ActiveLanes = std::span(Lanes).subspan(N == 6 ? Lanes.size() : (N == 4 ? 1 : 0));
		const auto Wall = N == 5 ? std::optional{FStageCameraBounds{-300,-375,720,200}} : std::nullopt;
		const auto Layout = BuildStageCameraLayout(Stage, ActiveLanes, Limits, Wall);
		CheckCamera(Layout, N == 3 || N == 5, Expected[N]);
	}
}

TEST_CASE("Stage lane bounds use the two screen corners of the inverse pixel matrix", "[Presentation]")
{
	Tests::FOutcome Out;
	constexpr std::array<std::array<float, 2>, 4> Screens{{{800,448}, {1920,1080}, {3440,1440}, {600.5f,448.25f}}};
	for (int N = 0; N < 4; ++N)
	{
		auto M = Simulation::FMatrix44::Identity();
		M.Rows[0] = {static_cast<float>(0.51 + N), -0.25f, 0, 0};
		M.Rows[1] = {0.375f, static_cast<float>(0.8 - N), 0, 0};
		M.Rows[3] = {-127.75f, 22.12f, 0, 1};
		const auto B = StageLaneBounds(M, Screens[N][0], Screens[N][1]);
		for (float V : {B.Left, B.Right, B.Top, B.Bottom}) { Float(Out, V); }
		const auto Missing = StageShadowViewOf({}, B);
		CHECK(std::array{Missing.Left, Missing.Right, Missing.Top, Missing.Bottom} == std::array{0.f,0.f,0.f,0.f});
	}
	CHECK(Out.Digest() == "36d76888fb72002b");
}

TEST_CASE("Refined stage files supply their original camera limits and scrolling planes", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	constexpr std::array Paths{"Stage/Elrit/Area06_a_14.osb", "Stage/Valentine/Area54_18.osb", "Stage/Winterhorn/Area52_b_20.osb"};
	constexpr std::array Expected{"25169c309098ace6", "a36bb305e3d0cd73", "faed0b4062c08ad5"};
	constexpr std::array Focus{"bdf8ef67acbce9a6", "6aad8a1677423a54", "9da1f190e6d7ea8a"};
	for (std::size_t I = 0; I < Paths.size(); ++I)
	{
		CAPTURE(Paths[I]);
		const auto Layout = Tests::ReadCameraLayout(*Files, ReleasePlatform(Release), Paths[I]);
		CheckCamera(Layout, false, Expected[I]);
		CheckFocusOnStage(Layout, Focus[I]);
	}
}

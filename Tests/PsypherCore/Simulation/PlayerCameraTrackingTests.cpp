#include "Simulation/PlayerCameraTracking.h"
#include "Formats/RefinedParameters.h"
#include "Presentation/DisplayList.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/Outcome.h"
#include "Support/GameFiles.h"
#include "Support/StageCamera.h"
#include "Support/StageCameraDrive.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	enum class ECase { Walk, Crowd, Zoom, Fall, Override, Seam, ZoomLimits };
	constexpr FPlayerCameraStyle Style{4, {88,200,2,196}, {220,300,2,250}, 2000};

	std::vector<FPlayerCameraEnemy> Candidates(ECase Case, int N, std::array<float,2> Position)
	{
		std::vector<FPlayerCameraEnemy> Enemies;
		const auto Add = [&](float X, float Y, bool Priority, int State, int Flags, int ZoomClass, bool Fast) {
			const std::array At{Position[0] + X + (Case == ECase::Seam ? 3302.f : 0.f), Position[1] + Y};
			Enemies.push_back({At, At, State, ZoomClass, bool(Flags & 3), bool(Flags & 12), Priority, Fast});
		};
		if (Case == ECase::Zoom)
		{
			Add(N % 9 < 6 ? 599.f : 600.f, N % 8 < 6 ? 799.f : 800.f, true, 0, 1, 1 + N % 3, N % 7 == 0);
		}
		if (Case == ECase::ZoomLimits) { Add(40, 20, true, 0, 1, 2, N < 14); }
		if (Case != ECase::Crowd && Case != ECase::Seam) { return Enemies; }
		constexpr std::array<std::array<float,3>,6> X{{{-1500,-1000,-800}, {1500,1000,800}, {-1500,1000,0},
			{-999,500,450}, {-450,450,200}, {2000,2001,-1001}}};
		const int Row = N / 3 % 7;
		if (Row < 6)
		{
			constexpr std::array Y{0.f,900.f,80.f};
			for (int I=0; I<3; ++I)
			{
				Add(X[Row][I], Y[I], N % 10 >= 3 && (N / 7 + I) % 4 != 0, 0, 1 + I % 2, 1, false);
			}
		}
		for (int State : {7,10,11,15}) { Add(73, 1, true, State, 3, 2, false); }
		for (int Flags : {0,5,9}) { Add(47, 15, true, 0, Flags, 1, false); }
		return Enemies;
	}

	FPlayerCameraFrame Frame(ECase Case, int N, std::array<float, 2> Origin,
		FPlayerCameraTracking& T, std::vector<FPlayerCameraEnemy>& Enemies)
	{
		const int K = N % 12;
		FPlayerCameraMotion M;
		M.Position = {Origin[0] + N * 3.75f, Origin[1] + (K - 5) * 1.125f};
		constexpr std::array Moves{0.f,0.5f,4.f,12.f,23.f,-6.f};
		M.PreviousX = M.Position[0] - Moves[N % 6];
		if (Case == ECase::Seam && N % 2) { M.Position[0] -= 3302; }
		constexpr std::array Vx{0.f,6.f,-8.f};
		constexpr std::array Vy{0.f,-3.f,4.25f,10.f};
		M.Velocity = {Vx[N / 3 % 3], Vy[N / 3 % 4]};
		M.Facing = {N / 6 % 2 ? -1.f : 1.f, 1};
		M.Grounded = Case != ECase::Fall || K == 8 || K == 9;
		M.BlockLeft = K == 3;
		M.BlockRight = K == 5;
		M.UseMeleeLead = K == 8;
		M.Character = N / 5 % 2 ? 2 : 0;
		M.Action = K == 9 ? 7 : 0;
		M.StartLead = K == 1 || K == 2;
		M.SkipTracking = N == 13;
		const float Floor = Case == ECase::Fall ? (K < 6 ? 100000.f : 57.f) : 100.f;
		if (Case == ECase::Override)
		{
			if (N == 0 || N == 12)
			{
				T.Point = {M.Position[0] + 150, M.Position[1] - 70};
				T.PointWeight = T.PointWeightStart = 0.875f;
				T.PointWeightEnd = 0;
				T.PointTime = 0;
				T.PointDuration = 8;
			}
			if (K == 1) { T.Offset = {17.5f,-9.25f}; T.SnapHorizontal = true; }
		}
		T.StartLead = K == 4;
		Enemies = Candidates(Case, N, M.Position);
		return {M, Enemies, [Floor](float X, float) { return Floor + (X >= 400 ? 8.f : 0.f); },
			{K == 10, static_cast<uint8>(Case == ECase::ZoomLimits ? 2 : N / 6 % 3)}};
	}

	void Record(Tests::FOutcome& Out, const FPlayerCameraTracking& T)
	{
		Out.U32(static_cast<uint32>(T.Framing));
		Out.U32(static_cast<uint32>(T.Side));
		for (auto Count : {T.Counts.FarLeft, T.Counts.FarRight, T.Counts.NearLeft, T.Counts.NearRight}) { Out.U32(Count); }
		const auto Float = [&](float V) { Out.U32(Simulation::FloatBits(V)); };
		for (float V : {T.Pose.X, T.Pose.Y, T.Target[0], T.Target[1], T.Lead[0], T.Lead[1], T.TargetLeadX, T.StartLeadX,
			T.LeadTime, T.LeadSpeed, T.PreviousFacing[0], T.PreviousFacing[1]}) { Float(V); }
		Out.U32(T.LandingDelay);
		for (float V : {T.LandingFraction, T.Offset[0], T.Offset[1]}) { Float(V); }
		Out.U32(T.LandingTicks);
		Out.U8(T.WasGrounded);
		for (float V : {T.Pose.Zoom, T.TargetZoom, T.ZoomVelocity, T.PointWeight}) { Float(V); }
		Out.U32(T.PointTime);
		Out.U32(T.PointDuration);
		Out.U8(T.NearbyEnemy);
	}
}

TEST_CASE("Player camera tracking matches the original movement and enemy decisions", "[Simulation]")
{
	constexpr std::array Expected{"da90d02cf946469f", "d189391c2bab0420", "48a4f7d6a9fdec76",
		"2b4beaf0e29008bb", "b743de50ab7279b1", "59fcf2712e2c93d8", "3b6ef0705313c6c3"};
	FStageCameraLayout Stage;
	Stage.Loop = true;
	Stage.StageWidth = 3302;
	Stage.StageReach = 1651;
	FStageCameraSequence Camera;
	Camera.BaseZoom = Camera.Pose.Zoom = 0.625f;
	for (std::size_t I=0; I<Expected.size(); ++I)
	{
		CAPTURE(I);
		const auto Case = static_cast<ECase>(I);
		FPlayerCameraTracking T;
		T.Reset({{360,40}, FStageCameraPose{360,40,0.625f}, {}});
		if (Case == ECase::Fall) { T.LandingDelay = 177; }
		if (Case == ECase::ZoomLimits) { T.Pose.Zoom = T.TargetZoom = 0.92f; T.ZoomVelocity = -0.0049f; }
		Tests::FOutcome Out;
		for (int N=0; N<28; ++N)
		{
			std::vector<FPlayerCameraEnemy> Enemies;
			const auto F = Frame(Case, N, {360,40}, T, Enemies);
			if (Case == ECase::ZoomLimits)
			{
				Camera.SetMode(N % 12 == 3 ? EStageCameraMode::Focus : EStageCameraMode::Follow);
				Camera.FollowCountdown = N % 12 == 4 ? 1 : 0;
				if (N == 14) { T.ZoomVelocity = 0.0079f; }
			}
			T.Advance(Stage, Camera, F.Motion, F.Enemies, F.FloorHeight, Style, F.Options);
			Record(Out, T);
		}
		CHECK(Out.Digest() == Expected[I]);
	}
}

TEST_CASE("Tracked player movement feeds the camera and character lane on Refined stages", "[Presentation][GameData]")
{
	using namespace Psypher::Presentation;
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Platform = ReleasePlatform(Release);
	const auto Bytes = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Bytes);
	const auto Parameters = ReadRefinedParameters(*Bytes, Platform);
	REQUIRE(Parameters);
	const auto Tuning = FPlayerCameraStyle::FromParameters(*Parameters);
	constexpr std::array Paths{"Stage/Elrit/Area06_a_14.osb", "Stage/Valentine/Area54_18.osb", "Stage/Winterhorn/Area52_b_20.osb"};
	constexpr std::array<std::array<float, 2>, 3> Origins{{{2800,-780}, {400,-320}, {600,-1120}}};
	constexpr std::array Expected{"c51b1b1278432b75", "f03dc0d9daecd7cb", "c92513747d8e199b"};
	for (std::size_t I = 0; I < Paths.size(); ++I)
	{
		CAPTURE(Paths[I]);
		const auto Layout = Tests::ReadCameraLayout(*Files, Platform, Paths[I]);
		REQUIRE(Layout.CharacterView);
		FDisplayList List;
		FStageCameraSequence Camera;
		Simulation::FMersenneTwister Random;
		FStageCameraPlayer Player{Origins[I], {}, {}};
		EnterStageCamera(List, Layout, Camera, &Player);
		FPlayerCameraTracking Tracking;
		Tracking.Reset(Player);
		Tests::FOutcome Out;
		for (int N = 0; N < 24; ++N)
		{
			if (N == 6)
			{
				FStageCameraFocus Focus;
				Focus.Position = {Origins[I][0] + 135, Origins[I][1] - 85};
				Focus.Zoom = 1.375f;
				Focus.PositionIn = Focus.ZoomIn = Focus.PositionOut = Focus.ZoomOut = {0, 3};
				Camera.BeginFocus(Focus);
			}
			if (N == 15) { Camera.ReleaseFocus(4); }
			std::vector<FPlayerCameraEnemy> Enemies;
			const auto F = Frame(ECase::Crowd, N, Origins[I], Tracking, Enemies);
			AdvanceTrackedStageCamera(List, Layout, Camera, Random, Tracking, Tuning, F);
			for (const auto& Row : List.Settings[*Layout.CharacterView].View.Rows)
			{
				for (float V : Row) { Out.U32(Simulation::FloatBits(V)); }
			}
			for (float V : {Camera.Pose.X, Camera.Pose.Y, Camera.Pose.Zoom}) { Out.U32(Simulation::FloatBits(V)); }
		}
		CHECK(Out.Digest() == Expected[I]);
	}

	const auto Layout = Tests::ReadCameraLayout(*Files, Platform, "Stage/Winterhorn/Area02_a_19.osb");
	REQUIRE(Layout.MinimumZoom == 1.f);
	FDisplayList List;
	Simulation::FMersenneTwister Random;
	FStageCameraSequence Camera;
	FStageCameraPlayer Player{{650,-400}, {}, {}};
	EnterStageCamera(List, Layout, Camera, &Player);
	FPlayerCameraTracking Tracking;
	Tracking.Reset(Player);
	Camera.FollowCountdown = 0;
	for (int N = 0; N < 6; ++N)
	{
		std::vector<FPlayerCameraEnemy> Enemies;
		auto F = Frame(ECase::Walk, N, Player.Position, Tracking, Enemies);
		F.Options.ZoomSetting = 1;
		AdvanceTrackedStageCamera(List, Layout, Camera, Random, Tracking, Tuning, F);
		CHECK(Tracking.Pose.Zoom == (N % 2 ? 1.f : 0.92f));
		CHECK(Camera.Pose.Zoom == 1.f);
	}
}

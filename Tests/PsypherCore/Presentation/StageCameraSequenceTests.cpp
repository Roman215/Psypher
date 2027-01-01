#include "Presentation/DisplayList.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/Outcome.h"
#include "Support/StageCameraDrive.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	enum class ECase { Follow, Fallback, Horizontal, Scroll, Point, Actor, Lost, Interrupt, Replace,
		ScrollFocus, Split, LostPlayer, Freeze, Anchor, Short, HorizontalFocus, StopScrollFocus };

	FStageCameraLayout Stage()
	{
		FStageFields Fields;
		Fields.CamLimitMin = {-100, -220};
		Fields.CamLimitMax = {1800, 560};
		Fields.MinCameraZoom = 0.625f;
		Fields.MasterLoopTimes = 3;
		FLaneFields Lane;
		Lane.ScrollX = Lane.ScrollY = 1;
		Lane.LoopX = 1100.75f;
		Lane.CharaLane = Lane.LoopLane = true;
		return BuildStageCameraLayout(Fields, std::span(&Lane, 1), {});
	}

	FStageCameraInputs Inputs(ECase Case, int Tick)
	{
		FStageCameraInputs Input;
		const float N = static_cast<float>(Tick);
		FStageCameraPlayer Player;
		Player.Position = {3070 + N * 0.75f, 50 - N * 0.5f};
		if (Case != ECase::Fallback)
		{
			constexpr std::array Zooms{0.125f, 0.875f, 1.125f, 3.625f};
			Player.Tracking = {3000 + N * 1.25f, 36 - N * 1.125f,
				Case == ECase::Follow || Case == ECase::Horizontal ? Zooms[Tick % 4] : 0.875f};
			Player.TrackingOffset = {1.375f, -12.625f};
		}
		if (Case != ECase::LostPlayer || Tick < 6 || Tick > 8) { Input.Player = Player; }
		if (Case != ECase::Lost || Tick < 6)
		{
			Input.Subject = {7, {42 + N * 1.125f, 80 - N * 1.25f}, {}};
			const auto Pos = Input.Subject->Position;
			Input.Subject->Anchor = Tick % 2 ? Pos : std::array{Pos[0] + 14.f, Pos[1] + 11.f};
		}
		Input.InterruptFocus = Case == ECase::Interrupt && Tick == 5;
		Input.EndScroll = (Case == ECase::Scroll || Case == ECase::StopScrollFocus) && Tick >= 10;
		Input.KeepFrozen = Case == ECase::Freeze && Tick < 5;
		return Input;
	}

	void Request(FStageCameraSequence& Sequence, ECase Case)
	{
		FStageCameraFocus Focus;
		Focus.Position = {155, -83};
		Focus.Zoom = 1.75f;
		Focus.PositionIn = Focus.ZoomIn = Focus.PositionOut = Focus.ZoomOut = {0, 8};
		if (Case == ECase::Actor || Case == ECase::Lost || Case == ECase::Split || Case == ECase::Anchor) { Focus.Subject = 7; }
		Focus.UseSubjectAnchor = Case == ECase::Anchor;
		if (Case == ECase::Short) { Focus.PositionIn = Focus.ZoomIn = Focus.PositionOut = Focus.ZoomOut = {0, 0}; }
		if (Case == ECase::Point || Case == ECase::Short || Case == ECase::HorizontalFocus) { Focus.HoldTicks = 2; }
		if (Case == ECase::Split)
		{
			Focus.PositionIn = {1, 6};
			Focus.ZoomIn = {3, 10};
			Focus.PositionOut = {3, 7};
			Focus.ZoomOut = {0, 6};
			Focus.ScaleOffsetByInverseZoom = Focus.SymmetricZoomIn = true;
		}
		Sequence.BeginFocus(Focus);
	}
}

TEST_CASE("Camera target modes follow the original through focus and stage confinement", "[Presentation]")
{
	constexpr std::array Expected{"0250b94ccc79e589", "c64674f99fac4144", "cc2c520cdc91fb79", "bf7736c74b3452be",
		"1594aebe890c6c0b", "c84563ccc89457d0", "dc766f82a5dd4a0f", "11e561b516579d78", "ddbb1009a5658f7f",
		"853cb14489394cb3", "2de4854477483d66", "37ee04af3f09259c", "d79c7299f5ac938f", "261f49f49208386b",
		"49bdc1e3e0db5356", "88a5fa043912c3e7", "55a4a58b3b0c39f0"};
	const auto Layout = Stage();
	for (std::size_t I = 0; I < Expected.size(); ++I)
	{
		CAPTURE(I);
		const auto Case = static_cast<ECase>(I);
		Simulation::FMersenneTwister Random;
		FStageCameraSequence Sequence;
		Sequence.Pose = {260,-16,0.8f};
		Sequence.ScrollSpeed = 6;
		Sequence.FollowCountdown = 3;
		const bool Scroll = Case == ECase::Scroll || Case == ECase::ScrollFocus || Case == ECase::StopScrollFocus;
		const bool Horizontal = Case == ECase::Horizontal || Case == ECase::HorizontalFocus;
		Sequence.SetMode(Scroll ? EStageCameraMode::Scroll : Horizontal ? EStageCameraMode::FollowX : EStageCameraMode::Follow);
		FDisplayList List;
		Tests::FOutcome Out;
		for (int Tick = 0; Tick < 42; ++Tick)
		{
			if ((Tick == 2 && Case >= ECase::Point && Case != ECase::Freeze) || (Tick == 6 && Case == ECase::Replace))
			{
				Request(Sequence, Case);
			}
			if (Tick == 20 && Case == ECase::Anchor) { Sequence.ReleaseFocus(3); }
			if (Tick == 20 && (Case == ECase::Actor || Case == ECase::Replace || Case == ECase::Split || Case == ECase::ScrollFocus))
			{
				Sequence.ReleaseFocus();
			}
			if (Tick == 2 && Case == ECase::Freeze) { Sequence.Frozen = true; }
			AdvanceStageCamera(List, Layout, Sequence, Random, Inputs(Case, Tick), {}, Tick % 3 != 0);
			Out.U16(static_cast<uint16>(Sequence.Mode()));
			Out.U16(static_cast<uint16>(Sequence.Phase()));
			Out.U32(Sequence.ModeTicks());
			Out.U32(Sequence.PhaseTicks());
			Out.U8(Sequence.Frozen);
			Out.U8(Sequence.HoldingFocus());
			Out.U32(Sequence.FollowCountdown);
			for (float F : {Sequence.Pose.X, Sequence.Pose.Y, Sequence.Pose.Zoom}) { Out.U32(Simulation::FloatBits(F)); }
			CHECK(List.Settings[46].View.Rows == List.Settings[1].View.Rows);
		}
		CHECK(Out.Digest() == Expected[I]);
	}
}

TEST_CASE("Stage camera entrance publishes the initial pose and seeds player tracking", "[Presentation]")
{
	Tests::FOutcome Out;
	const auto Layout = Stage();
	for (int Case = 0; Case < 3; ++Case)
	{
		FDisplayList List;
		FStageCameraSequence Sequence;
		Sequence.Pose = {260,-16,0.8f};
		Sequence.FollowCountdown = 3;
		Sequence.ScrollSpeed = 6;
		FStageCameraPlayer Player{{270,-315}, FStageCameraPose{19,31,2}, {-10,20}};
		EnterStageCamera(List, Layout, Sequence, Case == 2 ? nullptr : &Player, Case == 1 ? std::optional{6.f} : std::nullopt);
		for (float F : {Sequence.Pose.X, Sequence.Pose.Y, Sequence.Pose.Zoom, Sequence.ScrollSpeed})
		{
			Out.U32(Simulation::FloatBits(F));
		}
		Out.U32(Sequence.FollowCountdown);
		Out.U16(static_cast<uint16>(Sequence.Mode()));
		for (float F : {Player.Tracking->X, Player.Tracking->Y, Player.Tracking->Zoom, Player.TrackingOffset[0], Player.TrackingOffset[1]})
		{
			Out.U32(Simulation::FloatBits(F));
		}
	}
	CHECK(Out.Digest() == "6f575dd66330e223");
}

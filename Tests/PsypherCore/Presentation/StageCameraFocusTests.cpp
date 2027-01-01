#include "Formats/RefinedParameters.h"
#include "Games/GameFiles.h"
#include "Presentation/DisplayList.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/StageCamera.h"
#include "Support/StageCameraDrive.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	struct FFixture
	{
		FStageCameraSequence Camera;
		FStageCameraInputs Inputs;
		FStageCameraLayout Layout;
		FDisplayList List;
		Simulation::FMersenneTwister Random;

		explicit FFixture(bool Scroll = false)
		{
			FStageFields Stage;
			Stage.CamLimitMin = {-100, -220};
			Stage.CamLimitMax = {1800, 560};
			Stage.MinCameraZoom = 0.625f;
			Stage.MasterLoopTimes = 3;
			FLaneFields Lane;
			Lane.ScrollX = Lane.ScrollY = 1;
			Lane.LoopX = 1100.75f;
			Lane.CharaLane = Lane.LoopLane = true;
			Layout = BuildStageCameraLayout(Stage, std::span(&Lane, 1), {});
			Camera.SetMode(Scroll ? EStageCameraMode::Scroll : EStageCameraMode::Follow);
			Camera.Pose = {260, -16, 0.8f};
			Camera.ScrollSpeed = 6;
			Camera.FollowCountdown = 3;
			Inputs.Player = {{550,-80}, FStageCameraPose{540,-90,0.875f}, {}};
			Inputs.Subject = {2, {630,-120}, {}, 9};
		}

		void Tick(Tests::FOutcome* Out, Tests::FOutcome* Poses = nullptr)
		{
			AdvanceStageCamera(List, Layout, Camera, Random, Inputs);
			if (!Out) { return; }
			Out->U16(static_cast<uint16>(Camera.Mode()));
			Out->U16(static_cast<uint16>(Camera.Phase()));
			auto& Pose = Poses ? *Poses : *Out;
			for (float V : {Camera.Pose.X, Camera.Pose.Y, Camera.Pose.Zoom}) { Pose.U32(Simulation::FloatBits(V)); }
		}
	};

	enum class ECase { Point, Object, Action, Lost, Replace, Blocked, Extend, Unsigned, Snap };

	void CheckTask(ECase Case, std::string_view ExpectedState, std::string_view ExpectedPose)
	{
		FFixture F;
		auto& Camera = F.Camera;
		FCameraFocusTaskRequest Request;
		Request.Position = {60, -30};
		Request.MoveTicks = Request.HoldTicks = 3;
		Request.RequestPause = true;
		if (Case == ECase::Object || Case == ECase::Action || Case == ECase::Lost ||
			Case == ECase::Replace || Case == ECase::Unsigned) { Request.Subject = 2; }
		if (Case == ECase::Action) { Request.ExpectedAction = 0x10009; }
		if (Case == ECase::Unsigned) { Request.HoldTicks = -9; }
		uint64 First = 0, Current = 0;
		FObjectPauseTimer Pause;
		Tests::FOutcome Out, Poses;
		for (int N = 0; N < 23; ++N)
		{
			Out.U8(Pause.ApplyRequests());
			Pause.Tick();
			Out.U32(static_cast<uint32>(Pause.RemainingTicks()));
			if (N == 0 || N == 6) { Pause.Request(7); }
			if (N == 0)
			{
				const auto Task = Camera.StartFocusTask(Request, EFocusUiState::Ready, F.Inputs, Pause);
				REQUIRE(Task);
				Current = First = *Task;
			}
			if (Case == ECase::Replace && N == 2)
			{
				Request.Subject.reset();
				Request.Zoom = 1.5f;
				Request.HoldTicks = 4;
				const auto Task = Camera.StartFocusTask(Request, EFocusUiState::Ready, F.Inputs, Pause);
				REQUIRE(Task);
				Current = *Task;
			}
			if (Case == ECase::Blocked && N >= 1 && N <= 3)
			{
				auto Inputs = F.Inputs;
				Inputs.InterruptFocus = N == 3;
				constexpr std::array Ui{EFocusUiState::Unavailable, EFocusUiState::BlockingScreen, EFocusUiState::Ready};
				REQUIRE_FALSE(Camera.StartFocusTask(Request, Ui[N - 1], Inputs, Pause));
			}
			if (N == 5 && Case == ECase::Lost) { F.Inputs.Subject.reset(); }
			if (N == 13 && F.Inputs.Subject) { F.Inputs.Subject->Action = 10; }
			if (N == 6 && Case == ECase::Extend) { Camera.SetFocusTaskHold(Current, 6); }
			if (N == 4 && (Case == ECase::Replace || Case == ECase::Unsigned)) { Camera.EndFocusTask(First); }
			if (N == 4 && Case == ECase::Snap) { Camera.ResumePlayerFollow(F.Inputs.Player); }
			Out.U32(static_cast<uint32>(Pause.PendingTicks()));
			F.Tick(&Out, &Poses);
			if (N != 1 && N != 2) { Camera.StepFocusTask(F.Inputs.Subject, Pause); }
			Out.U8(Camera.FocusTaskActive(Current));
			Out.U32(static_cast<uint32>(Pause.PendingTicks()));
		}
		CHECK(Out.Digest() == ExpectedState);
		CHECK(Poses.Digest() == ExpectedPose);
	}

	void CheckStage(FStageCameraLayout Layout, const FRefinedParameters& Params, std::string_view Expected)
	{
		FFixture F;
		F.Layout = std::move(Layout);
		F.Inputs.Player->Position = {1800, -650};
		EnterStageCamera(F.List, F.Layout, F.Camera, &*F.Inputs.Player);
		const FStageCameraSubject Player{1, F.Inputs.Player->Position, {}, 0};
		const FStageCameraSubject Actor{2, {630,-120}, {}, 9};
		FObjectPauseTimer Pause;
		FCameraFocusTaskRequest Request;
		Request.Position = {60, -30};
		Request.MoveTicks = Request.HoldTicks = 3;
		Request.RequestPause = true;
		uint64 LastTask = 0;
		Tests::FOutcome Out;
		for (int N = 0; N < 29; ++N)
		{
			if (N == 0 || N == 12)
			{
				if (N == 12) { Request.Subject = Actor.Id; Request.ExpectedAction = 0x10009; }
				const auto Task = F.Camera.StartFocusTask(Request, EFocusUiState::Ready, F.Inputs, Pause);
				REQUIRE(Task);
				LastTask = *Task;
			}
			if (N == 3) { F.Camera.FrameCounter(ECounterView::VendorSell, Player.Id, -1, Params); }
			if (N == 15) { F.Camera.FrameStageClear(Player.Id); }
			if (N == 17) { F.Camera.EndFocusTask(LastTask); }
			if (N == 20) { F.Camera.FrameScenePoint(Player.Id, Player.Position, {60, -30}); }
			if (N == 24) { F.Camera.ResumePlayerFollow(F.Inputs.Player); }
			F.Inputs.Subject = N >= 12 && N < 15 ? Actor : Player;
			F.Tick(&Out);
			for (const auto& Row : F.List.Settings[46].View.Rows)
			{
				for (float V : Row) { Out.U32(Simulation::FloatBits(V)); }
			}
			F.Camera.StepFocusTask(Actor, Pause);
		}
		CHECK(Out.Digest() == Expected);
	}
}

TEST_CASE("Focus tasks follow their actor and release in the drawing pass", "[Presentation]")
{
	// Original camera modes, poses, task lifetime and pending pause requests, made by the oracle.
	constexpr std::array States{"04ee06c4962965ed", "84339afef48b24ad", "f1d2e8f944da96b9",
		"119ebfafc8ce51b6", "3633b77b24ab0d8f", "04ee06c4962965ed", "0747918b5278d393",
		"100396e62919a35e", "5b68621d74b682dd"};
	constexpr std::array Poses{"59c1504f36e7ef2e", "2c4d1750a8949479", "b50143b156fcaca0",
		"ff4d5a913b8fd647", "d26cf440d2ef89b2", "59c1504f36e7ef2e", "ea2edbb6e9dacf4f",
		"c33e972016b6f520", "04f8c9da4ca3b86a"};
	for (std::size_t I = 0; I < States.size(); ++I)
	{
		CAPTURE(I);
		CheckTask(static_cast<ECase>(I), States[I], Poses[I]);
	}
}

TEST_CASE("Stage clear and counter framing match the original through the return to play", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Bytes = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Bytes);
	const auto Params = ReadRefinedParameters(*Bytes, ReleasePlatform(Release));
	REQUIRE(Params);
	constexpr std::array Expected{"890c87ee856b12e4", "30b705df24d45f7c", "240e80b6d94f8cf4",
		"e0c15e914ee291cd", "bdd0bc282a4aa519", "579c2dd36fb3b759", "0455be9c410ecfd4",
		"fe936d1f62625d88", "fb564dad0b6e942c", "1072cc487ee27237", "ed14ed34ec4073e2",
		"72e72d6bfe8a5017", "226dee9867f2188b", "c188be5e46ad312f", "2f5a35456106f3d2", "eb60331bcf4cef65"};
	constexpr std::array Samples{0, 1, 5, 12, 26, 50, 60, 91, 150, 250, 340, 400, 650, 941, 943};
	for (int I = 0; I < static_cast<int>(Expected.size()); ++I)
	{
		CAPTURE(I);
		const bool Left = I % 2 != 0;
		FFixture F(Left);
		constexpr uint32 PlayerId = 1;
		F.Inputs.Subject = {PlayerId, F.Inputs.Player->Position, {}, 0};
		switch (I / 2)
		{
		case 0: F.Camera.FrameStageClear(PlayerId); break;
		case 6: F.Camera.FramePlayerOffset(PlayerId, {64, -120}); break;
		case 7: F.Camera.FrameScenePoint(PlayerId, F.Inputs.Player->Position, {60, -30}); break;
		default: F.Camera.FrameCounter(static_cast<ECounterView>(I / 2 - 1), PlayerId, Left ? -1.f : 1.f, *Params); break;
		}
		Tests::FOutcome Out;
		int NextTick = 0;
		for (int Sample : Samples)
		{
			while (NextTick < Sample) { F.Tick(nullptr); ++NextTick; }
			F.Tick(&Out);
			++NextTick;
		}
		F.Camera.ReleaseFocus();
		for (int N = 0; N < 83; ++N) { F.Tick(&Out); }
		CHECK(Out.Digest() == Expected[I]);
	}
	constexpr std::array Stages{"Stage/Elrit/Area06_a_14.osb", "Stage/Valentine/Area54_18.osb",
		"Stage/Winterhorn/Area52_b_20.osb"};
	constexpr std::array StageResults{"e669676b9ce3b3d8", "bdef56d1bdfb863c", "7cec71cad845f55d"};
	for (std::size_t I = 0; I < Stages.size(); ++I)
	{
		CAPTURE(Stages[I]);
		CheckStage(Tests::ReadCameraLayout(*Files, ReleasePlatform(Release), Stages[I]), *Params, StageResults[I]);
	}
}

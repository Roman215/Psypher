#include "Formats/RefinedParameters.h"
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
	using enum ECameraShakeAxis;

	void Record(Tests::FOutcome& Out, const std::array<float, 2>& Offset)
	{
		for (float V : Offset) { Out.U32(Simulation::FloatBits(V)); }
	}

	void Waves(int Case, int Tick, FStageCameraShake& Shake)
	{
		if (Case == 0 && Tick % 22 == 0)
		{
			Shake.QueuePreset((Tick / 22) % 2 ? Horizontal : Vertical, (Tick / 22) % 3);
		}
		if (Case == 1)
		{
			if (!Tick)
			{
				for (int I = 0; I < 9; ++I)
				{
					const auto Speed = static_cast<float>(I + 1);
					Shake.Queue(I % 2 ? Horizontal : Vertical, {0, 100, I % 2 ? -Speed : Speed, 0.75f, I + 2});
				}
			}
			if (Tick == 1 || Tick == 2 || Tick == 4) { Shake.Queue(Horizontal, {0, 100, 32, 0.5f, 6}); }
		}
		if (Case == 2 && !Tick)
		{
			Shake.Queue(Horizontal, {0, 8, -4, 0.5f, 5});
			Shake.Queue(Horizontal, {0, 8, 4, 0.5f, 9});
			Shake.Queue(Vertical, {0, 8, 0.1f, 0.5f, 17});
			Shake.Queue(Vertical, {0, 8, -0.099f, 0.5f, 40});
		}
		if (Case == 3 && !Tick)
		{
			Shake.Queue(Vertical, {0, 12, 6, 0.75f, -1});
			Shake.Queue(Horizontal, {0, 24, -8, 0.75f, 8});
		}
		if (Case == 4)
		{
			if (Tick == 0 || Tick == 6 || Tick == 25) { Shake.PatternActive = true; }
			if (Tick == 0 || Tick == 18) { Shake.RandomTicks = 7 + Tick; }
			if (Tick == 3) { Shake.QueuePreset(Horizontal, 2); }
		}
	}

	void CheckStage(const FStageCameraLayout& Layout, const FRefinedParameters& Params, std::string_view Expected)
	{
		FDisplayList List;
		FStageCameraSequence Camera;
		FStageCameraInputs Inputs;
		Inputs.Player.emplace().Position = {1800, -650};
		Simulation::FMersenneTwister Random;
		Tests::FOutcome Out;
		EnterStageCamera(List, Layout, Camera, &*Inputs.Player);
		for (int Tick = 0; Tick < 28; ++Tick)
		{
			if (Tick == 0 || Tick == 9)
			{
				Camera.Shake.Queue(Horizontal, {0, 64, 30, 0.875f, 22});
				Camera.Shake.QueueSkill(1, -1, Params);
			}
			if (Tick == 7) { Camera.Shake.QueuePreset(Vertical, 2); }
			Inputs.SuspendShake = Tick >= 3 && Tick < 6;
			if (Tick == 12) { EnterStageCamera(List, Layout, Camera, &*Inputs.Player); }
			else if (Tick == 16 || Tick == 17)
			{
				Camera.Shake.Queue(Vertical, {0, 24, 20, 0.75f, 10});
				if (Tick == 17) { AdvanceStageCameraDrawing(List, Layout, Camera, Random, Inputs.Player->Position); }
			}
			else { AdvanceStageCamera(List, Layout, Camera, Random, Inputs); }
			Record(Out, Camera.Shake.Offset());
			for (float V : {Camera.Pose.X, Camera.Pose.Y, Camera.Pose.Zoom}) { Out.U32(Simulation::FloatBits(V)); }
			for (const auto& Row : List.Settings[46].View.Rows)
			{
				for (float V : Row) { Out.U32(Simulation::FloatBits(V)); }
			}
		}
		CHECK(Out.Digest() == Expected);
	}
}

TEST_CASE("Camera shake combines damped waves and advances the shared random stream", "[Simulation]")
{
	// The original's per-tick offsets and next random word, made by the oracle.
	constexpr std::array Expected{"879ec94d66a977e5", "eef51ae257c11ad9", "9d49f0e79df28f08",
		"d1b7a7954f65d1d3", "65501c1f4698da01"};
	for (int I = 0; I < static_cast<int>(Expected.size()); ++I)
	{
		CAPTURE(I);
		FStageCameraShake Shake;
		Simulation::FMersenneTwister Random;
		Tests::FOutcome Out;
		for (int Tick = 0; Tick < 130; ++Tick)
		{
			Waves(I, Tick, Shake);
			Shake.Advance(Random);
			Record(Out, Shake.Offset());
		}
		Out.U32(Random.Next());
		CHECK(Out.Digest() == Expected[I]);
	}
}

TEST_CASE("Skill impacts and stage views carry the original camera shake", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Bytes = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Bytes);
	const auto Platform = ReleasePlatform(Release);
	const auto Params = ReadRefinedParameters(*Bytes, Platform);
	REQUIRE(Params);
	FStageCameraShake Shake;
	Simulation::FMersenneTwister Random;
	Tests::FOutcome Out;
	for (int Tick = 0; Tick < 130; ++Tick)
	{
		if (Tick % 14 == 0) { Shake.QueueSkill(Tick / 14, Tick % 28 ? 1.f : -1.f, *Params); }
		Shake.Advance(Random);
		Record(Out, Shake.Offset());
	}
	Out.U32(Random.Next());
	CHECK(Out.Digest() == "dd8be21594c72ae1");
	constexpr std::array Paths{"Stage/Elrit/Area06_a_14.osb", "Stage/Valentine/Area54_18.osb", "Stage/Winterhorn/Area52_b_20.osb"};
	constexpr std::array Expected{"c32b34fc7fbf6caa", "2d031431e5ad17b2", "cf7e33f9ffb8c91d"};
	for (std::size_t I = 0; I < Paths.size(); ++I)
	{
		CAPTURE(Paths[I]);
		CheckStage(Tests::ReadCameraLayout(*Files, Platform, Paths[I]), *Params, Expected[I]);
	}
}

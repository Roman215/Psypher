#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Simulation/StageFloors.h"
#include "Simulation/StageGeometry.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <bit>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** What she has from a frame on. */
	struct FHad
	{
		int32 Frame, Level, Experience;
	};

	// A little more as the display goes, a level gained, then several at once.
	constexpr FHad Had[] = {{0, 5, 420}, {128, 5, 470}, {400, 6, 640}, {800, 9, 1500}};
	constexpr int32 Frames = 1100;

	FStageCameraLayout Stage()
	{
		FStageFields Fields;
		Fields.CamLimitMin = {-3000, -1500};
		Fields.CamLimitMax = {3000, 400};
		Fields.MasterLoopTimes = 1;
		Fields.MinCameraZoom = 0.8f;
		FFloorFields Floor;
		Floor.Material = 3;
		Floor.Point0 = {-3000, 0};
		Floor.Point1 = {3000, 0};
		Floor.LinkXL = Floor.LinkXR = 100000;
		std::vector<FItem> Items = {{EItemKind::Floor, {}, 0, Floor, {}}};
		FItemTree Tree{{}, {EItemKind::StageTree, {}, 0, FStageTreeFields{}, {{EItemKind::Stage, {}, 0, Fields,
			std::move(Items)}}}};
		auto Layout = BuildStageGeometry(Tree, {});
		REQUIRE(Layout);
		Layout->Walls = FStageWallCollision{};
		return std::move(*Layout);
	}
}

TEST_CASE("The player's experience is counted up and shown for as long as in the original", "[ExperienceGauge][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	FCharacterFields Row;
	Row.ObjType = 2;
	const auto File = Files->Read(RefinedActorAssets(Row)->Animation);
	REQUIRE(File);
	const auto Body = ReadFmbs(*File);
	REQUIRE(Body);

	FStageCameraLayout Geometry = Stage();
	Simulation::FMersenneTwister Random;
	Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
	const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(0, *Body, *Parameters, Random);
	FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
	Objects.Add(*Player);
	Player->Enter(0, 0, 1, Had[0].Level);
	FLogicalInputs Inputs;
	Objects.MenuInputs = &Inputs;

	FOutcome Out;
	const FHad* Next = Had;
	for (int32 Frame = 0; Frame < Frames; ++Frame)
	{
		if (Next != std::end(Had) && Next->Frame == Frame)
		{
			Player->SetLevel(Next->Level);
			Player->Experience = Next->Experience;
			++Next;
		}
		Inputs.Advance({});
		Player->SetFrame({&Inputs, true});
		Objects.Frame();
		const FExperienceGauge& Shown = Objects.Screens.Experience;
		Out.U8(Shown.WindowAlpha());
		Out.U32(static_cast<uint32>(Shown.StaysFor()));
		Out.U32(static_cast<uint32>(Shown.ShownLevel()));
		Out.U32(std::bit_cast<uint32>(Shown.ShownExperience()));
	}
	CHECK(Out.Digest() == "578c3004e17e1d8b");

	// Kept away by the options it stays gone, or goes, while the bar counts on; let back in it shows what it missed.
	const FExperienceGauge& Shown = Objects.Screens.Experience;
	const auto Run = [&](int32 For)
	{
		for (int32 Frame = 0; Frame < For; ++Frame)
		{
			Inputs.Advance({});
			Player->SetFrame({&Inputs, true});
			Objects.Frame();
		}
	};
	REQUIRE(Shown.WindowAlpha() == 0);
	Objects.Settings.Options.bNoExperience = true;
	Player->Experience += 40;
	const float Before = Shown.ShownExperience();
	for (int32 Frame = 0; Frame < 200; ++Frame)
	{
		Run(1);
		CHECK(Shown.WindowAlpha() == 0);
	}
	CHECK(Shown.ShownExperience() == Before + 40.0f);
	Objects.Settings.Options.bNoExperience = false;
	Run(30);
	CHECK(Shown.FullyShown());
	Objects.Settings.Options.bNoExperience = true;
	Run(12);
	CHECK(Shown.WindowAlpha() == 0);
}

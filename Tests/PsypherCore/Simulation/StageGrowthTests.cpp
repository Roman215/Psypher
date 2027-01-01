#include "Formats/Fmbs.h"
#include "Formats/ItemTree.h"
#include "Formats/RefinedParameters.h"
#include "Games/GameFiles.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Props/StageGrowth.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Simulation/StageGeometry.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <bit>
#include <vector>

using namespace Psypher;

namespace
{
	constexpr uint32 RideThrough = 1;
	constexpr uint32 Records = 10, Cases = 40, Seed = 0x47524F57;

	struct FGrownFloor
	{
		std::array<float, 2> Start, End;
		uint32 Flags = 0;
	};

	/** A stage of these floors, its camera limits around them, as the oracle's: looping or not. */
	FStageCameraLayout StageOf(const std::vector<FGrownFloor>& Floors, float Left, float Right, bool bLoops)
	{
		FStageFields Fields;
		Fields.CamLimitMin = {Left, Floors.front().Start[1] - 1500};
		Fields.CamLimitMax = {Right, Floors.front().Start[1] + 400};
		Fields.MasterLoopTimes = 1;
		std::vector<FItem> Items;
		for (const FGrownFloor& Grown : Floors)
		{
			FFloorFields Floor;
			Floor.Material = 3;
			Floor.Point0 = Grown.Start;
			Floor.Point1 = Grown.End;
			Floor.Flags = Grown.Flags;
			Floor.ShadowGroup = static_cast<uint8>(Items.size());
			Floor.LinkXL = Floor.LinkXR = 100000;
			Items.push_back({EItemKind::Floor, {}, 0, Floor, {}});
		}
		FItemTree Tree{{}, {EItemKind::StageTree, {}, 0, FStageTreeFields{}, {{EItemKind::Stage, {}, 0, Fields,
			std::move(Items)}}}};
		auto Layout = BuildStageGeometry(Tree, {});
		REQUIRE(Layout);
		if (bLoops)
		{
			Layout->Loop = true;
			Layout->StageWidth = Layout->FloorPeriod = Right - Left;
			Layout->StageReach = Layout->FloorReach = (Right - Left) * 0.5f;
			std::vector<FStageFloorItem> Active;
			for (const FItem& Item : Tree.Root.Children.front().Children)
			{
				Active.push_back({std::get<FFloorFields>(Item.Fields)});
			}
			REQUIRE_FALSE(Layout->BindFloors(Active));
		}
		return std::move(*Layout);
	}

	/** Five kinds' draws by record: some given, the rest by chance. */
	std::vector<std::array<FMandraDraw, 5>> Draws()
	{
		std::vector<std::array<FMandraDraw, 5>> Out(Records);
		for (uint32 Record = 0; Record < Records; ++Record)
		{
			for (uint32 Kind = 0; Kind < 5; ++Kind)
			{
				Out[Record][Kind] = {static_cast<uint8>((Record + Kind) % 4 == 0 ? 1 : 0),
					static_cast<uint8>((Record * 3 + Kind) % 5), static_cast<uint8>((Record * 17 + Kind * 23) % 101)};
			}
		}
		return Out;
	}
}

TEST_CASE("A stage grows its mandragoras and hides its one thing as the original's", "[Simulation][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto OnMemoryFile = Files->Read("OnMemory/REHD_OnMemory.mbs");
	REQUIRE(OnMemoryFile);
	const auto OnMemory = ReadFmbs(*OnMemoryFile);
	REQUIRE(OnMemory);

	// The original's, made by the oracle: a flat stage; one of sloped floors with gaps, one too short to grow on, and two
	// that let a body through; that one looping.
	const std::vector<FGrownFloor> Flat = {{{-3000, 0}, {3000, 0}}};
	const std::vector<FGrownFloor> Broken = {{{-2400, 100}, {-900, 100}}, {{-900, 100}, {300, -150}}, {{700, 50}, {760, 50}},
		{{900, 0}, {2400, 40}}, {{-600, -500}, {-200, -500}, RideThrough}, {{1200, -400}, {1900, -420}, RideThrough}};
	const struct
	{
		const char* Name;
		const std::vector<FGrownFloor>& Floors;
		float Left, Right;
		bool bLoops;
		const char* Digest;
	} Stages[] = {{"flat", Flat, -3000, 3000, false, "821f4929910d8c10"},
		{"broken", Broken, -2400, 2400, false, "308f8f8d3c1edde8"}, {"looping", Broken, -2400, 2400, true, "f6cb68e95b7e4f7d"}};
	for (const auto& Stage : Stages)
	{
		FStageCameraLayout Layout = StageOf(Stage.Floors, Stage.Left, Stage.Right, Stage.bLoops);
		Tests::FOutcome Out;
		Simulation::FLibraryRand Library(Simulation::ELibraryRand::Wide);
		for (uint32 Case = 0; Case < Cases; ++Case)
		{
			Tests::FXorShift32 Drawn(Seed + Case);
			Simulation::FMersenneTwister Random;
			for (uint32 Before = Drawn.Below(2000); 0 < Before; --Before)
			{
				Random.Next();
			}
			FMapStageFields Map;
			const uint32 Own = Drawn.Below(3);
			Map.MandraIndex = static_cast<uint8>(Own * Drawn.Below(6));
			FRefinedObjects Objects(Layout, *Parameters, Random, Library);
			Objects.SetItemAnimations(&*OnMemory);
			Objects.Settings.Round = static_cast<int32>(Drawn.Below(10));
			const int32 Character = static_cast<int32>(Drawn.Below(3));
			Objects.Settings.StageLevel = static_cast<int32>(Drawn.Below(9));
			Objects.Settings.bSecondGame = Drawn.Below(4) == 0;
			GrowStage(Objects, Map, Draws(), Character);
			Out.U8(static_cast<uint32>(Objects.Objects().size()));
			for (const FRefinedObject* Object : Objects.Objects())
			{
				Out.U32(static_cast<uint32>(Object->ObjectType));
				Out.U32(static_cast<uint32>(Object->Variant));
				Out.U32(std::bit_cast<uint32>(Object->Body.Motion.Position[0]));
				Out.U32(std::bit_cast<uint32>(Object->Body.Motion.Position[1]));
			}
			Out.U32(Random.Next());
		}
		INFO(Stage.Name);
		CHECK(Out.Digest() == Stage.Digest);
	}
}

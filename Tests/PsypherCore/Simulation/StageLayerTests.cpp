#include "Games/GameFiles.h"
#include "Games/RefinedSceneResource.h"
#include "Simulation/StageGeometry.h"
#include "Simulation/StageLayers.h"
#include "Support/StageLayers.h"
#include "Support/StageWalls.h"
#include "Support/RefinedStageFiles.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <set>

using namespace Psypher;

namespace
{
	std::string StagePath(std::string_view Path)
	{
		std::string File(Path);
		for (char& C : File)
		{
			if (C >= 'A' && C <= 'Z') { C += 'a' - 'A'; }
			if (C == '\\') { C = '/'; }
		}
		return File;
	}

}

TEST_CASE("Round display groups and layer selection agree on every bound Refined stage", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	std::set<std::string> Rounds;
	for (const auto& Path : Tests::EnglishRefinedFiles(Found, ".orb")) { Rounds.insert(StagePath(Path)); }
	std::set<std::pair<std::string, uint16>> Stages;
	Tests::FOutcome Saved;
	uint32 SavedCases = 0;
	for (const auto& Path : Rounds)
	{
		auto Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		auto Round = ReadItemTree(*Bytes, ReleasePlatform(Release));
		REQUIRE(Round);
		const auto Visit = [&](auto&& Self, const FItem& Item, uint32 Sibling) -> void {
			if (const auto* Map = std::get_if<FMapStageFields>(&Item.Fields))
			{
				std::string File(MapStageResources(*Round, *Map).Stage);
				if (!File.empty())
				{
					Stages.emplace(StagePath(File), Map->StageDispFlag);
					FStageProgress Progress;
					for (const auto& F : Map->StateFlags)
					{
						if (F.StateFlagIndex != 0xffff) { Progress.Flags.set(F.StateFlagIndex); }
					}
					if (Progress.Flags.any())
					{
						CAPTURE(File, Sibling);
						auto StageBytes = Files->Read(File);
						REQUIRE(StageBytes);
						auto Stage = ReadItemTree(*StageBytes, ReleasePlatform(Release));
						REQUIRE(Stage);
						FStageLayers Layers(*Stage, Map, Sibling);
						REQUIRE(Layers.Restore(Progress));
						Tests::RecordStageProgress(Saved, Layers, Progress);
						++SavedCases;
					}
				}
			}
			uint32 ChildIndex = 0;
			for (const auto& Child : Item.Children) { Self(Self, Child, ChildIndex++); }
		};
		Visit(Visit, Round->Root, 0);
	}
	REQUIRE(Stages.size() == 479);
	Tests::FOutcome Out;
	Tests::FOutcome Floors;
	Tests::FOutcome Walls, Motion;
	size_t Segments = 0;
	for (const auto& [Path, Mask] : Stages)
	{
		auto Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		auto Tree = ReadItemTree(*Bytes, ReleasePlatform(Release));
		REQUIRE(Tree);
		FMapStageFields Map;
		Map.StageDispFlag = Mask;
		FStageLayers Layers(*Tree, &Map);
		Tests::RecordStageLayers(Out, Layers);
		auto Geometry = BuildStageGeometry(Layers);
		REQUIRE(Geometry);
		Tests::RecordFloorList(Floors, *Geometry->Floors);
		Tests::RecordWalls(Walls, Geometry->Walls);
		Tests::ProbeStageWalls(Motion, *Geometry);
		Segments += Geometry->Floors->Segments().size();
	}
	CHECK(Out.Digest() == "4fe8fa93e3a8da5d");
	CHECK(Segments == 11912);
	CHECK(Floors.Digest() == "383ef4da349762da");
	CHECK(Walls.Digest() == "69133ec9c63cb7a8");
	CHECK(Motion.Digest() == "f72f5e6469ef6ecd");
	CHECK(SavedCases == 57);
	CHECK(Saved.Digest() == "25c15450effe7114");
}

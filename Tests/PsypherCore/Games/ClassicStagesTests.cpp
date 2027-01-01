#include "Formats/ClassicStageScript.h"
#include "Formats/ClassicZone.h"

#include "Support/ClassicBook.h"

#include "Simulation/Classic/ClassicFoe.h"

#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** A stage that a book's place kept is at, opened from the room and gone on with for some steps: what fails there (nothing: ""). */
	std::string Opens(int32 BookOf, const std::string& Zone, int32 Number, int32 Chapter, int32 Steps, bool bHers)
	{
		FBook Book;
		Book.Keep(BookOf, Zone, Number, Strong(), Chapter, 1);
		Book.Game->OpenBook(BookOf);
		for (int32 Each = 0; Each < Steps; ++Each)
		{
			if (const std::optional<FError> Failed = Book.Game->GoOn(Book.Files)) { return Failed->Message; }
			(void)Book.Game->Step(Book.Pad);
		}
		if (Book.Game->Plays() == nullptr) { return "nothing is played"; }
		return bHers && Book.Her() == nullptr && Book.Plays().WorldMap() == nullptr ? "nobody is played" : "";
	}

	/** A stage's script makes whoever is played; others only tell scenes. */
	bool MakesHer(const FGameFiles& Files, const std::string& Script)
	{
		const TResult<std::vector<uint8>> Bytes = Files.Read(Script);
		REQUIRE(Bytes);
		const TResult<FClassicStageScript> Read = ReadClassicStageScript(*Bytes);
		REQUIRE(Read);
		return std::ranges::any_of(Read->Commands, [](const FStageCommand& Each) { return Each.Code == StageCommands::MakeActor && Each.Name(3) == "player"; });
	}

	/** All stages of a book's zones: its homes, or where it is fought. */
	std::vector<std::string> Fails(int32 BookOf, bool bHomes, int32 Steps)
	{
		std::vector<std::string> All;
		const std::string Letter(1, static_cast<char>('A' + BookOf));
		TResult<FGameFiles> Files = Tests::FClassicPlayed::Open(EReleaseId::PlayStation4Europe).OfMode(EArchiveSet::Classic);
		REQUIRE(Files);
		for (int32 Chapter = bHomes ? 1 : 0; Chapter <= 7; ++Chapter)
		{
			const std::string Zone = Letter + std::to_string(Chapter) + (bHomes ? "_1H.ZLD" : "_3S.ZLD");
			const TResult<std::vector<uint8>> Bytes = Files->Read(Zone);
			REQUIRE(Bytes);
			const TResult<FClassicZone> Read = ReadClassicZone(*Bytes);
			REQUIRE(Read);
			for (const FZoneStage& Stage : Read->Stages)
			{
				if (Stage.Script.empty()) { continue; }
				const std::string Failed = Opens(BookOf, Zone, Stage.Number, Chapter, Steps, MakesHer(*Files, Stage.Script));
				if (!Failed.empty()) { All.push_back(Zone + " " + std::to_string(Stage.Number) + " " + Stage.Script + ": " + Failed); }
			}
		}
		return All;
	}
}

TEST_CASE("Every home of the Classic game's books can be come to", "[Games][ClassicGame][ClassicStages]")
{
	const int32 Book = GENERATE(0, 1, 2, 3, 4);
	CHECK(Fails(Book, true, 400) == std::vector<std::string>{});
}

TEST_CASE("Every foe the stages of the Classic game send is one there is", "[Games][ClassicGame][ClassicStages]")
{
	const TResult<FGameFiles> Files = Tests::FClassicPlayed::Open(EReleaseId::PlayStation4Europe).OfMode(EArchiveSet::Classic);
	REQUIRE(Files);
	std::set<std::string> Unknown;
	std::size_t Sent = 0;
	for (const std::string Zone : {"1H", "3S"})
	{
		for (int32 Place = 0; Place < 5 * 8; ++Place)
		{
			const std::string Name = std::string(1, static_cast<char>('A' + Place / 8)) + std::to_string(Place % 8) + "_" + Zone + ".ZLD";
			const TResult<std::vector<uint8>> Bytes = Files->Read(Name);
			if (!Bytes) { continue; }
			const TResult<FClassicZone> Read = ReadClassicZone(*Bytes);
			REQUIRE(Read);
			for (const FZoneStage& Stage : Read->Stages)
			{
				const TResult<std::vector<uint8>> Script = Stage.Script.empty() ? TResult<std::vector<uint8>>{std::vector<uint8>{}} : Files->Read(Stage.Script);
				REQUIRE(Script);
				if (Script->empty()) { continue; }
				const TResult<FClassicStageScript> Told = ReadClassicStageScript(*Script);
				REQUIRE(Told);
				for (const FStageCommand& Each : Told->Commands)
				{
					constexpr std::array Sends{StageCommands::AddFoes, StageCommands::AddBoss, StageCommands::AddMiddleBoss, StageCommands::GeneratorKind};
					if (std::ranges::find(Sends, Each.Code) == Sends.end()) { continue; }
					++Sent;
					if (!Simulation::FindClassicFoe(Each.Name(0))) { Unknown.insert(std::string(Each.Name(0))); }
				}
			}
		}
	}
	CHECK(1000 < Sent);
	CHECK(Unknown == std::set<std::string>{});
}

#define PSYPHER_EVERY_STAGE(Which, Name)                                                       \
	TEST_CASE("Every stage of " Name " book in Classic can be come to", "[.][ClassicEveryStage]") \
	{                                                                                          \
		CHECK(Fails(Which, false, 400) == std::vector<std::string>{});                         \
	}
PSYPHER_EVERY_STAGE(0, "Gwendolyn's")
PSYPHER_EVERY_STAGE(1, "Cornelius's")
PSYPHER_EVERY_STAGE(2, "Mercedes's")
PSYPHER_EVERY_STAGE(3, "Oswald's")
PSYPHER_EVERY_STAGE(4, "Velvet's")
#undef PSYPHER_EVERY_STAGE

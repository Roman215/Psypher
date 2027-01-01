#include "Formats/RefinedTables.h"
#include "Games/GameFiles.h"
#include "Games/RefinedStageScene.h"
#include "Simulation/Interface/Lessons.h"
#include "Simulation/RoundMemory.h"
#include "Simulation/RoundStages.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;

TEST_CASE("The round remembers its check points by character and round", "[Simulation]")
{
	FRoundMemory Memory;
	constexpr int32 Oswald = 3, Mercedes = 2;
	// The round's own start is none until another is reached.
	CHECK_FALSE(Memory.ReachCheckPoint(Oswald, 4, 0));
	CHECK_FALSE(Memory.HasCheckPoint(Oswald, 4, 0));
	CHECK(Memory.ReachCheckPoint(Oswald, 4, 2));
	CHECK_FALSE(Memory.ReachCheckPoint(Oswald, 4, 2));
	CHECK(Memory.HasCheckPoint(Oswald, 4, 2));
	CHECK(Memory.HasCheckPoint(Oswald, 4, 0));
	CHECK_FALSE(Memory.HasCheckPoint(Oswald, 4, 1));
	CHECK_FALSE(Memory.HasCheckPoint(Oswald, 5, 2));
	CHECK_FALSE(Memory.HasCheckPoint(Mercedes, 4, 2));
	// The flags kept of it are the save's, numbered by character, round and index.
	CHECK(Memory.Progress.Flags.count() == 2);
	CHECK(Memory.Progress.Flags.test(static_cast<std::size_t>(0x1030 + Oswald * 160 + 4 * 16 + 2)
		- Memory.Progress.PrefixFlags.size()));

	// Outside the story's rounds there are none.
	CHECK_FALSE(Memory.ReachCheckPoint(Oswald, 0, 1));
	CHECK_FALSE(Memory.ReachCheckPoint(Oswald, FRoundMemory::Town, 1));
	CHECK_FALSE(Memory.ReachCheckPoint(5, 4, 1));
	CHECK_FALSE(Memory.HasCheckPoint(Oswald, 4, 0xFFFF));

	// The round entered anew forgets what was done in it, not where she may come back to.
	Memory.Win(Oswald, 4, 3, 2);
	CHECK(Memory.HasWon(3));
	CHECK_FALSE(Memory.HasWon(2));
	CHECK_FALSE(Memory.HasWon(-1));
	CHECK(Memory.GrowsNow(7));
	CHECK_FALSE(Memory.GrowsNow(7));
	Memory.Begin();
	CHECK_FALSE(Memory.HasWon(3));
	CHECK(Memory.WonBattles() == 0);
	CHECK(Memory.GrowsNow(7));
	CHECK(Memory.HasCheckPoint(Oswald, 4, 2));
}

TEST_CASE("A round given back after a lesson is as it was put by, but for the save's flags", "[Simulation]")
{
	constexpr int32 Gwendolyn = 0;
	FRoundMemory Memory;
	Memory.Win(Gwendolyn, 2, 3, 1);
	CHECK(Memory.GrowsNow(7));
	Memory.Progress.RoundItems[0] = 5;
	const FRoundMemory Kept = Memory;

	// The lessons' round is entered anew meanwhile; a check point reached is the save's.
	Memory.Begin();
	CHECK(Memory.ReachCheckPoint(Gwendolyn, 2, 4));
	const auto Flags = Memory.Progress.Flags;
	Memory.GiveBack(Kept);
	CHECK(Memory.HasWon(3));
	CHECK_FALSE(Memory.GrowsNow(7));
	CHECK(Memory.Progress.RoundItems[0] == 5);
	CHECK(Memory.Progress.Flags == Flags);
	CHECK(Memory.HasCheckPoint(Gwendolyn, 2, 4));
}

TEST_CASE("The grades kept of a round's boss are forgotten, and no other battle's", "[Simulation][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	constexpr int32 Gwendolyn = 0, Elrit = 2, BossBattle = 2, Great = 1;
	const auto Data = Files->Read(RoundFile(Gwendolyn, Elrit));
	REQUIRE(Data);
	const auto Tree = ReadItemTree(*Data, EPlatform::PlayStation4);
	REQUIRE(Tree);
	const FRoundStages Stages(*FRoundStages::Find(Tree->Root));
	FRoundMemory Memory;
	int32 Bosses = 0;
	for (const FRoundStages::FStage& Stage : Stages.Stages()) { Memory.Win(Gwendolyn, Elrit, Stage.Battle, Great); }
	Memory.ForgetBossGrades(Gwendolyn, Elrit, Stages);
	for (const FRoundStages::FStage& Stage : Stages.Stages())
	{
		if (!Stage.IsBattle()) { continue; }
		const bool bBoss = Stage.Fields->StageBattle == BossBattle;
		Bosses += bBoss ? 1 : 0;
		CHECK(Memory.Grades.Best(Gwendolyn, Elrit, Stage.Battle) == (bBoss ? -1 : Great));
		CHECK(Memory.HasWon(Stage.Battle));
	}
	CHECK(0 < Bosses);
}

TEST_CASE("Every round's doors lead to one another", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	struct FRound
	{
		std::string_view Path;
		std::string_view Beginning;
		std::size_t Stages, Battles;
	};
	for (const FRound& Round : {FRound{"Round/GWE/2_Elrit.orb", "MAPSTAGE21", 22, 9}, FRound{"Round/PookaTown.orb", "MAPSTAGE03", 3, 0}})
	{
		INFO(Round.Path);
		const auto Data = Files->Read(Round.Path);
		REQUIRE(Data);
		const auto Tree = ReadItemTree(*Data, ReleasePlatform(Release));
		REQUIRE(Tree);
		const FItem* Item = FRoundStages::Find(Tree->Root);
		REQUIRE(Item);
		const FRoundStages Stages(*Item);
		CHECK(std::ranges::count_if(Stages.Stages(), [](const FRoundStages::FStage& Stage) { return Stage.Item != nullptr; })
			== static_cast<std::ptrdiff_t>(Round.Stages));
		CHECK(std::ranges::count_if(Stages.Stages(), &FRoundStages::FStage::IsBattle) == static_cast<std::ptrdiff_t>(Round.Battles));
		const std::optional<std::size_t> Beginning = Stages.Beginning();
		REQUIRE(Beginning);
		CHECK(Stages.Stages()[*Beginning].Item->Label == Round.Beginning);
		CHECK(Stages.StageOf(Round.Beginning) == Beginning);
		CHECK_FALSE(Stages.StageOf("MAPSTAGE99"));
		for (std::size_t Door = 0; Door < Stages.Doors().size(); ++Door)
		{
			const FRoundStages::FDoor& Way = Stages.Doors()[Door];
			INFO(Stages.Stages()[Way.Stage].Item->Label << " " << Way.Fields->PortalLabel);
			CHECK(Stages.DoorOf(Way.Stage, Way.Fields->PortalLabel) == Door);
			REQUIRE(Way.Peer.has_value() == !Way.Fields->LinkMsLabel.empty());
			if (Way.Peer)
			{
				CHECK(Stages.Doors()[*Way.Peer].Peer == Door);
				CHECK(Stages.Stages()[*Stages.StageBehind(Door)].Item->Label == Way.Fields->LinkMsLabel);
			}
		}
	}
}

TEST_CASE("Both releases number their rounds' stages and doors alike: a game saved with one goes on with the other",
	"[Simulation][GameData]")
{
	constexpr std::array Releases{EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe};
	std::array<std::vector<std::string>, Releases.size()> Numbered;
	for (std::size_t Index = 0; Index < Releases.size(); ++Index)
	{
		PSYPHER_REQUIRE_RELEASE(Found, Releases[Index]);
		auto Files = FGameFiles::Open(Found, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		for (int32 Character = 0; Character <= PlayerCharacter::Alice; ++Character)
		{
			for (int32 Number = 0; Number <= FRoundMemory::Town; ++Number)
			{
				const std::string Path = RoundFile(Character, Number);
				if (Path.empty())
				{
					continue;
				}
				const auto Data = Files->Read(Path);
				REQUIRE(Data);
				const auto Tree = ReadItemTree(*Data, ReleasePlatform(Releases[Index]));
				REQUIRE(Tree);
				const FItem* Item = FRoundStages::Find(Tree->Root);
				REQUIRE(Item);
				const FRoundStages Stages(*Item);
				Numbered[Index].push_back(Path);
				for (const FRoundStages::FStage& Stage : Stages.Stages())
				{
					Numbered[Index].push_back(Stage.Item != nullptr ? Stage.Item->Label : std::string());
				}
				for (const FRoundStages::FDoor& Door : Stages.Doors())
				{
					Numbered[Index].push_back(Door.Fields->PortalLabel);
				}
			}
		}
	}
	CHECK(1000 < Numbered[0].size());
	CHECK(Numbered[0] == Numbered[1]);
}

TEST_CASE("Every character's rounds are found by their areas, in the order of their stories", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto List = Files->Read("Other/RoundInfoList.ril");
	REQUIRE(List);
	const auto Records = ReadRoundInfo(*List, ReleasePlatform(Release));
	REQUIRE(Records);
	constexpr int32 Characters = 5, Areas = 8, Rounds = 9, BossHere = 2;
	for (int32 Character = 0; Character < Characters; ++Character)
	{
		int32 Had = 0;
		for (int32 Area = 1; Area <= Areas; ++Area)
		{
			const std::string Path = RoundFile(Character, Area);
			INFO(Character << " " << Area << " " << Path);
			if (Path.empty())
			{
				continue;
			}
			++Had;
			CHECK(Files->Read(Path));
			// The place in its name is the chapter whose boss waits there.
			const std::size_t Chapter = static_cast<std::size_t>(Path[std::string_view("Round/GWE/").size()] - '0');
			CHECK((*Records)[static_cast<std::size_t>(Character * Rounds + Area - 1)][Chapter].Kind == BossHere);
		}
		CHECK(Had == 7);
	}
	CHECK(Files->Read(RoundFile(0, FRoundMemory::Town)));
	CHECK(RoundFile(0, 0).empty());
	// The last place is one file, whosever book it is gone to from.
	CHECK(Files->Read(RoundFile(0, FStory::Rift)));
	CHECK(RoundFile(0, FStory::Rift) == RoundFile(PlayerCharacter::Velvet, FStory::Rift));
	CHECK(RoundFile(0, Lesson::Round + 1).empty());
	// Alice has her attic, whatever its number.
	CHECK(Files->Read(RoundFile(PlayerCharacter::Alice, 0)));
	CHECK(RoundFile(6, 1).empty());
	CHECK(RoundFile(-1, 1).empty());
}

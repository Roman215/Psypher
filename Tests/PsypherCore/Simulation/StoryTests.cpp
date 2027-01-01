#include "Formats/RefinedTables.h"
#include "Games/GameFiles.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Story/Story.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <array>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using EAct = FStory::EAct;
	constexpr int32 Chapters = FStory::LastChapter + 1, Books = 5;

	/** A list where each book's story is in area 1 at even chapters and 2 at odd ones, the town open from chapter 3. */
	FStory::FRounds Alternating()
	{
		FStory::FRounds Rounds(static_cast<std::size_t>(Books * FStory::Town));
		for (std::size_t Record = 0; Record < Rounds.size(); ++Record)
		{
			const int32 Area = static_cast<int32>(Record) % FStory::Town + 1;
			for (int32 Chapter = 0; Chapter < Chapters; ++Chapter)
			{
				const bool bStory = Area == 1 + Chapter % 2, bOpen = Area <= 2 || (Area == FStory::Town && 3 <= Chapter);
				Rounds[Record][static_cast<std::size_t>(Chapter)].Kind = bStory ? 2 : bOpen ? 1 : 0;
			}
		}
		return Rounds;
	}
}

TEST_CASE("A chapter's events move its story on, and the last one's end it", "[Simulation]")
{
	FStory Story(PlayerCharacter::Gwendolyn, 0, Alternating());
	CHECK(Story.AreaEvent() == 0);
	CHECK(Story.BossEvent() == 3);
	CHECK(Story.WonEvent() == 1);
	// The book's first event is a scene alone.
	CHECK_FALSE(Story.Run(0));
	CHECK(Story.Chapter() == 0);
	CHECK(Story.Act() == EAct::Begun);
	REQUIRE(Story.Run(Story.WonEvent()));

	for (int32 Chapter = 1; Chapter <= FStory::LastChapter; ++Chapter)
	{
		INFO("chapter " << Chapter);
		CHECK(Story.Chapter() == Chapter);
		CHECK(Story.Reached() == Chapter);
		CHECK(Story.Act() == EAct::Begun);
		Story.EnterStage();
		CHECK(Story.Act() == EAct::Entered);
		CHECK(Story.AreaEvent() == Chapter * 3 - 1);
		CHECK_FALSE(Story.Run(Story.AreaEvent()));
		CHECK(Story.Act() == EAct::InArea);
		CHECK(Story.BossEvent() == Chapter * 3);
		CHECK_FALSE(Story.Run(Story.BossEvent()));
		CHECK(Story.Act() == EAct::AtBoss);
		Story.EnterStage();
		CHECK(Story.Act() == EAct::AtBoss);
		CHECK(Story.StandsHere());
		// She is made whole as a chapter ends, not as the last one does.
		CHECK(Story.Run(Story.WonEvent()) == (Chapter < FStory::LastChapter));
	}
	CHECK(Story.Act() == EAct::Over);
	CHECK(Story.Chapter() == FStory::LastChapter);
	CHECK_FALSE(Story.StandsHere());
}

TEST_CASE("A chapter gone back to plays without moving the story on, and its end leads to the next", "[Simulation]")
{
	FStory Story(PlayerCharacter::Oswald, 4, Alternating());
	Story.EnterStage();
	Story.Run(Story.AreaEvent());
	Story.GoToChapter(2);
	CHECK(Story.Reached() == 4);
	CHECK_FALSE(Story.StandsHere());
	Story.Run(Story.BossEvent());
	CHECK(Story.Act() == EAct::InArea);
	CHECK(Story.Run(Story.WonEvent()));
	CHECK(Story.Chapter() == 3);
	CHECK(Story.Reached() == 4);
	CHECK_FALSE(Story.StandsHere());
	// Gone through to where the story stands, it goes on from there as it was.
	CHECK(Story.Run(Story.WonEvent()));
	CHECK(Story.Chapter() == 4);
	CHECK(Story.StandsHere());
	CHECK(Story.Act() == EAct::InArea);
}

TEST_CASE("The story's area, the open ones and the village go by the chapter played", "[Simulation]")
{
	FStory Story(PlayerCharacter::Cornelius, 5, Alternating());
	CHECK(Story.StoryArea() == 2);
	CHECK(Story.AreaOf(6) == 1);
	CHECK(Story.Area(1) == EAreaStands::Open);
	CHECK(Story.Area(2) == EAreaStands::Story);
	CHECK(Story.Area(3) == EAreaStands::Closed);
	CHECK(Story.TownOpen());
	// Cornelius's base is in the village for two chapters, past his fourth Valentine is the capital.
	CHECK(Story.TownIsBase());
	CHECK(Story.ValentineIsCapital());
	Story.GoToChapter(4);
	CHECK_FALSE(Story.TownIsBase());
	CHECK_FALSE(Story.ValentineIsCapital());
	Story.GoToChapter(2);
	CHECK_FALSE(Story.TownOpen());
	CHECK(FStory(PlayerCharacter::Velvet, 1, Alternating()).TownIsBase());
	CHECK_FALSE(FStory(PlayerCharacter::Gwendolyn, 5, Alternating()).TownIsBase());
	// Outside the list there is nothing to go to.
	CHECK(Story.Area(0) == EAreaStands::Closed);
	CHECK(Story.Area(10) == EAreaStands::Closed);
	CHECK(FStory().Area(1) == EAreaStands::Closed);
	CHECK(FStory().StoryArea() == FStory::NoArea);
}

TEST_CASE("What a chapter brings is brought until it is learned, the latest chapter's first", "[Simulation]")
{
	const auto Learn = [](FEncounterAcquisitions& Learned, int32 Item)
	{
		Learned.Indexed[static_cast<std::size_t>(EncounterAcquisitionSlot(Item))] = 1;
	};
	FEncounterAcquisitions Learned;
	FStory Story(PlayerCharacter::Cornelius, 1, Alternating());
	CHECK_FALSE(Story.BringsSkill(Learned));
	Story.Run(Story.WonEvent());
	CHECK(Story.BringsSkill(Learned) == 0x1C8);
	// It stays the chapter's reached, whichever is played.
	Story.GoToChapter(1);
	CHECK(Story.BringsSkill(Learned) == 0x1C8);

	FStory End(PlayerCharacter::Cornelius, FStory::LastChapter, Alternating());
	CHECK(End.BringsSkill(Learned) == 0x1C8);
	End.Run(End.WonEvent());
	CHECK(End.BringsSkill(Learned) == 0x1CB);
	Learn(Learned, 0x1CB);
	CHECK(End.BringsSkill(Learned) == 0x1C8);
	Learn(Learned, 0x1C8);
	CHECK_FALSE(End.BringsSkill(Learned));
}

TEST_CASE("Every book's story is in an area of its own at each chapter, the village open as the list has it",
	"[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto List = Files->Read("Other/RoundInfoList.ril");
	REQUIRE(List);
	const auto Rounds = ReadRoundInfo(*List, ReleasePlatform(Release));
	REQUIRE(Rounds);
	struct FBook
	{
		std::array<int32, Chapters> Areas;
		std::string_view Village;
	};
	constexpr std::array<FBook, Books> Expected{{{{1, 1, 2, 3, 4, 5, 6, 7}, "....oooo"}, {{7, 7, 4, 2, 3, 1, 5, 8}, ".....ooo"},
		{{6, 2, 6, 3, 8, 7, 5, 1}, "...ooooo"}, {{3, 4, 1, 2, 7, 3, 8, 5}, ".ooo..oo"}, {{2, 7, 6, 1, 3, 2, 8, 4}, ".oooo.oo"}}};
	for (int32 Book = 0; Book < Books; ++Book)
	{
		for (int32 Chapter = 0; Chapter < Chapters; ++Chapter)
		{
			INFO(Book << " " << Chapter);
			const FStory Story(Book, Chapter, *Rounds);
			const FBook& Told = Expected[static_cast<std::size_t>(Book)];
			CHECK(Story.StoryArea() == Told.Areas[static_cast<std::size_t>(Chapter)]);
			CHECK(Story.TownOpen() == (Told.Village[static_cast<std::size_t>(Chapter)] == 'o'));
		}
	}
}

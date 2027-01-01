#include "Games/TrophyRecord.h"
#include "Simulation/Enemies/LastDragon.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/RoundStages.h"
#include "Simulation/Trophies.h"
#include "Support/StagePlay.h"
#include "Text/PortLines.h"

#include <catch_amalgamated.hpp>

#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using FNumbers = std::vector<int32>;

	FNumbers Taken(FTrophyAsks& Asks)
	{
		const FTrophySet Set = Asks.Take();
		FNumbers Numbers;
		for (std::size_t Number = 0; Number < Set.size(); ++Number)
		{
			if (Set.test(Number))
			{
				Numbers.push_back(static_cast<int32>(Number));
			}
		}
		return Numbers;
	}
}

TEST_CASE("A tale's four trophies are asked for as it turns to the chapters after them, and at its end", "[Trophies]")
{
	FTrophyAsks Asks;
	for (int32 Character = 0; Character < 5; ++Character)
	{
		for (int32 Chapter = 1; Chapter <= 7; ++Chapter)
		{
			Asks.TurnChapter(Character, Chapter, false);
		}
		const int32 First = 1 + Character * 4;
		CHECK(Taken(Asks) == FNumbers{First, First + 1, First + 2});
		Asks.TurnChapter(Character, 7, true);
		CHECK(Taken(Asks) == FNumbers{First + 3});
	}
	// Alice has no tale of her own; and what has been taken is asked for no more.
	Asks.TurnChapter(5, 1, false);
	CHECK(Taken(Asks).empty());
}

TEST_CASE("The last foes' trophies go to those they are for, and the Rift's to whoever fells its last", "[Trophies]")
{
	FTrophyAsks Asks;
	struct FFoe { int32 Type, Variant, Number; };
	constexpr FFoe Foes[]{{0x28, 0, 25}, {0x26, 1, 21}, {0x1B, 0, 23}, {0x27, 0, 22}, {0x24, 0, 24}};
	constexpr int32 LastBattles = 11, Rift = 10;
	for (int32 Character = 0; Character < 5; ++Character)
	{
		for (int32 Foe = 0; Foe < 5; ++Foe)
		{
			INFO("character " << Character << ", foe " << Foe);
			Asks.FellFoe(LastBattles, Character, Foes[Foe].Type, Foes[Foe].Variant);
			CHECK(Taken(Asks) == (Foe == Character ? FNumbers{Foes[Foe].Number} : FNumbers{}));
			Asks.FellFoe(LastBattles, Character, Foes[Foe].Type, Foes[Foe].Variant + 1);
			CHECK(Taken(Asks).empty());
			Asks.FellFoe(Rift, Character, Foes[Foe].Type, Foes[Foe].Variant);
			CHECK(Taken(Asks) == (Foe == 0 ? FNumbers{42} : FNumbers{}));
		}
	}
}

TEST_CASE("What is learned, mixed, struck, eaten, taken and found asks for its trophies once it is enough", "[Trophies]")
{
	FTrophyAsks Asks;
	FInventoryProgress Progress;
	for (int32 Skill = 44; Skill < 66; ++Skill)
	{
		CHECK(Taken(Asks).empty());
		Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)] = 1;
		Asks.Learn(2, false, Progress);
	}
	CHECK(Taken(Asks) == FNumbers{32});
	Asks.Learn(1, false, Progress);
	for (int32 Ability = 110 + 4 * 16; Ability < 190; ++Ability)
	{
		CHECK(Taken(Asks).empty());
		Progress.Acquired.Indexed[static_cast<std::size_t>(Ability)] = 1;
		Asks.Learn(4, true, Progress);
	}
	CHECK(Taken(Asks) == FNumbers{41});

	Asks.Mix(7);
	Asks.Strike(199);
	CHECK(Taken(Asks).empty());
	Asks.Mix(8);
	Asks.Strike(200);
	CHECK(Taken(Asks) == FNumbers{35, 36});

	// What others have eaten counts; what is sold to be taken away does not, nor the recipe no menu has.
	constexpr int32 FirstRecipe = 643;
	for (int32 Recipe = FirstRecipe; Recipe < 704; ++Recipe)
	{
		const auto Place = static_cast<std::size_t>(Recipe - FirstRecipe);
		const bool bTakenAway = (643 <= Recipe && Recipe <= 647) || Recipe == 670 || Recipe == 671;
		if (bTakenAway)
		{
			continue;
		}
		Asks.Eat(Progress);
		CHECK(Taken(Asks).empty());
		Progress.DishesEaten[Place] = Recipe % 2 == 0 ? 1 : 0;
		Asks.EatenByOthers.set(Place, Recipe % 2 != 0);
	}
	Asks.Eat(Progress);
	CHECK(Taken(Asks) == FNumbers{37});

	for (int32 Blow = 1; Blow <= 110; ++Blow)
	{
		Asks.StruckByMandragora(Progress);
		CHECK(Taken(Asks) == (5 <= Blow ? FNumbers{38} : FNumbers{}));
	}
	CHECK(Progress.MandragoraBlows == 100);
	for (int32 Phozon = 1; Phozon <= 3010; ++Phozon)
	{
		Asks.TakePhozon(Progress);
		REQUIRE(Taken(Asks) == (1000 <= Phozon ? FNumbers{39} : FNumbers{}));
	}
	CHECK(Progress.PhozonsTaken == 3000);

	constexpr std::pair<int32, int32> Texts[]{{0, 0}, {1, 1}, {9, 1}, {10, 2}, {29, 2}, {30, 3}, {49, 3}, {50, 4}, {115, 4}, {116, 5}};
	for (const auto& [Found, Steps] : Texts)
	{
		Asks.FindText(Found);
		CHECK(Taken(Asks).size() == static_cast<std::size_t>(Steps));
	}

	Asks.TellEnding(0);
	CHECK(Taken(Asks) == FNumbers{26, 27});
	Asks.TellEnding(1);
	CHECK(Taken(Asks) == FNumbers{26, 27, 28});
	Asks.TellLastBattles();
	CHECK(Taken(Asks) == FNumbers{26});
}

TEST_CASE("A trophy is earned once, the one for them all with the last of the others, and the record is kept as it was", "[Trophies]")
{
	FTrophyRecord Record;
	constexpr FSaveDate First{2026, 12, 18, 9, 30, 0}, Later{2027, 1, 1, 0, 0, 1};
	CHECK(Record.Earn(FTrophySet{}.set(7).set(43), First) == FNumbers{7, 43});
	CHECK(Record.Earn(FTrophySet{}.set(7).set(8), Later) == FNumbers{8});
	CHECK(Record.When(7)->Day == 18);
	CHECK(Record.When(8)->Year == 2027);
	CHECK_FALSE(Record.When(9));
	CHECK(Record.Count() == 3);

	const FTrophyRecord Read = FTrophyRecord::Read(Record.Write());
	CHECK(Read.Count() == 3);
	CHECK(Read.When(8)->Second == 1);
	const std::vector<uint8> Broken{1, 2, 3};
	CHECK(FTrophyRecord::Read(Broken).Count() == 0);

	// The one for them all is not asked for: it comes with the last.
	FTrophySet Others = FTrophySet{}.set();
	Others.reset(0).reset(40);
	CHECK(Record.Earn(Others, Later).size() == 43);
	CHECK_FALSE(Record.When(0));
	CHECK(Record.Earn(FTrophySet{}.set(40), Later) == FNumbers{40, 0});
	CHECK(Record.Count() == 48);
}

TEST_CASE("The trophies' list tells of each with its grade and its day, and of hidden ones nothing until they are earned", "[Trophies]")
{
	const std::vector<FTrophy> Trophies{{ETrophyGrade::Platinum, false, "All", "Earn all.", {}},
		{ETrophyGrade::Gold, true, "Ending", "See it.", {}}, {ETrophyGrade::Bronze, true, "Secret", "Find it.", {}}};
	FTrophyRecord Record;
	(void)Record.Earn(FTrophySet{}.set(1), {2026, 2, 9, 9, 30, 0});
	const std::vector<std::string> Lines = LinesOfTrophies(Trophies, Record, ELanguage::English);
	REQUIRE(Lines.size() == 10);
	const auto Line = [&Lines](int32 Number) { return Lines[static_cast<std::size_t>(Number - TrophyLine::First)]; };
	CHECK(Line(TrophyLine::Title) == "Trophies  1/3");
	CHECK(Line(TrophyLine::NameOf(0)) == "All");
	CHECK(Line(TrophyLine::DetailOf(0)) == "Platinum: Earn all.");
	CHECK(Line(TrophyLine::EarnedOf(0)) == "Not Yet Earned");
	CHECK(Line(TrophyLine::NameOf(1)) == "Ending");
	CHECK(Line(TrophyLine::DetailOf(1)) == "Gold: See it.");
	CHECK(Line(TrophyLine::EarnedOf(1)) == "2026/02/09");
	CHECK(Line(TrophyLine::NameOf(2)) == "Hidden Trophy");
	CHECK(Line(TrophyLine::DetailOf(2)).starts_with("Bronze: "));
	CHECK(Line(TrophyLine::DetailOf(2)).find("Find") == std::string::npos);
}

TEST_CASE("In play a foe's phozon, a mandragora's blow and the last foe's death are told of", "[Trophies][GameData]")
{
	constexpr auto Release = EReleaseId::PlayStation4Europe;
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 900.0f);
	FRefinedPlayer& Player = Play.Player();
	FRefinedObjects& Objects = Play.Scene->Objects()->Objects();
	CHECK(Player.Progress.PhozonsTaken == 0);
	FPhozon Phozon;
	Player.TakePhozon(Phozon);
	CHECK(Player.Progress.PhozonsTaken == 0);
	Phozon.Owner = EPhozonOwner::Enemy;
	Player.TakePhozon(Phozon);
	CHECK(Player.Progress.PhozonsTaken == 1);
	CHECK(Taken(Objects.Trophies).empty());
}

TEST_CASE("An area is mastered once each of its battles but the bosses' has been won with the best grade", "[Trophies][GameData]")
{
	constexpr auto Release = EReleaseId::PlayStation4Europe;
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 900.0f);
	const FRoundStages& Stages = *Play.Scene->Stages();
	constexpr int32 Elrit = 2, Best = 0, Next = 1, BossBattle = 2;
	FRoundMemory Memory;
	std::vector<int32> Graded;
	int32 Bosses = 0;
	for (const FRoundStages::FStage& Stage : Stages.Stages())
	{
		if (Stage.IsBattle())
		{
			Stage.Fields->StageBattle == BossBattle ? static_cast<void>(++Bosses) : Graded.push_back(Stage.Battle);
		}
	}
	REQUIRE(1 < Graded.size());
	CHECK(0 < Bosses);
	for (const int32 Battle : Graded)
	{
		CHECK_FALSE(Memory.IsMastered(PlayerCharacter::Gwendolyn, Elrit, Stages));
		Memory.Win(PlayerCharacter::Gwendolyn, Elrit, Battle, Battle == Graded.back() ? Next : Best);
	}
	CHECK_FALSE(Memory.IsMastered(PlayerCharacter::Gwendolyn, Elrit, Stages));
	Memory.Win(PlayerCharacter::Gwendolyn, Elrit, Graded.back(), Best);
	CHECK(Memory.IsMastered(PlayerCharacter::Gwendolyn, Elrit, Stages));
	CHECK_FALSE(Memory.IsMastered(PlayerCharacter::Cornelius, Elrit, Stages));
	CHECK_FALSE(Memory.IsMastered(PlayerCharacter::Gwendolyn, FStory::Rift, Stages));
}

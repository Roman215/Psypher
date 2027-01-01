#include "Games/TrophyRecord.h"
#include "Simulation/Classic/ClassicCook.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicTrophies.h"
#include "Simulation/Classic/ClassicZoneWalk.h"
#include "Simulation/Objects/Attic.h"
#include "Support/ClassicEncounter.h"
#include "Support/GameFiles.h"
#include "Text/PortLines.h"

#include <array>
#include <vector>

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	using FNumbers = std::vector<int32>;

	/** Who asks, and all that was asked for in the end. */
	struct FAsking
	{
		FClassicFlags Flags;
		FClassicCounts Counts;
		FClassicTrophyAsks Asks{Flags, Counts};
		FTrophySet Ever;

		FNumbers Taken()
		{
			const FTrophySet Set = Asks.Take();
			Ever |= Set;
			FNumbers Numbers;
			for (std::size_t Number = 0; Number < Set.size(); ++Number)
			{
				if (Set.test(Number)) { Numbers.push_back(static_cast<int32>(Number)); }
			}
			return Numbers;
		}
	};

	constexpr std::array<uint8, 5> Bodies{0x06, 0x16, 0x1F, 0x37, 0x42};
}

TEST_CASE("Each of the Classic mode's trophies is asked for once what it is for is done", "[Trophies][ClassicTrophies]")
{
	FAsking Of;
	FClassicTrophyAsks& Asks = Of.Asks;
	for (int32 Book = 0; Book < AtticBooks::Stories; ++Book)
	{
		for (int32 Chapter = 0; Chapter <= 7; ++Chapter) { Asks.TurnChapter(Book, Chapter); }
		const int32 First = 1 + Book * 4;
		CHECK(Of.Taken() == FNumbers{First, First + 1, First + 2});
		Asks.EndBook(Book);
		CHECK(Of.Taken() == FNumbers{First + 3});
	}
	Asks.TurnChapter(AtticBooks::LastBattles, 1);
	Asks.TurnChapter(AtticBooks::LastBattles, 4);
	CHECK(Of.Taken().empty());

	// The last battles, by whom each is meant for.
	constexpr std::array<int32, 5> Meant{1, 3, 2, 4, 0};
	for (int32 Battle = 1; Battle <= 5; ++Battle)
	{
		for (int32 Who = 0; Who < 5; ++Who)
		{
			INFO("battle " << Battle << ", who " << Who);
			Asks.WinLastBattle(Battle, Who);
			CHECK(Of.Taken() == (Who == Meant[static_cast<std::size_t>(Battle - 1)] ? FNumbers{20 + Battle} : FNumbers{}));
		}
	}
	Asks.WinLastBattle(6, 0);
	CHECK(Of.Taken().empty());
	Asks.EndBook(AtticBooks::LastBattles);
	CHECK(Of.Taken() == FNumbers{26});
	Asks.EndBook(AtticBooks::Endings);
	CHECK(Of.Taken() == FNumbers{26, 27});
	Of.Flags.SetBit(ClassicBit::Ended, true);
	Asks.EndBook(AtticBooks::Endings);
	CHECK(Of.Taken() == FNumbers{26, 27, 28});

	// Every spell of theirs comes with their strength.
	for (int32 Who = 0; Who < 5; ++Who)
	{
		INFO("who " << Who);
		int32 All = 0;
		while (Of.Taken().empty() && All < 98) { Asks.Grow(Who, Bodies[static_cast<std::size_t>(Who)], 0, All++); }
		CHECK(20 < All);
		CHECK(All < 50);
		CHECK(Of.Ever.test(static_cast<std::size_t>(30 + Who)));
	}
	Asks.Grow(0, 0, 48, 70);
	Asks.Grow(0, 0, 70, 48);
	CHECK(Of.Taken().empty());
	Asks.Grow(0, Bodies[0], 49, 49);
	CHECK(Of.Taken() == FNumbers{30, 41});

	Asks.Mix(8);
	Asks.Strike(99);
	CHECK(Of.Taken().empty());
	Asks.Mix(9);
	Asks.Strike(100);
	CHECK(Of.Taken() == FNumbers{35, 36});

	for (const EClassicKitchen Kitchen : {EClassicKitchen::Restaurant, EClassicKitchen::Cafe})
	{
		for (std::size_t Recipe = 0; Recipe < ClassicRecipes(Kitchen).size(); ++Recipe)
		{
			// What is taken away is never eaten.
			if (ClassicRecipes(Kitchen)[Recipe].Eats == 0) { continue; }
			Asks.Eat();
			CHECK(Of.Taken().empty());
			Of.Flags.SetWord(ClassicRecipeEaten(Kitchen, Recipe), 1);
		}
	}
	Asks.Eat();
	CHECK(Of.Taken() == FNumbers{37});

	for (int32 Blow = 1; Blow <= 110; ++Blow)
	{
		Asks.StruckByMandragora();
		CHECK(Of.Taken() == (5 <= Blow ? FNumbers{38} : FNumbers{}));
	}
	CHECK(Of.Counts.MandragoraBlows == 5);
	for (int32 Phozon = 1; Phozon <= 3010; ++Phozon)
	{
		Asks.TakePhozon();
		REQUIRE(Of.Taken() == (1000 <= Phozon ? FNumbers{39} : FNumbers{}));
	}
	CHECK(Of.Counts.Phozons == 1000);

	int32 Found = 0;
	for (int32 Text = ClassicBit::FirstText; Text <= ClassicBit::LastText; ++Text)
	{
		if (Text == ClassicBit::NoText) { continue; }
		Of.Flags.SetBit(Text, true);
		Asks.FindText();
		++Found;
		const std::size_t Steps = Found < 10 ? 1 : Found < 30 ? 2 : Found < 50 ? 3 : Found < 121 ? 4 : 5;
		CHECK(Of.Taken().size() == Steps);
	}
	CHECK(Found == 121);

	Asks.GiveCoin();
	CHECK(Of.Taken() == FNumbers{40});
	Asks.MasterZone();
	CHECK(Of.Taken() == FNumbers{29});
	Asks.FindLastBook();
	CHECK(Of.Taken() == FNumbers{42});
	// None is left out but the one that comes with the last of the others.
	CHECK(Of.Ever.count() == Trophy::Count - 1);
	CHECK_FALSE(Of.Ever.test(Trophy::Every));
}

TEST_CASE("The Classic mode's trophies go by the names of Refined's with the mode's behind them", "[Trophies][ClassicTrophies][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Europe, EReleaseId::PlayStation4Europe);
	for (std::size_t Each = 0; Each < LanguageCount; ++Each)
	{
		const auto Language = static_cast<ELanguage>(Each);
		const std::optional<FFoundRelease> Release = Tests::ReleaseIn(Language, Europe);
		if (!Release || Release->Trophies == nullptr) { continue; }
		INFO("language " << Each);
		const TResult<FGameFiles> Files = FGameFiles::Open(*Release, Language);
		REQUIRE(Files);
		const TResult<std::vector<FTrophy>> Own = Files->ReadTrophies();
		REQUIRE(Own);
		REQUIRE(Own->size() == Trophy::Count);
		const std::vector<FTrophy> Classic = TrophiesOfClassic(*Own, Language);
		REQUIRE(Classic.size() == Own->size());
		const std::string Tail = " " + std::string(PortLineIn(Language, PortLine::OfClassic));
		FNumbers Others;
		for (std::size_t Number = 0; Number < Classic.size(); ++Number)
		{
			CHECK(Classic[Number].Name == (*Own)[Number].Name + Tail);
			CHECK(Classic[Number].Grade == (*Own)[Number].Grade);
			CHECK(Classic[Number].bHidden == (*Own)[Number].bHidden);
			CHECK(Classic[Number].Picture == (*Own)[Number].Picture);
			CHECK_FALSE(Classic[Number].Detail.empty());
			if (Classic[Number].Detail != (*Own)[Number].Detail) { Others.push_back(static_cast<int32>(Number)); }
		}
		CHECK(Others == FNumbers{36, 37, 41, 42});
	}
}

TEST_CASE("A blow of a Classic mandragora is counted for its trophy, whatever else strikes her", "[Trophies][ClassicTrophies][ClassicMandragoras][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	// The habanero, which spits.
	constexpr int32 Habanero = 4;
	Tests::FEncounter Encounter(Arts.Find(), "", {ClassicFoeKinds::Mandragora, 0}, Habanero, 20.0f, {0, 0});
	FAsking Of;
	Encounter.World.Trophies = &Of.Asks;
	struct FStruck final : Tests::FQuietFight
	{
		void WasStruck() override { ++Blows; }
		int32 Blows = 0;
	};
	FStruck Fight;
	Encounter.World.Fight = &Fight;
	const auto Nothing = [](int32) {};
	Encounter.Play("20 3:X 70", Nothing);
	REQUIRE(Encounter.Who(1) != nullptr);
	REQUIRE_FALSE(Encounter.Who(1)->bHidden);
	// The fire it sets her on takes life too, but is no blow.
	bool bEach = true;
	for (int32 Step = 0; Step < 20000 && Fight.Blows < 5 && Encounter.Who(1) != nullptr; ++Step)
	{
		// She keeps by it, and gets well.
		const float Off = Encounter.Who(1)->Place[0] - Encounter.Her->Place[0];
		Encounter.Play(std::abs(Off) < 60.0f ? "1" : Off < 0.0f ? "1:L" : "1:R", Nothing);
		Encounter.Her->HaveLife(Encounter.Her->MostLife());
		bEach = bEach && Of.Counts.MandragoraBlows == Fight.Blows;
	}
	CHECK(bEach);
	CHECK(Fight.Blows == 5);
	CHECK(Of.Taken() == FNumbers{Trophy::Mandragoras});
}

TEST_CASE("The phozons Classic's played one takes are counted for their trophy", "[Trophies][ClassicTrophies][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	Tests::FEncounter Encounter(Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
	FAsking Of;
	Of.Counts.Phozons = 997;
	Encounter.World.Trophies = &Of.Asks;
	Encounter.Her->TakePhozon(Encounter.Her->Place);
	Encounter.World.Played = nullptr;
	Encounter.Her->TakePhozon(Encounter.Her->Place);
	Encounter.World.Played = Encounter.Her;
	Encounter.Her->TakePhozon(Encounter.Her->Place);
	CHECK(Of.Taken().empty());
	Encounter.Her->TakePhozon(Encounter.Her->Place);
	CHECK(Of.Counts.Phozons == 1000);
	CHECK(Of.Taken() == FNumbers{Trophy::Phozons});
}

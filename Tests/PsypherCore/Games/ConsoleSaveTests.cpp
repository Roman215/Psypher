#include "Foundation/WholeFiles.h"
#include "Games/ConsoleSaves.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Support/ConsoleSaveWords.h"
#include "Support/TitleWalk.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <bit>
#include <numeric>
#include <span>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;
using Simulation::FClassicSave;

namespace
{
	/** Where a file of the consoles' keeps the games. */
	constexpr std::size_t RefinedBlock = 0x20400, RefinedGames = RefinedBlock + 0x10, EachRefined = 0x18610, RecordAt = RefinedBlock + 0xF3CB0;
	constexpr std::size_t ClassicGames = 0x408, EachClassic = 0x4914;
	/** And where a game of the Refined mode keeps its characters. */
	constexpr std::size_t Characters = 0x2280, EachCharacter = 0x44E0;

	/** A file as the consoles' releases write it, its numbers in the order of either. */
	struct FConsoleFile
	{
		explicit FConsoleFile(bool bInHighFirst = false, uint32 Version = 0xF) : bHighFirst(bInHighFirst), Bytes(FConsoleSave::Size)
		{
			Text(4, "OSSD");
			Put<uint32>(8, 0x2B);
			Text(RefinedBlock + 4, "OSD2");
			Put<uint32>(RefinedBlock + 8, Version);
		}

		template <typename TNumber>
		void Put(std::size_t At, TNumber Value)
		{
			for (std::size_t Byte = 0; Byte < sizeof(TNumber); ++Byte)
			{
				const std::size_t Shift = 8 * (bHighFirst ? sizeof(TNumber) - 1 - Byte : Byte);
				Bytes[At + Byte] = static_cast<uint8>(static_cast<uint64>(Value) >> Shift);
			}
		}
		void Put(std::size_t At, float Value) { Put(At, std::bit_cast<uint32>(Value)); }
		void Text(std::size_t At, std::string_view Words) { std::ranges::copy(Words, Bytes.begin() + static_cast<std::ptrdiff_t>(At)); }
		void Take(std::size_t At, std::span<const FSavedWord> Words)
		{
			for (const FSavedWord& Each : Words)
			{
				Put(At + Each.At, Each.Word);
			}
		}
		/** The sum a Classic game begins with. */
		void Sum(std::size_t Game)
		{
			const auto First = Bytes.begin() + static_cast<std::ptrdiff_t>(Game);
			Put(Game, std::accumulate(First + 4, First + EachClassic, uint32{0}));
		}

		bool bHighFirst;
		std::vector<uint8> Bytes;
	};

	FConsoleSave Read(const FConsoleFile& File)
	{
		auto Save = FConsoleSave::Read(File.Bytes);
		REQUIRE(Save);
		return std::move(*Save);
	}

	FGameSave GameOf(uint32 Frames, int32 Day)
	{
		FGameSave Game;
		Game.Frames = Frames;
		Game.TimesSaved = 1;
		Game.Saved = {2016, 6, Day, 12, 0, 0};
		return Game;
	}

	FClassicSave ClassicOf(uint64 Steps, int32 Day)
	{
		FClassicSave Game;
		Game.Steps = Steps;
		Game.Saved = {2016, 6, Day};
		return Game;
	}
}

TEST_CASE("A game the original's own routines have kept is read as it was", "[Games][ConsoleSaves]")
{
	FConsoleFile File;
	constexpr std::size_t Third = RefinedGames + 2 * EachRefined;
	File.Take(Third, RefinedAsKept);
	// What the original counts as it writes the file.
	File.Put<int32>(Third + 0x5C, 7);
	const FConsoleSave Save = Read(File);
	CHECK(Save.Refined[0] == nullptr);
	CHECK(Save.Classic[0] == nullptr);
	REQUIRE(Save.Refined[2] != nullptr);
	const FGameSave& Game = *Save.Refined[2];
	CHECK(Game.TimesSaved == 7);
	CHECK(Game.Saved == FSaveDate{2014, 1, 1, 1, 0, 0});
	CHECK(Game.LastBook == -1);
	CHECK(Game.LastBattles.Sent == std::array<int32, 5>{-1, -1, -1, -1, -1});
	for (std::size_t Book = 0; Book < Game.Books.size(); ++Book)
	{
		CHECK(Game.Books[Book].bPlayed == (Book == PlayerCharacter::Oswald));
	}
	CHECK_FALSE(Game.Books[PlayerCharacter::Oswald].Place);

	const FPlayerRecord Oswald = Game.PlayerOf(PlayerCharacter::Oswald);
	CHECK(Oswald.Level == 12);
	CHECK(Oswald.Experience == 3456);
	CHECK(Oswald.HitPoints == 321);
	CHECK(Oswald.PhozonPoints == 6);
	CHECK(Oswald.Stock == 77);
	CHECK(Oswald.EatenHitPoints == 40);
	CHECK(Oswald.KeptHeal == 9);
	CHECK(Oswald.SkillPoints == 5);
	CHECK(Oswald.Inventory.Gold == 250);
	CHECK(Oswald.Inventory.CountItem(1) == 1);
	const int32 Eaten = Oswald.Inventory.PlaceOf(60, 2);
	REQUIRE(0 <= Eaten);
	CHECK(Oswald.Inventory.RecordAt(Eaten)->Uses == 3);
	// Both accessories, each worn by the number it was given as it came into his bag.
	for (std::size_t Place = 0; Place < 2; ++Place)
	{
		const int32 Worn = Oswald.Inventory.PlaceOf(Place == 0 ? 250 : 262, 0);
		REQUIRE(0 <= Worn);
		CHECK(Oswald.Inventory.Worn[Place] == Oswald.Inventory.RecordAt(Worn)->Serial);
	}
	CHECK(Oswald.Inventory.Worn[2] == 0);
	REQUIRE(Oswald.Effects.size() == 1);
	CHECK(Oswald.Effects[0].Kind == 4);
	CHECK(Oswald.Effects[0].Time == 900.0f);
	CHECK(Oswald.Effects[0].TimeMade == 900.0f);
	CHECK(Oswald.Effects[0].Values == std::array{1.0f, 2.0f, 3.0f});
	CHECK(Oswald.ItemBoxes[PlayerCharacter::Gwendolyn].CountItem(61) == 1);
	CHECK(Oswald.ItemBoxes[PlayerCharacter::Cornelius].CountItem(61) == 0);
}

TEST_CASE("A Classic game the original's own routines have kept is read as it was", "[Games][ConsoleSaves]")
{
	using namespace Simulation;
	FConsoleFile File;
	constexpr std::size_t Second = ClassicGames + EachClassic;
	File.Take(Second, ClassicAsKept);
	const FConsoleSave Save = Read(File);
	CHECK(Save.Refined[0] == nullptr);
	CHECK(Save.Classic[0] == nullptr);
	REQUIRE(Save.Classic[1] != nullptr);
	const FClassicSave& Game = *Save.Classic[1];
	CHECK(Game.Steps == 123456);
	CHECK(Game.BooksTold == 1);
	CHECK(Game.Saved == FSaveDate{2016, 6, 7});
	CHECK(Game.Flags.Bit(0x46));
	CHECK_FALSE(Game.Flags.Bit(0x47));
	CHECK(Game.Flags.Word(ClassicWord::Difficulty) == 1);
	CHECK_FALSE(Game.Of(0, FClassicSave::EWhen::AtHome).Her);
	CHECK(Game.Of(0, FClassicSave::EWhen::Last).Her);
	CHECK(Game.Of(0, FClassicSave::EWhen::Last).At.File.empty());
	CHECK_FALSE(Game.Of(1, FClassicSave::EWhen::Last).Her);

	const FClassicKept& Before = Game.Of(0, FClassicSave::EWhen::BeforeBattle);
	CHECK(Before.At.File == "A1_2H.zld");
	CHECK(Before.At.Stage == 1);
	CHECK(Before.At.Place[1] == 1000.0f);
	CHECK(Before.Chapter == 3);
	CHECK(Before.Act == 4);
	REQUIRE(Before.Her);
	const FClassicPlayerKept& Her = *Before.Her;
	CHECK(Her.Life == 100);
	CHECK(Her.LifeLevel == 4);
	CHECK(Her.StrengthLevel == 6);
	CHECK(Her.LifeExperience == 250);
	CHECK(Her.Stock == 55);
	CHECK(Her.Ailments[0].Degree == 2);
	CHECK(Her.Ailments[0].Left == Catch::Approx(0.9944).margin(0.0001));
	CHECK(Her.Ailments[1].Degree == 0);
	CHECK(Her.Bags.Count() == 2);
	CHECK(Her.Bags.All()[1].Count() == 0);
	const FClassicBag& Bag = Her.Bags.Now();
	CHECK(Bag.Places() == 8);
	CHECK(Bag.Kind() == 3);
	REQUIRE(Bag.Count() == 4);
	const auto Lies = [&Bag](std::size_t Place, uint16 Item, uint8 Number, uint8 Grade, bool bWorn)
	{
		const FClassicCarried& What = *Bag.At(Place);
		CAPTURE(Place, What.Item, What.Number, What.Grade, What.bWorn);
		CHECK((What.Item == Item && What.Number == Number && What.Grade == Grade && What.bWorn == bWorn));
	};
	// The ring she wears, a fruit with a bite taken off it, a phial and a mix.
	Lies(0, 76, 0x1C, 1, true);
	Lies(1, 2, 0, 2, false);
	Lies(2, 60, 0x88, 1, false);
	Lies(3, 40, 6, 1, false);
	CHECK(Her.Purse.Count(3) == 2);
	CHECK(Her.Purse.Worth() == 2 * FClassicPurse::WorthOf(3));
}

TEST_CASE("Both consoles' orders of a number's bytes are read alike", "[Games][ConsoleSaves]")
{
	constexpr std::size_t Game = RefinedGames + 9 * EachRefined, Cornelius = Game + Characters + 1 * EachCharacter;
	std::vector<std::vector<uint8>> Written;
	for (const bool bHighFirst : {false, true})
	{
		FConsoleFile File(bHighFirst);
		File.Put<uint32>(Game + 0x20, 432001);
		File.Put<uint32>(Game + 0x28, 216000);
		File.Put<int32>(Game + 0x3C, 2016);
		File.Put<int32>(Game + 0x40, 6);
		File.Put<int32>(Game + 0x44, 14);
		File.Put<int32>(Game + 0x5C, 3);
		File.Put<uint8>(Game + 0x1800, 1);
		File.Put<uint8>(Game + 0x1800 + 12, 4);
		File.Put<uint8>(Game + 0x18465, 2);
		// A flag of the story's and one of the stages', a tutorial done, a skill's level and where it is set.
		File.Put<uint32>(Game + 0x2000 + GameFlag::Cleared / 32 * 4, 1u << GameFlag::Cleared % 32);
		File.Put<uint32>(Game + 0x2000 + 0x40, 1u << 3);
		File.Put<uint32>(Game + 0x17AE4, 1u << 10);
		File.Put<uint8>(Game + 0x17AFC + 140, 3);
		constexpr std::size_t Shortcut = Game + 0x17AFC + 0x3B8 + 0xF0 + 7 * 12;
		File.Put<int32>(Shortcut, 140);
		File.Put<int32>(Shortcut + 4, 22);
		File.Put<uint8>(Shortcut + 8, 1);

		File.Put<int32>(Cornelius + 0x190, 12);
		File.Put<int32>(Cornelius + 0x198, 321);
		File.Put<int32>(Cornelius + 0x1F0, 2);
		File.Put<int32>(Cornelius + 0x1F8, 2);
		File.Put<int32>(Cornelius + 0x1FC, 4);
		File.Put(Cornelius + 0x200, 812.5f);
		File.Put(Cornelius + 0x208, -1.0f);
		File.Put<int32>(Cornelius + 0x210, 250);
		File.Put<int32>(Cornelius + 0x224, -1);
		File.Put<uint32>(Cornelius + 0x800, 5);
		// The third accessory found, and a book that has been played.
		File.Put<uint32>(Cornelius + 0x808, 1u << 2);
		File.Put<uint32>(Cornelius + 0x818, 1);
		// Stages 6 and 40 have grown what they grow; a chicken lies about.
		File.Put<uint64>(Cornelius + 0x900 + 0xF90, uint64{1} << 6 | uint64{1} << 40);
		for (std::size_t Thing = 0; Thing < 64; ++Thing)
		{
			File.Put<uint8>(Cornelius + 0x900 + 0x204 + Thing * 0x30 + 0x29, 0xFF);
		}
		constexpr std::size_t Lies = Cornelius + 0x900 + 0x204;
		File.Put(Lies + 0x20, 1500.0f);
		File.Put<uint8>(Lies + 0x28, 6);
		File.Put<uint8>(Lies + 0x29, 20);
		File.Put<uint8>(Lies + 0x2A, 3 << 2 | 1);
		File.Put<uint32>(Lies + 0x2C, 1);
		File.Put<uint32>(Cornelius + 0x900 + 0xE04, 1);
		// His bag: what every bag begins with, then a fruit.
		const FPlayerInventory Empty;
		const std::span<const FInventoryItem> Begins = Empty.Items();
		File.Put<int32>(Cornelius + 0x1898, static_cast<int32>(Begins.size()) + 1);
		for (std::size_t Index = 0; Index <= Begins.size(); ++Index)
		{
			const std::size_t At = Cornelius + 0x189C + Index * 0x20;
			const bool bFruit = Index == Begins.size();
			File.Put<int32>(At, bFruit ? 60 : Begins[Index].Item);
			File.Put<int32>(At + 4, bFruit ? 3 : 0);
			File.Put<int32>(At + 8, bFruit ? 0 : Begins[Index].Count);
			File.Put<uint16>(At + 0xC, bFruit ? 7 : 0);
			File.Put<uint8>(At + 0xE, bFruit ? 2 : 0);
			File.Put<uint8>(At + 0xF, bFruit ? 0 : Begins[Index].Flags);
		}

		File.Put<uint32>(RecordAt, 1);
		File.Put<uint32>(RecordAt + 8, 1);

		constexpr std::size_t Classic = ClassicGames + 4 * EachClassic, Her = Classic + 4 + 0xC64 + 0x420;
		File.Put<int32>(Her, 90);
		File.Put<int32>(Her + 4, 120);
		File.Put<uint16>(Her + 0x2C, 0xFFFF);
		File.Put<uint32>(Her + 0x28, 1);
		File.Put<uint8>(Her + 0x50, 4);
		File.Put<uint16>(Her + 0x54, 2);
		File.Put<uint8>(Her + 0x57, 3);
		File.Text(Her + 0x3EC, "A2_1.zld");
		File.Put(Her + 0x40C, 640.0f);
		File.Put<uint32>(Classic + 4 + 0xC64 + 0xC60, 777);
		File.Put<uint32>(Classic + 0x3EFC + 4 * Simulation::ClassicWord::Difficulty, 2);
		File.Put<uint32>(Classic + 0x4700 + 4 * 2, 1u << 6);
		File.Put<uint32>(Classic + 0x4904, 99999);
		File.Put<uint16>(Classic + 0x4908, 2016);
		File.Put<uint8>(Classic + 0x490A, 6);
		File.Put<uint8>(Classic + 0x490B, 9);
		File.Put<uint32>(Classic + 0x4910, 1);
		File.Sum(Classic);

		const FConsoleSave Save = Read(File);
		REQUIRE(Save.Refined[9] != nullptr);
		REQUIRE(Save.Classic[4] != nullptr);
		CHECK(Save.Record == FGamesRecord{true, {false, true}});
		Written.push_back(Save.Refined[9]->Write());
		Written.push_back(Save.Classic[4]->Write());
		if (!bHighFirst)
		{
			continue;
		}

		const FGameSave& Read = *Save.Refined[9];
		CHECK(Read.Frames == 432001);
		CHECK(Read.Books[1].Frames == 216000);
		CHECK(Read.Saved == FSaveDate{2016, 6, 14});
		CHECK(Read.LastBook == PlayerCharacter::Cornelius);
		CHECK(Read.Difficulty == EDifficulty::Hard);
		CHECK(Read.bCleared());
		CHECK(Read.StageFlags.test(3));
		REQUIRE(Read.Books[1].Place);
		CHECK(Read.Books[1].Place->Round == 2);
		CHECK(Read.Books[1].Place->Stage == 4);
		CHECK(Read.Books[1].Place->Position == std::array{812.5f, 0.0f});
		CHECK(Read.Books[1].Place->Facing == -1.0f);
		const FPlayerRecord Player = Read.PlayerOf(PlayerCharacter::Cornelius);
		CHECK(Player.Level == 12);
		CHECK(Player.HitPoints == 321);
		CHECK(Player.Inventory.Gold == 250);
		const int32 Fruit = Player.Inventory.PlaceOf(60, 2);
		REQUIRE(0 <= Fruit);
		CHECK(Player.Inventory.RecordAt(Fruit)->Uses == 3);
		CHECK(Player.Inventory.RecordAt(Fruit)->SortDetail == 7);
		CHECK(Player.Progress.Acquired.PlayerFlags == 5);
		CHECK(Player.Progress.Acquired.Counts[12] == 4);
		CHECK(Player.Progress.Acquired.Indexed[140] == 3);
		CHECK(Player.Progress.HasFoundEquipment(252));
		CHECK(Player.Progress.TutorialsDone.test(10));
		CHECK(Player.Progress.Shortcuts[1][7].Skill == 140);
		CHECK(Player.Progress.Shortcuts[1][7].Input == 22);
		CHECK(Player.Progress.Shortcuts[1][7].bAirOnly);
		FRoundMemory Memory = Read.MemoryOf(PlayerCharacter::Cornelius);
		CHECK_FALSE(Memory.CameFrom);
		CHECK_FALSE(Memory.GrowsNow(6));
		CHECK_FALSE(Memory.GrowsNow(40));
		CHECK(Memory.GrowsNow(7));
		REQUIRE(Memory.Left().size() == 1);
		CHECK(Memory.Left()[0].Stage == 6);
		CHECK(Memory.Left()[0].Type == 20);
		CHECK(Memory.Left()[0].Amount == 3);
		CHECK(Memory.Left()[0].Place[0] == 1500.0f);
		CHECK(Memory.Left()[0].Facing == 1.0f);

		const FClassicSave& Classics = *Save.Classic[4];
		CHECK(Classics.Steps == 99999);
		CHECK(Classics.StepsOf[1] == 777);
		CHECK(Classics.Saved == FSaveDate{2016, 6, 9});
		CHECK(Classics.Flags.Word(Simulation::ClassicWord::Difficulty) == 2);
		CHECK(Classics.Flags.Bit(0x46));
		const Simulation::FClassicKept& Last = Classics.Of(1, FClassicSave::EWhen::Last);
		CHECK(Last.At.File == "A2_1.zld");
		CHECK(Last.At.Place[0] == 640.0f);
		REQUIRE(Last.Her);
		CHECK(Last.Her->Life == 90);
		CHECK(Last.Her->Ailments[0].Left == 1.0f);
		CHECK(Last.Her->Bags.Now().Places() == 4);
		REQUIRE(Last.Her->Bags.Now().At(0));
		CHECK(Last.Her->Bags.Now().At(0)->Grade == 3);
	}
	CHECK(Written[0] == Written[2]);
	CHECK(Written[1] == Written[3]);
}

TEST_CASE("The first versions' games keep their skills in another order", "[Games][ConsoleSaves]")
{
	FConsoleFile File(true, 0xE);
	File.Put<int32>(RefinedGames + 0x5C, 1);
	File.Put<uint8>(RefinedGames + 0x17AFC + 1, 2);
	File.Put<uint8>(RefinedGames + 0x17AFC + 9, 3);
	const FConsoleSave Save = Read(File);
	REQUIRE(Save.Refined[0] != nullptr);
	const auto& Levels = Save.Refined[0]->Progress.Acquired.Indexed;
	CHECK(Levels[7] == 2);
	CHECK(Levels[14] == 3);
	CHECK(std::accumulate(Levels.begin(), Levels.end(), 0) == 5);
}

TEST_CASE("What is no whole game is passed over, and what is no save data is told from what is encrypted", "[Games][ConsoleSaves]")
{
	const FSavesFolder Folder("ConsoleSaves");
	CHECK(FindConsoleSaves(Folder.Path).Found.empty());
	CHECK_FALSE(FindConsoleSaves(Folder.Path).bLocked);

	FConsoleFile File;
	File.Take(ClassicGames, ClassicAsKept);
	File.Take(ClassicGames + EachClassic, ClassicAsKept);
	// One of a Classic game's bytes is another: its sum is wrong.
	File.Bytes[ClassicGames + 0x500] ^= 1;
	// A bag with more in it than one can hold.
	File.Put<int32>(RefinedGames + 0x5C, 1);
	File.Put<uint32>(RefinedGames + Characters + 0x818, 1);
	File.Put<int32>(RefinedGames + Characters + 0x1898, 129);
	{
		const FConsoleSave Save = Read(File);
		CHECK(Save.Classic[0] == nullptr);
		CHECK(Save.Classic[1] != nullptr);
		CHECK(Save.Refined[0] == nullptr);
	}

	REQUIRE_FALSE(ReplaceWholeFile(Folder.Path / "Notes.dat", std::vector<uint8>(FConsoleSave::Size)));
	CHECK_FALSE(FindConsoleSaves(Folder.Path).bLocked);
	// As the PS3 gives it away: of the game's name, but not its words.
	REQUIRE_FALSE(ReplaceWholeFile(Folder.Path / "BLUS31601" / "SAVE0.DAT", std::vector<uint8>(FConsoleSave::Size, 0x5A)));
	CHECK(FindConsoleSaves(Folder.Path).Found.empty());
	CHECK(FindConsoleSaves(Folder.Path).bLocked);
	// One that is read makes up for it, whatever it is called.
	REQUIRE_FALSE(ReplaceWholeFile(Folder.Path / "Mine" / "from my console.bin", File.Bytes));
	CHECK(FindConsoleSaves(Folder.Path).Found.size() == 1);
	CHECK_FALSE(FindConsoleSaves(Folder.Path).bLocked);

	File.Put<uint32>(RefinedBlock + 8, 0x10);
	CHECK_FALSE(FConsoleSave::Read(File.Bytes));
	File.Put<uint32>(RefinedBlock + 8, 0xF);
	File.Bytes[4] = 'X';
	CHECK_FALSE(FConsoleSave::Read(File.Bytes));
	CHECK_FALSE(FConsoleSave::Read({}));
}

TEST_CASE("The consoles' games come into the places that are empty, once each, and the player's own stay as they are", "[Games][ConsoleSaves]")
{
	const FSavesFolder Folder("ConsoleSavesBrought");
	std::vector<FConsoleSave> Consoles(2);
	for (int32 Each = 0; Each < 9; ++Each)
	{
		Consoles[0].Refined[static_cast<std::size_t>(Each)] = std::make_unique<FGameSave>(GameOf(1000 + static_cast<uint32>(Each), 20 - Each));
	}
	// The same game on the other console too, and one more of either mode.
	Consoles[1].Refined[5] = std::make_unique<FGameSave>(GameOf(1004, 16));
	Consoles[1].Refined[6] = std::make_unique<FGameSave>(GameOf(9000, 1));
	Consoles[1].Classic[0] = std::make_unique<FClassicSave>(ClassicOf(50, 9));
	Consoles[1].Classic[3] = std::make_unique<FClassicSave>(ClassicOf(60, 3));
	Consoles[1].Record = {true, {false, true}};

	REQUIRE_FALSE(ReplaceWholeFile(Folder.Path / "Game02.save", std::vector<uint8>(100)));
	FGameSaves Saves(Folder.Path);
	FGameSave Mine = GameOf(5, 1);
	REQUIRE_FALSE(Saves.Save(3, Mine, {2026, 12, 24, 10, 0, 0}));
	REQUIRE_FALSE(Saves.KeepRecord({false, {true, false}}));

	CHECK(Saves.CountNew(Consoles) == 12);
	const FBroughtGames First = Saves.Bring(Consoles);
	CHECK(First.Added == 12);
	CHECK(First.NoPlace == 0);
	CHECK_FALSE(First.bFailed);
	CHECK(Saves.Record() == FGamesRecord{true, {true, true}});
	const auto Check = [&](FGameSaves& Of)
	{
		CHECK(Of.At(3)->Frames == 5);
		// It is still the last played here, by which one goes on from the title.
		CHECK(Of.Last() == 3);
		CHECK(Of.IsBroken(1));
		// From the one saved last on, in its own place if it can: the two saved first come behind the console's ten.
		CHECK(Of.At(0)->Frames == 1000);
		CHECK(Of.At(0)->Saved == FSaveDate{2016, 6, 20, 12, 0, 0});
		CHECK(Of.At(0)->TimesSaved == 1);
		CHECK(Of.At(2)->Frames == 1001);
		CHECK(Of.At(9)->Frames == 1007);
		CHECK(Of.At(10)->Frames == 1008);
		CHECK(Of.At(11)->Frames == 9000);
		CHECK(Of.Classic().At(0)->Steps == 50);
		CHECK(Of.Classic().At(3)->Steps == 60);
		CHECK(Of.Classic().Last() == 0);
	};
	Check(Saves);
	FGameSaves Again(Folder.Path);
	Check(Again);
	CHECK(Again.Record() == FGamesRecord{true, {true, true}});

	// What is here already does not come twice; with every other place taken, an emptied one takes the first of those that are missing.
	CHECK(Again.CountNew(Consoles) == 0);
	for (int32 Place = 12; Place < FGameSaves::Places; ++Place)
	{
		FGameSave Filler = GameOf(20000 + static_cast<uint32>(Place), 1);
		REQUIRE_FALSE(Again.Save(Place, Filler, {2026, 12, 24, 11, 0, 0}));
	}
	Again.Loaded(3);
	for (const int32 Place : {10, 11, 5}) { REQUIRE_FALSE(Again.Delete(Place)); }
	FGameSave Filler = GameOf(20000, 1);
	for (const int32 Place : {10, 11}) { REQUIRE_FALSE(Again.Save(Place, Filler, {2026, 12, 24, 11, 0, 0})); }
	Again.Loaded(3);
	CHECK(Again.CountNew(Consoles) == 3);
	const FBroughtGames Second = Again.Bring(Consoles);
	CHECK(Second.Added == 1);
	CHECK(Second.NoPlace == 2);
	REQUIRE(Again.At(5) != nullptr);
	CHECK(Again.Last() == 3);
}

TEST_CASE("Where none has been played here, the one saved last on the console is gone on with", "[Games][ConsoleSaves]")
{
	const FSavesFolder Folder("ConsoleSavesFirst");
	std::vector<FConsoleSave> Consoles(1);
	Consoles[0].Refined[0] = std::make_unique<FGameSave>(GameOf(100, 20));
	Consoles[0].Refined[7] = std::make_unique<FGameSave>(GameOf(300, 2));
	FGameSaves Saves(Folder.Path);
	CHECK(Saves.CountNew(Consoles) == 2);
	CHECK(Saves.Bring(Consoles).Added == 2);
	CHECK(Saves.Last() == 0);
	CHECK(FGameSaves(Folder.Path).Last() == 0);
	CHECK(Saves.At(7)->Frames == 300);
	CHECK(Saves.CountNew(Consoles) == 0);
}

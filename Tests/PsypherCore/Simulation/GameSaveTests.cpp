#include "Formats/ZipArchive.h"
#include "Foundation/WholeFiles.h"
#include "Games/GameSaves.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Objects/Attic.h"

#include <catch_amalgamated.hpp>

#include <filesystem>
#include <string>

using namespace Psypher;

namespace
{
	struct FScratchFolder
	{
		explicit FScratchFolder(const std::string& Name)
			: Path(std::filesystem::temp_directory_path() / ("PsypherTests-" + Name)) { std::filesystem::remove_all(Path); }
		~FScratchFolder() { std::filesystem::remove_all(Path); }
		std::filesystem::path Path;
	};

	FInventoryItem Fruit(int32 Uses)
	{
		FInventoryItem Item;
		Item.Item = 60;
		Item.Grade = 2;
		Item.Uses = Uses;
		return Item;
	}

	/** Oswald's book put down on a stage of his second chapter's round, with something of everything. */
	std::unique_ptr<FGameSave> Played()
	{
		auto Game = std::make_unique<FGameSave>();
		FPlayerRecord Player;
		Player.Level = 12;
		Player.Experience = 3456;
		Player.HitPoints = 321;
		Player.Stock = 77;
		Player.PowerUps = {true, 62.0f, false, 11.0f};
		Player.Effects.push_back({4, 30.0f, 60.0f, {1.0f, 2.0f, 3.0f}, 2, 1});
		Player.Inventory.Gold = 250;
		REQUIRE(Player.Inventory.Store(Fruit(3)));
		REQUIRE(Player.ItemBoxes[1].Store(Fruit(0), false));
		Player.Progress.Acquired.PlayerFlags = 5;
		Player.Progress.Acquired.Indexed[140] = 3;
		Player.Progress.AreaMaps.set(2);
		Player.Progress.SmallKeys[4] = 2;
		Player.Progress.DishesEaten[6] = 3;
		Player.Progress.HintsTold.set(26);
		Player.Progress.GuardReminders = 7;
		Player.Progress.FindEquipment(255);
		Player.Progress.TextFound[90] = Player.Progress.TextCopies[90] = 1;
		Player.Progress.TextFound[8] = Player.Progress.TextCopies[8] = 1;
		Player.Progress.TutorialsDone.set(10);
		Player.Progress.Shortcuts[3][7] = {140, 22, true};

		FRoundMemory Memory;
		Memory.Progress.Flags.set(40000);
		Memory.Progress.Flags.set(FStageProgress::OwnFlag);
		Memory.Progress.PrefixFlags.set(GameFlag::BookSeen + 3);
		Memory.Progress.RoundItems[0] = 9;
		Memory.Progress.SetCharacterCount(17, 4);
		Memory.CameFrom = {3, 2, 5};
		REQUIRE(Memory.GrowsNow(6));
		Memory.Win(PlayerCharacter::Oswald, 2, 1, 4);
		FStory Story(PlayerCharacter::Oswald, 0, {});
		Story.Resume({2, 3, FStory::EAct::InArea, 0, 0, {3, 5}});
		Game->Keep(PlayerCharacter::Oswald, Player, Story, Memory, FGameSave::FPlace{2, 4, {812.5f, -3.0f}, -1.0f});
		Game->LastBattles = {3, {1, 3, -1, -1, -1}, 2, 5000};
		Game->Books[3].Frames = 216000;
		Game->Frames = 432001;
		Game->Difficulty = EDifficulty::Hard;
		return Game;
	}

	void CheckPlayed(const FGameSave& Game)
	{
		CHECK(Game.LastBook == PlayerCharacter::Oswald);
		CHECK(Game.Difficulty == EDifficulty::Hard);
		CHECK(Game.Frames == 432001);
		CHECK(Game.LastBattles.Battle == 3);
		CHECK(Game.LastBattles.Sent == std::array<int32, 5>{1, 3, -1, -1, -1});
		CHECK(Game.LastBattles.ActShown == 2);
		CHECK(Game.LastBattles.Frames == 5000);
		CHECK_FALSE(Game.Books[0].bPlayed);
		const FGameSave::FBook& Book = Game.Books[3];
		REQUIRE(Book.bPlayed);
		CHECK(Book.Frames == 216000);
		CHECK(Book.Story.Played == 2);
		CHECK(Book.Story.Furthest == 3);
		CHECK(Book.Story.Act == FStory::EAct::InArea);
		CHECK(Book.Story.Told == FStoryTold{3, 5});
		REQUIRE(Book.Place);
		CHECK(Book.Place->Round == 2);
		CHECK(Book.Place->Stage == 4);
		CHECK(Book.Place->Position == std::array{812.5f, -3.0f});
		CHECK(Book.Place->Facing == -1.0f);

		const FPlayerRecord Player = Game.PlayerOf(PlayerCharacter::Oswald);
		CHECK(Player.Level == 12);
		CHECK(Player.Experience == 3456);
		CHECK(Player.HitPoints == 321);
		CHECK(Player.Stock == 77);
		CHECK(Player.PowerUps.bFirst);
		CHECK(Player.PowerUps.First == 62.0f);
		CHECK(Player.PowerUps.Second == 11.0f);
		REQUIRE(Player.Effects.size() == 1);
		CHECK(Player.Effects[0].Kind == 4);
		CHECK(Player.Effects[0].Values[2] == 3.0f);
		CHECK(Player.Inventory.Gold == 250);
		CHECK(Player.Inventory.CountItem(60) == 1);
		const int32 Place = Player.Inventory.PlaceOf(60, 2);
		REQUIRE(0 <= Place);
		CHECK(Player.Inventory.RecordAt(Place)->Uses == 3);
		CHECK(Player.ItemBoxes[1].CountItem(60) == 1);
		CHECK(Player.Progress.Acquired.PlayerFlags == 5);
		CHECK(Player.Progress.Acquired.Indexed[140] == 3);
		CHECK(Player.Progress.HasAreaMap(3));
		CHECK(Player.Progress.SmallKeys[4] == 2);
		CHECK(Player.Progress.DishesEaten[6] == 3);
		CHECK(Player.Progress.HintsTold.test(26));
		CHECK(Player.Progress.GuardReminders == 7);
		CHECK(Player.Progress.HasFoundEquipment(255));
		CHECK(Player.Progress.TutorialsDone.test(10));
		CHECK(Player.Progress.Shortcuts[3][7].Skill == 140);
		CHECK(Player.Progress.Shortcuts[3][7].bAirOnly);

		FRoundMemory Memory = Game.MemoryOf(PlayerCharacter::Oswald);
		CHECK(Memory.Progress.Flags.test(40000));
		CHECK(Memory.Progress.Flags.test(FStageProgress::OwnFlag));
		CHECK(Memory.Progress.PrefixFlags.test(GameFlag::BookSeen + 3));
		CHECK(Memory.Progress.Remembers(9));
		CHECK(Memory.Progress.CharacterCount(17) == 4);
		REQUIRE(Memory.CameFrom);
		CHECK(Memory.CameFrom->Door == 5);
		CHECK_FALSE(Memory.GrowsNow(6));
		CHECK(Memory.GrowsNow(7));
		CHECK(Memory.HasWon(1));
		CHECK_FALSE(Memory.HasWon(2));
		CHECK(Memory.Grades.Best(PlayerCharacter::Oswald, 2, 1) == 4);
	}
}

TEST_CASE("A saved game is read again as it was written", "[Simulation]")
{
	const auto Game = Played();
	CheckPlayed(*Game);
	const std::vector<uint8> Bytes = Game->Write();
	const auto Again = FGameSave::Read(Bytes);
	REQUIRE(Again);
	CheckPlayed(**Again);
	CHECK((*Again)->Write() == Bytes);
}

TEST_CASE("A broken saved game is told from a whole one", "[Simulation]")
{
	const std::vector<uint8> Bytes = Played()->Write();
	CHECK_FALSE(FGameSave::Read({}));
	CHECK_FALSE(FGameSave::Read(std::span(Bytes).first(20)));
	CHECK_FALSE(FGameSave::Read(std::span(Bytes).first(Bytes.size() - 1)));
	for (const std::size_t At : {std::size_t{0}, std::size_t{11}, std::size_t{30}, std::size_t{60}, Bytes.size() / 2, Bytes.size() - 1})
	{
		std::vector<uint8> Broken = Bytes;
		Broken[At] ^= 0x10;
		INFO(At);
		CHECK_FALSE(FGameSave::Read(Broken));
	}
}

TEST_CASE("What the books share is the game's, and each character's own stays her own", "[Simulation]")
{
	const auto Game = Played();
	FPlayerRecord Velvet;
	Velvet.Level = 3;
	Velvet.Progress = Game->Progress;
	Velvet.Progress.Acquired.PlayerFlags = 8;
	Velvet.Progress.DishesEaten[7] = 1;
	Velvet.Progress.FindEquipment(260);
	Velvet.Progress.TutorialsDone.set(12);
	Velvet.ItemBoxes = Game->ItemBoxes;
	Velvet.ItemBoxes[4].Gold = 9;
	FRoundMemory Hers = Game->MemoryOf(PlayerCharacter::Velvet);
	CHECK_FALSE(Hers.HasWon(1));
	CHECK_FALSE(Hers.Progress.Flags.test(FStageProgress::OwnFlag));
	Hers.Progress.Flags.set(41000);
	Game->Keep(PlayerCharacter::Velvet, Velvet, FStory(PlayerCharacter::Velvet, 0, {}), Hers, std::nullopt);

	CHECK(Game->LastBook == PlayerCharacter::Velvet);
	CHECK_FALSE(Game->Books[4].Place);
	CHECK(Game->PlayerOf(PlayerCharacter::Velvet).Progress.Acquired.PlayerFlags == 8);
	const FPlayerRecord Oswald = Game->PlayerOf(PlayerCharacter::Oswald);
	CHECK(Oswald.Level == 12);
	CHECK(Oswald.Progress.Acquired.PlayerFlags == 5);
	CHECK(Oswald.Progress.DishesEaten[6] == 3);
	CHECK(Oswald.Progress.DishesEaten[7] == 0);
	CHECK(Oswald.Progress.HasFoundEquipment(255));
	CHECK_FALSE(Oswald.Progress.HasFoundEquipment(260));
	CHECK(Oswald.Progress.TutorialsDone.test(12));
	CHECK(Oswald.ItemBoxes[4].Gold == 9);
	const FRoundMemory His = Game->MemoryOf(PlayerCharacter::Oswald);
	CHECK(His.HasWon(1));
	CHECK(His.Progress.Flags.test(40000));
	CHECK(His.Progress.Flags.test(41000));
}

TEST_CASE("A cleared game begun again keeps the characters and begins the story anew", "[Simulation]")
{
	constexpr int32 DoorKey = 632;
	const auto Game = Played();
	FInventoryItem Key;
	Key.Item = DoorKey;
	REQUIRE(Game->Books[3].Player.Inventory.Store(Key));
	REQUIRE(0 < Game->Books[3].Player.Inventory.CountItem(DoorKey));
	for (const std::size_t Flag : {std::size_t{0}, GameFlag::BookLies + 1, GameFlag::BookPickedUp + 1, GameFlag::PlateShown + 3, GameFlag::Cleared,
		GameFlag::FirstPart, std::size_t{209}, std::size_t{0x136}})
	{
		Game->Flags.set(Flag);
	}
	// A chest opened, a stage visited, a check point, and what is kept whatever happens.
	for (const std::size_t Flag : {3u, 0x600u - 512u, 0x1040u - 512u, 0x1361u - 512u})
	{
		Game->StageFlags.set(Flag);
	}
	Game->Flags.set(GameFlag::BookSeen + AtticBooks::LastBattles);
	CHECK(Game->PlayerOf(PlayerCharacter::Oswald).Progress.bAllBoxesOpen);
	Game->BeginAgain();

	CHECK(Game->bTough());
	CHECK_FALSE(Game->bCleared());
	CHECK(Game->Parts() == 0);
	CHECK(Game->Frames == 0);
	CHECK(Game->Difficulty == EDifficulty::Hard);
	CHECK(Game->Flags.test(0));
	CHECK(Game->Flags.test(GameFlag::BookPickedUp + 1));
	CHECK(Game->Flags.test(GameFlag::PlateShown + 3));
	CHECK(Game->Flags.test(209));
	CHECK_FALSE(Game->Flags.test(GameFlag::BookLies + 1));
	CHECK_FALSE(Game->Flags.test(GameFlag::BookSeen + 3));
	CHECK_FALSE(Game->Flags.test(0x136));
	CHECK_FALSE(Game->StageFlags.test(3));
	CHECK_FALSE(Game->StageFlags.test(0x600 - 512));
	CHECK_FALSE(Game->StageFlags.test(0x1040 - 512));
	CHECK(Game->StageFlags.test(0x1361 - 512));
	CHECK(Game->Progress.TextFound[90] == 0);
	CHECK(Game->Progress.TextCopies[90] == 0);
	CHECK(Game->Progress.TextFound[8] == 1);

	const FGameSave::FBook& Book = Game->Books[3];
	CHECK(Book.bPlayed);
	CHECK(Book.Frames == 0);
	CHECK(Book.Story.Played == 0);
	CHECK(Book.Story.Furthest == 0);
	CHECK(Book.Story.Act == FStory::EAct::Begun);
	CHECK(Book.Story.Told == FStoryTold{3, 5});
	CHECK_FALSE(Book.Place);
	const FPlayerRecord Player = Game->PlayerOf(PlayerCharacter::Oswald);
	CHECK(Player.Level == 12);
	CHECK(Player.Inventory.Gold == 250);
	CHECK(Player.Inventory.CountItem(60) == 1);
	CHECK(Player.Inventory.CountItem(DoorKey) == 0);
	CHECK(Player.ItemBoxes[1].CountItem(60) == 1);
	// The others' boxes are shut until the last battles' book is seen again.
	CHECK_FALSE(Player.Progress.bAllBoxesOpen);
	CHECK(Player.Progress.Acquired.PlayerFlags == 5);
	CHECK(Player.Progress.Acquired.Indexed[140] == 3);
	CHECK(Player.Progress.TutorialsDone.test(10));
	CHECK(Player.Effects.empty());
	CHECK_FALSE(Player.Progress.HasAreaMap(3));
	CHECK(Player.Progress.SmallKeys[4] == 0);
	CHECK(Player.Progress.DishesEaten[6] == 0);
	CHECK_FALSE(Player.Progress.HasFoundEquipment(255));
	FRoundMemory Memory = Game->MemoryOf(PlayerCharacter::Oswald);
	CHECK_FALSE(Memory.Progress.Flags.test(FStageProgress::OwnFlag));
	CHECK_FALSE(Memory.Progress.Remembers(9));
	CHECK_FALSE(Memory.HasWon(1));
	CHECK_FALSE(Memory.CameFrom);
	CHECK(Memory.Grades.Best(PlayerCharacter::Oswald, 2, 1) == -1);
}

TEST_CASE("A story's parts are told by the last of their flags", "[Simulation]")
{
	FGameSave Game;
	CHECK(Game.Parts() == 0);
	Game.Flags.set(GameFlag::FirstPart);
	CHECK(Game.Parts() == 1);
	Game.Flags.set(GameFlag::LastPart);
	CHECK(Game.Parts() == 7);
}

TEST_CASE("Games are saved, found again and deleted in their places", "[Games]")
{
	const FScratchFolder Scratch("GameSaves");
	{
		FGameSaves Saves(Scratch.Path / "Refined");
		CHECK(Saves.Last() == -1);
		CHECK_FALSE(Saves.HasCleared());
		const auto Game = Played();
		REQUIRE_FALSE(Saves.Save(9, *Game, {2026, 12, 18, 9, 30, 5}));
		CHECK(Game->TimesSaved == 1);
		CHECK(Saves.Last() == 9);
		Game->Flags.set(GameFlag::Cleared);
		Game->Frames = 500000;
		REQUIRE_FALSE(Saves.Save(2, *Game, {2026, 12, 18, 9, 31, 0}));
		CHECK(Saves.Last() == 2);
		CHECK(Saves.HasCleared());
		// The game in play goes on apart from the one saved.
		Game->Frames = 1;
		CHECK(Saves.At(2)->Frames == 500000);
		// A file marked read-only, as a copy may bring it, is saved over and deleted as any other.
		REQUIRE_FALSE(Saves.Save(7, *Game, {2026, 12, 18, 9, 29, 0}));
		const auto Mark = [&Scratch] { std::filesystem::permissions(Scratch.Path / "Refined" / "Game08.save", std::filesystem::perms::owner_write, std::filesystem::perm_options::remove); };
		Mark();
		CHECK_FALSE(Saves.Save(7, *Game, {2026, 12, 18, 9, 29, 30}));
		Mark();
		CHECK_FALSE(Saves.Delete(7));
		CHECK_FALSE(std::filesystem::exists(Scratch.Path / "Refined" / "Game08.save"));
	}
	REQUIRE_FALSE(ReplaceWholeFile(Scratch.Path / "Refined" / "Game05.save", std::vector<uint8>(100)));
	FGameSaves Saves(Scratch.Path / "Refined");
	CHECK(Saves.Last() == 2);
	REQUIRE(Saves.At(9));
	CheckPlayed(*Saves.At(9));
	CHECK(Saves.At(9)->Saved.Minute == 30);
	CHECK(Saves.At(2)->TimesSaved == 2);
	CHECK(Saves.At(2)->bCleared());
	CHECK(Saves.At(4) == nullptr);
	CHECK(Saves.IsBroken(4));
	CHECK_FALSE(Saves.IsBroken(3));
	REQUIRE_FALSE(Saves.Delete(2));
	REQUIRE_FALSE(Saves.Delete(4));
	CHECK(Saves.At(2) == nullptr);
	CHECK_FALSE(Saves.IsBroken(4));
	CHECK(Saves.Last() == -1);
	CHECK_FALSE(FGameSaves(Scratch.Path / "Refined").HasCleared());
}

TEST_CASE("Either mode has a hundred places, of which a list shows the original's until they are used", "[Games][ClassicGame]")
{
	const FScratchFolder Scratch("ManySaves");
	const auto Listed = [](const FGameSaves& Saves)
	{
		const FClassicSaves& Classic = Saves.Classic();
		std::vector<int32> Rows;
		for (const bool bToSave : {false, true})
		{
			Rows.push_back(PlacesListed(Saves, ISavePlaces::OfOriginal, FGameSaves::Places, bToSave));
			Rows.push_back(PlacesListed(Classic, FClassicSaves::OfOriginal, FClassicSaves::Places, bToSave));
		}
		return Rows;
	};
	using FRows = std::vector<int32>;
	FGameSaves Saves(Scratch.Path);
	const auto Game = Played();
	Simulation::FClassicSave Other;
	const auto Fill = [&](int32 Place, int32 OfClassic)
	{
		REQUIRE_FALSE(Saves.Save(Place, *Game, {2026, 12, 31, 7, 0, 0}));
		REQUIRE_FALSE(Saves.Classic().Save(OfClassic, Other, {2026, 12, 31, 7, 0, 0}));
	};
	CHECK(Listed(Saves) == FRows{10, 5, 10, 5});
	Fill(8, 3);
	CHECK(Listed(Saves) == FRows{10, 5, 10, 5});
	Fill(9, 4);
	CHECK(Listed(Saves) == FRows{10, 5, 11, 6});
	Fill(10, 9);
	CHECK(Listed(Saves) == FRows{11, 10, 12, 11});
	for (const char* Name : {"Game09.save", "Game10.save", "Game11.save", "Classic05.save", "Classic10.save"}) { CHECK(std::filesystem::exists(Scratch.Path / Name)); }
	// A file that is no whole game is shown as well.
	REQUIRE_FALSE(ReplaceWholeFile(Scratch.Path / "Game40.save", std::vector<uint8>(100)));
	CHECK(Listed(FGameSaves(Scratch.Path)) == FRows{40, 10, 41, 11});
	Fill(99, 99);
	CHECK(Listed(Saves) == FRows{100, 100, 100, 100});

	// The last of them are read again, and go with the backups.
	FGameSaves Again(Scratch.Path);
	CHECK(Again.Last() == 99);
	REQUIRE(Again.At(99) != nullptr);
	CheckPlayed(*Again.At(99));
	REQUIRE(Again.Classic().At(99) != nullptr);
	const FSaveDate Made{2026, 12, 31, 7, 1, 0};
	REQUIRE(Again.BackUp(Made));
	REQUIRE_FALSE(Again.Delete(99));
	CHECK(Listed(Again) == FRows{40, 100, 41, 100});
	REQUIRE_FALSE(Again.GoBackTo(Made, {2026, 12, 31, 7, 2, 0}));
	CHECK(Again.At(99) != nullptr);
	CHECK(Again.At(10) != nullptr);
}

TEST_CASE("A quick save lies apart from the places, and goes with the backups", "[Games]")
{
	using namespace Simulation;
	const FScratchFolder Scratch("QuickSave");
	FGameSaves Saves(Scratch.Path);
	CHECK(Saves.Quick().Game == nullptr);
	CHECK(Saves.Classic().Quick().Game == nullptr);
	const auto Game = Played();
	REQUIRE_FALSE(Saves.Save(3, *Game, {2026, 12, 24, 9, 0, 0}));
	REQUIRE_FALSE(Saves.SaveQuick(*Game, true, {2026, 12, 24, 10, 0, 0}));
	const FGameSaves::FQuick Quick = FGameSaves(Scratch.Path).Quick();
	REQUIRE(Quick.Game != nullptr);
	CheckPlayed(*Quick.Game);
	CHECK(Quick.bInBook);
	CHECK(Quick.Game->Saved.Hour == 10);
	CHECK(Quick.Game->TimesSaved == 1);
	CHECK(FGameSaves(Scratch.Path).Last() == 3);
	CHECK(Saves.At(3)->Saved.Hour == 9);
	// Whichever was saved last is the first to go on with, also when they are read anew.
	using enum ESavedAs;
	using FOrder = std::vector<ESavedAs>;
	const auto Order = [](const FGameSaves& Of)
	{
		FOrder Found;
		for (const TSavedGame<FGameSave>& Each : Of.Latest()) { Found.push_back(Each.As); }
		return Found;
	};
	CHECK(Order(Saves) == FOrder{AtOnce, InPlace});
	CHECK(Order(FGameSaves(Scratch.Path)) == FOrder{AtOnce, InPlace});
	REQUIRE_FALSE(Saves.Save(3, *Game, {2026, 12, 24, 10, 30, 0}));
	CHECK(Order(Saves) == FOrder{InPlace, AtOnce});
	CHECK(Order(FGameSaves(Scratch.Path)) == FOrder{InPlace, AtOnce});

	FClassicSave Classic;
	Classic.Steps = 77;
	REQUIRE_FALSE(Saves.Classic().SaveQuick(Classic, 0, {2026, 12, 24, 10, 1, 0}));
	CHECK(Saves.Classic().Quick().Book == 0);
	CHECK_FALSE(Saves.Classic().HasAny());
	REQUIRE(Saves.BackUp({2026, 12, 24, 11, 0, 0}));
	REQUIRE_FALSE(Saves.Classic().SaveQuick(Classic, std::nullopt, {2026, 12, 24, 12, 0, 0}));
	CHECK_FALSE(Saves.Classic().Quick().Book);
	REQUIRE(Saves.Classic().Quick().Game != nullptr);
	CHECK(Saves.Classic().Quick().Game->Steps == 77);
	REQUIRE_FALSE(Saves.SaveQuick(*Game, false, {2026, 12, 24, 12, 0, 0}));
	REQUIRE_FALSE(Saves.SaveOnItsOwn(*Game, true, {2026, 12, 24, 12, 1, 0}, true));
	REQUIRE_FALSE(Saves.Classic().SaveOnItsOwn(Classic, 0, {2026, 12, 24, 12, 1, 0}, true));
	CHECK(Order(Saves) == FOrder{OnItsOwn, AtOnce, InPlace});
	REQUIRE_FALSE(Saves.GoBackTo({2026, 12, 24, 11, 0, 0}, {2026, 12, 24, 13, 0, 0}));
	CHECK(Saves.Quick().bInBook);
	CHECK(Order(Saves) == FOrder{InPlace, AtOnce});
	CHECK(Saves.Classic().Quick().Book == 0);
	CHECK(Saves.Classic().Latest().size() == 1);

	REQUIRE_FALSE(ReplaceWholeFile(Scratch.Path / "Quick.save", std::vector<uint8>(100)));
	CHECK(FGameSaves(Scratch.Path).Quick().Game == nullptr);
	REQUIRE_FALSE(ReplaceWholeFile(Scratch.Path / "Quick.save", std::vector<uint8>()));
	CHECK(FGameSaves(Scratch.Path).Quick().Game == nullptr);
}

TEST_CASE("Five games are saved on their own, the oldest giving way; without a battle won the last one does", "[Games]")
{
	using namespace Simulation;
	const FScratchFolder Scratch("AutoSaves");
	const auto At = [](int32 Minute) { return FSaveDate{2026, 12, 26, 1, Minute, 0}; };
	using FMinutes = std::vector<int32>;
	const auto Minutes = [](const auto& Saves)
	{
		FMinutes Found;
		for (const auto& Each : Saves.Latest()) { Found.push_back(Each.Game->Saved.Minute); }
		return Found;
	};
	FClassicSave Game;
	{
		FClassicSaves Saves(Scratch.Path);
		CHECK(Saves.Latest().empty());
		for (const auto& [Minute, bWon] : {std::pair{1, false}, {2, false}, {3, false}}) { REQUIRE_FALSE(Saves.SaveOnItsOwn(Game, 0, At(Minute), bWon)); }
		CHECK(Minutes(Saves) == FMinutes{3});
		REQUIRE_FALSE(Saves.SaveOnItsOwn(Game, 0, At(4), true));
		REQUIRE_FALSE(Saves.SaveOnItsOwn(Game, 0, At(5), false));
		CHECK(Minutes(Saves) == FMinutes{5, 3});
		// Several in one second stay in the order they were saved in.
		for (const int32 Minute : {6, 7, 7}) { REQUIRE_FALSE(Saves.SaveOnItsOwn(Game, 0, At(Minute), true)); }
		CHECK(Minutes(Saves) == FMinutes{7, 7, 6, 5, 3});
		CHECK(Saves.Latest()[0].Number == 4);
		REQUIRE_FALSE(Saves.SaveOnItsOwn(Game, 2, At(9), true));
		CHECK(Minutes(Saves) == FMinutes{9, 7, 7, 6, 5});
		CHECK(Saves.Aside(Saves.Latest()[0].Number).Book == 2);
		// With them the one saved at once, and the last of those in the places.
		REQUIRE_FALSE(Saves.SaveQuick(Game, std::nullopt, At(8)));
		REQUIRE_FALSE(Saves.Save(1, Game, At(2)));
		REQUIRE_FALSE(Saves.Save(3, Game, At(10)));
		CHECK(Minutes(Saves) == FMinutes{10, 9, 8, 7, 7, 6, 5});
		CHECK(Saves.Latest()[0].As == ESavedAs::InPlace);
		CHECK(Saves.Latest()[0].Number == 3);
	}
	// Another play leaves the last one of the play before it as it is, whatever was won; and so does a game that is taken up.
	FClassicSaves Again(Scratch.Path);
	CHECK(Minutes(Again) == FMinutes{10, 9, 8, 7, 7, 6, 5});
	REQUIRE_FALSE(Again.SaveOnItsOwn(Game, 0, At(11), false));
	CHECK(Minutes(Again) == FMinutes{11, 10, 9, 8, 7, 7, 6});
	Again.LastStays();
	REQUIRE_FALSE(Again.SaveOnItsOwn(Game, 0, At(12), false));
	CHECK(Minutes(Again) == FMinutes{12, 11, 10, 9, 8, 7, 7});
	// Refined's are others.
	CHECK(FGameSaves(Scratch.Path).Latest().empty());
	REQUIRE_FALSE(ReplaceWholeFile(Scratch.Path / "ClassicAuto1.save", std::vector<uint8>(100)));
	CHECK(FClassicSaves(Scratch.Path).Latest().size() == 6);
}

TEST_CASE("A copy goes to another device as a zip file, and so does a folder of saved games", "[Games]")
{
	using namespace Simulation;
	const FScratchFolder Scratch("PackedGames"), Other("PackedGamesOther");
	constexpr FSaveDate Made{2026, 12, 24, 9, 5, 7}, Now{2026, 12, 25, 8, 0, 0};
	FGameSaves Saves(Scratch.Path), Here(Other.Path);
	const auto Game = Played();
	FClassicSave Classic;
	Classic.Steps = 77;
	REQUIRE_FALSE(Saves.Save(3, *Game, {2026, 12, 18, 9, 30, 5}));
	REQUIRE_FALSE(Saves.Classic().Save(2, Classic, {2026, 12, 18, 9, 40, 0}));
	REQUIRE_FALSE(Saves.SaveQuick(*Game, true, {2026, 12, 24, 10, 0, 0}));
	REQUIRE_FALSE(Saves.Classic().SaveQuick(Classic, 0, {2026, 12, 24, 10, 1, 0}));
	REQUIRE(Saves.BackUp(Made));
	const FPackedGames Packed = Saves.Pack(Made);
	REQUIRE(Packed.Made == EBackedUp::Done);
	CHECK(Here.Unpack(MakeHeldSource(Packed.Bytes), Now).Value() == 1);
	CHECK(Here.Backups() == std::vector{Made});
	REQUIRE_FALSE(Here.GoBackTo(Made, Now));
	REQUIRE(Here.At(3) != nullptr);
	CheckPlayed(*Here.At(3));
	REQUIRE(Here.Classic().At(2) != nullptr);
	CHECK(Here.Classic().At(2)->Steps == 77);
	CHECK(Here.Quick().bInBook);

	// The folder of saved games of a computer, with the copies in it: what stands there is a copy as of now. One with a game that cannot be
	// read is none, nor is a folder without games.
	const std::vector<uint8> Save = Game->Write();
	const std::vector<FZippedFile> Folder{{"SaveGames/Game01.save", Save}, {"SaveGames/Options.dat", {1, 2}}, {"SaveGames/Backups/2026-12-20 10-00-00/Game02.save", Save},
		{"SaveGames/Backups/2026-12-21 10-00-00/Game02.save", {1, 2, 3}}, {"SaveGames/Backups/2026-12-22 10-00-00/Options.dat", {1}}, {"Other/Notes.txt", {1}}};
	constexpr FSaveDate Later{2026, 12, 25, 9, 0, 0};
	CHECK(Here.Unpack(MakeHeldSource(WriteZip(Folder)), Later).Value() == 2);
	CHECK(Here.Backups() == std::vector{Later, Made, FSaveDate{2026, 12, 20, 10, 0, 0}});
	CHECK(Here.Unpack(MakeHeldSource(WriteZip({})), Later).Value() == 0);
	CHECK_FALSE(Here.Unpack(MakeHeldSource({1, 2, 3}), Later));
}

TEST_CASE("A copy of all the games is made and gone back to, and what is there now is copied first", "[Games]")
{
	const FScratchFolder Scratch("GameBackups");
	const std::filesystem::path Copies = Scratch.Path / "Backups";
	FGameSaves Saves(Scratch.Path);
	constexpr FSaveDate First{2026, 12, 24, 9, 5, 7}, Second{2026, 12, 24, 18, 40, 0}, Third{2027, 1, 2, 3, 4, 5};
	// Options alone are no saved games.
	FGameOptions Options;
	Options.Music = 3;
	REQUIRE_FALSE(Saves.KeepOptions(Options));
	CHECK(Saves.BackUp(First).Value() == EBackedUp::Nothing);
	CHECK(Saves.Backups().empty());

	const auto Game = Played();
	REQUIRE_FALSE(Saves.Save(3, *Game, {2026, 12, 18, 9, 30, 5}));
	Simulation::FClassicSave Classic;
	Classic.Steps = 77;
	REQUIRE_FALSE(Saves.Classic().Save(2, Classic, {2026, 12, 18, 9, 40, 0}));
	REQUIRE_FALSE(Saves.KeepRecord({true, {false, false}}));
	FTrophyRecord Trophies;
	(void)Trophies.Earn(FTrophySet().set(4).set(6), {2026, 12, 18, 9, 30, 0});
	REQUIRE_FALSE(Saves.KeepTrophies(Trophies));
	FTrophyRecord OfClassic;
	(void)OfClassic.Earn(FTrophySet().set(4).set(30), {2026, 12, 17, 9, 30, 0});
	REQUIRE_FALSE(Saves.KeepTrophies(OfClassic, EArchiveSet::Classic));
	REQUIRE(Saves.BackUp(First).Value() == EBackedUp::Done);
	CHECK(std::filesystem::exists(Copies / "2026-12-24 09-05-07" / "Game04.save"));
	CHECK(std::filesystem::exists(Copies / "2026-12-24 09-05-07" / "Classic03.save"));
	CHECK(std::filesystem::exists(Copies / "2026-12-24 09-05-07" / "Options.dat"));

	// Played on: another game besides, the first one changed, the Classic one gone on with, another trophy.
	Game->Frames = 1234567;
	REQUIRE_FALSE(Saves.Save(3, *Game, {2026, 12, 20, 9, 30, 5}));
	REQUIRE_FALSE(Saves.Save(8, *Game, {2026, 12, 21, 9, 30, 5}));
	Classic.Steps = 99;
	REQUIRE_FALSE(Saves.Classic().Save(2, Classic, {2026, 12, 21, 9, 40, 0}));
	REQUIRE_FALSE(Saves.KeepRecord({false, {true, false}}));
	FTrophyRecord Later;
	(void)Later.Earn(FTrophySet().set(4).set(9), {2026, 12, 21, 9, 30, 0});
	REQUIRE_FALSE(Saves.KeepTrophies(Later));
	REQUIRE_FALSE(Saves.KeepTrophies({}, EArchiveSet::Classic));
	CHECK(Saves.EarnTrophies(FTrophySet().set(4).set(12), EArchiveSet::Classic) == std::vector<int32>{4, 12});
	CHECK(Saves.EarnTrophies(FTrophySet().set(4), EArchiveSet::Classic).empty());
	Options.Music = 9;
	REQUIRE_FALSE(Saves.KeepOptions(Options));

	// What is no copy by its name is none.
	std::filesystem::create_directories(Copies / "Mine");
	std::filesystem::create_directories(Copies / "2026-12-24 09-05-07 (2)");
	CHECK(Saves.Backups() == std::vector{First});
	CHECK(Saves.GoBackTo(Third, Second));
	CHECK(Saves.Backups() == std::vector{First});
	CHECK(Saves.At(8) != nullptr);
	REQUIRE_FALSE(Saves.GoBackTo(First, Second));
	CHECK(Saves.Backups() == std::vector{Second, First});

	// The games are as they were, here and in their files; what has been done and earned is all there, the earlier of each; the
	// options stay.
	const FGameSaves Again(Scratch.Path);
	for (const FGameSaves* Now : {static_cast<const FGameSaves*>(&Saves), &Again})
	{
		REQUIRE(Now->At(3) != nullptr);
		CheckPlayed(*Now->At(3));
		CHECK(Now->At(8) == nullptr);
		CHECK(Now->Last() == 3);
		REQUIRE(Now->Classic().At(2) != nullptr);
		CHECK(Now->Classic().At(2)->Steps == 77);
		CHECK(Now->Record() == FGamesRecord{true, {true, false}});
		CHECK(Now->Trophies().Count() == 3);
		CHECK(Now->Trophies().When(4)->Day == 18);
		CHECK(Now->Trophies().When(9)->Day == 21);
		// Each mode's are its own.
		CHECK(Now->Trophies(EArchiveSet::Classic).Count() == 3);
		CHECK(Now->Trophies(EArchiveSet::Classic).When(4)->Day == 17);
		CHECK(Now->Trophies(EArchiveSet::Classic).When(12));
		CHECK(Now->Options().Music == 9);
	}

	// And what was there before is a copy of its own.
	REQUIRE_FALSE(Saves.GoBackTo(Second, Third));
	CHECK(Saves.Backups() == std::vector{Third, Second, First});
	REQUIRE(Saves.At(8) != nullptr);
	CHECK(Saves.At(8)->Frames == 1234567);
	CHECK(Saves.Last() == 8);
}

TEST_CASE("What was done in any of the games is kept beside them", "[Games]")
{
	const FScratchFolder Scratch("GamesRecord");
	const std::filesystem::path Folder = Scratch.Path / "Refined";
	{
		FGameSaves Saves(Folder);
		CHECK(Saves.Record() == FGamesRecord{});
		REQUIRE_FALSE(Saves.KeepRecord({false, {true, false}}));
		CHECK_FALSE(Saves.HasCleared());
	}
	{
		FGameSaves Saves(Folder);
		CHECK(Saves.Record() == FGamesRecord{false, {true, false}});
		REQUIRE_FALSE(Saves.KeepRecord({true, {true, true}}));
	}
	CHECK(FGameSaves(Folder).HasCleared());
	// One that is no record tells nothing.
	REQUIRE_FALSE(ReplaceWholeFile(Folder / "Record.dat", std::vector<uint8>(11)));
	CHECK(FGameSaves(Folder).Record() == FGamesRecord{});
}

TEST_CASE("The last battles are in the right order with each sent to their own", "[Simulation][LastBattles]")
{
	FLastBattles Battles;
	CHECK_FALSE(Battles.InRightOrder());
	Battles.Sent = {PlayerCharacter::Cornelius, PlayerCharacter::Oswald, PlayerCharacter::Mercedes, PlayerCharacter::Velvet, -1};
	CHECK_FALSE(Battles.InRightOrder());
	CHECK(Battles.HasSent(PlayerCharacter::Velvet));
	CHECK_FALSE(Battles.HasSent(PlayerCharacter::Gwendolyn));
	Battles.Sent[4] = PlayerCharacter::Gwendolyn;
	CHECK(Battles.InRightOrder());
	Battles.Battle = 5;
	Battles.Empty();
	CHECK(Battles.Battle == 0);
	CHECK_FALSE(Battles.HasSent(PlayerCharacter::Velvet));
}

TEST_CASE("The clock tells a date", "[Games]")
{
	const FSaveDate Now = FGameSaves::Now();
	CHECK(2025 < Now.Year);
	CHECK((1 <= Now.Month && Now.Month <= 12));
	CHECK((1 <= Now.Day && Now.Day <= 31));
}

TEST_CASE("The Classic mode's games are kept in places of their own", "[Games][ClassicGame]")
{
	using namespace Simulation;
	const FScratchFolder Scratch("ClassicSaves");
	{
		FGameSaves Saves(Scratch.Path);
		FClassicSaves& Kept = Saves.Classic();
		CHECK_FALSE(Kept.HasAny());
		CHECK(Kept.Last() == 0);
		FClassicSave Game;
		Game.BooksTold = 2;
		Game.Steps = 123456;
		Game.Flags.SetWord(ClassicWord::Difficulty, 2);
		Game.Flags.SetBit(ClassicBit::Asked, true);
		REQUIRE_FALSE(Kept.Save(4, Game, {2026, 12, 19, 18, 5, 0}));
		CHECK(Kept.Last() == 4);
		CHECK_FALSE(Kept.HasEnded());
		Game.Flags.SetBit(ClassicBit::Ended, true);
		REQUIRE_FALSE(Kept.Save(1, Game, {2026, 12, 19, 18, 6, 0}));
		CHECK(Kept.HasEnded());
		// The Refined ones have none of it.
		CHECK(Saves.At(1) == nullptr);
		CHECK(Saves.At(4) == nullptr);
	}
	FGameSaves Saves(Scratch.Path);
	FClassicSaves& Kept = Saves.Classic();
	REQUIRE(Kept.At(4) != nullptr);
	CHECK(Kept.At(4)->BooksTold == 2);
	CHECK(Kept.At(4)->Steps == 123456);
	CHECK(Kept.At(4)->Saved.Day == 19);
	CHECK(Kept.At(4)->Flags.Word(ClassicWord::Difficulty) == 2);
	CHECK(Kept.At(4)->Flags.Bit(ClassicBit::Asked));
	CHECK(Kept.At(0) == nullptr);
	CHECK_FALSE(Kept.IsBroken(0));
	CHECK(Kept.HasEnded());
	// The list opens on the one saved last.
	CHECK(Kept.Last() == 1);

	REQUIRE_FALSE(ReplaceWholeFile(Scratch.Path / "Classic05.save", std::vector<uint8>{1, 2, 3}));
	FGameSaves Again(Scratch.Path);
	CHECK(Again.Classic().At(4) == nullptr);
	CHECK(Again.Classic().IsBroken(4));
	CHECK(Again.Classic().HasAny());
}

TEST_CASE("A new Classic game begins with its settings as the game's own", "[Games][ClassicGame]")
{
	using namespace Simulation;
	const FClassicFlags Flags;
	CHECK(Flags.Word(ClassicWord::Difficulty) == 1);
	CHECK(Flags.Word(ClassicWord::Timer) == 1);
	CHECK(Flags.Word(ClassicWord::EnglishVoices) == 1);
	CHECK(Flags.Word(ClassicWord::StatsButton) == 6);
	int32 Specials = 0;
	for (int32 Each = 0; Each < ClassicWord::Specials; ++Each) { Specials += Flags.Word(ClassicWord::FirstSpecial + Each); }
	CHECK(Specials == 10);
}

#include "Games/ProfileFolder.h"

#include "Foundation/WholeFiles.h"
#include "Support/TitleWalk.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** A file of one byte. */
	void Put(const std::filesystem::path& File, uint8 What) { REQUIRE_FALSE(ReplaceWholeFile(File, std::vector<uint8>{What})); }

	/** What a file holds that was put so; -1 where there is none. */
	int32 In(const std::filesystem::path& File)
	{
		const auto Bytes = ReadWholeFile(File);
		REQUIRE(Bytes);
		return Bytes->has_value() ? int32{(*Bytes)->front()} : -1;
	}

	/** What a folder holds, by its names in their order. */
	std::vector<std::string> NamesIn(const std::filesystem::path& Folder)
	{
		std::vector<std::string> Names;
		for (const auto& Each : std::filesystem::directory_iterator(Folder)) { Names.push_back(Each.path().filename().string()); }
		std::ranges::sort(Names);
		return Names;
	}

	/** A program's folder, and a user's of programs' files, with the place in it that the port had first and that it has now. */
	struct FProfilePlaces
	{
		explicit FProfilePlaces(const std::string& Name) : Folder("Profile" + Name) { std::filesystem::create_directories(Beside); }
		const FSavesFolder Folder;
		const std::filesystem::path Beside = Folder.Path / "Program", Programs = Folder.Path / "Programs", Before = Programs / "Psypher",
			Shared = Programs / "Romasters" / "Psypher";
	};
}

TEST_CASE("A folder named Portable beside the program holds the player's files, with what they had before", "[Games]")
{
	const FSavesFolder Folder("Portable");
	const std::filesystem::path Beside = Folder.Path / "Psypher", Usual = Folder.Path / "Saved", Own = Beside / PortableName;
	Put(Usual / "SaveGames" / "Game01.save", 1);
	Put(Usual / "SaveGames" / "Backups" / "Then" / "Game01.save", 2);
	Put(Usual / "Program.txt", 3);
	Put(Usual / "Config" / "WindowsClient" / "Window.ini", 6);
	Put(Usual / "Logs" / "Game.log", 4);
	std::filesystem::create_directories(Beside);
	CHECK(ProfileFolder(Beside, Usual) == Usual);

	std::filesystem::create_directories(Own);
	// A copy that was broken off before counts for nothing.
	Put(Own / "SaveGames.coming" / "Game02.save", 9);
	REQUIRE(ProfileFolder(Beside, Usual) == Own);
	CHECK(In(Own / "SaveGames" / "Game01.save") == 1);
	CHECK(In(Own / "SaveGames" / "Backups" / "Then" / "Game01.save") == 2);
	CHECK(In(Own / "SaveGames" / "Game02.save") == -1);
	CHECK(In(Own / "Program.txt") == 3);
	CHECK(In(Own / "Config" / "WindowsClient" / "Window.ini") == 6);
	CHECK(NamesIn(Own) == std::vector<std::string>{"Config", "Program.txt", "SaveGames"});
	CHECK(In(Usual / "SaveGames" / "Game01.save") == 1);

	// From then on it is its own.
	Put(Usual / "SaveGames" / "Game01.save", 5);
	REQUIRE(ProfileFolder(Beside, Usual) == Own);
	CHECK(In(Own / "SaveGames" / "Game01.save") == 1);
}

TEST_CASE("Nothing comes into Portable where not all of it can, and it is tried anew", "[Games]")
{
	const FProfilePlaces Places("PortableFailed");
	const std::filesystem::path Usual = Places.Shared / "Saved", Portable = Places.Beside / PortableName, Own = Portable / "Saved";
	Put(Usual / "SaveGames" / "Game01.save", 1);
	Put(Usual / "Program.txt", 2);
	// The player's own is never taken for a copy.
	Put(Own / "Config" / "Window.ini", 3);
	Put(Usual / "Config" / "Window.ini", 4);
	// It is in the way of the saved games.
	Put(Own / "SaveGames", 9);

	const FProfile Failed = FindProfile(Places.Beside, Places.Programs, "Saved");
	CHECK(Failed.Folder == Usual);
	CHECK(Failed.Moved.empty());
	CHECK(Failed.Unmoved.find("cannot be copied to") != std::string::npos);
	CHECK(NamesIn(Own) == std::vector<std::string>{"Config", "SaveGames"});
	CHECK(In(Usual / "SaveGames" / "Game01.save") == 1);

	std::filesystem::remove(Own / "SaveGames");
	Put(Usual / "Program.txt", 5);
	const FProfile Copied = FindProfile(Places.Beside, Places.Programs, "Saved");
	CHECK(Copied.Folder == Own);
	CHECK(Copied.Unmoved.empty());
	CHECK(In(Own / "SaveGames" / "Game01.save") == 1);
	CHECK(In(Own / "Program.txt") == 5);
	CHECK(In(Own / "Config" / "Window.ini") == 3);
	CHECK(NamesIn(Own) == std::vector<std::string>{"Config", "Program.txt", "SaveGames"});
}

TEST_CASE("Settings that came into Portable before the program was broken off do not count", "[Games]")
{
	const FSavesFolder Folder("PortableBroken");
	const std::filesystem::path Usual = Folder.Path / "Usual", Own = Folder.Path / PortableName;
	Put(Usual / "SaveGames" / "Game01.save", 1);
	Put(Usual / "Program.txt", 2);
	Put(Own / "Program.txt", 8);
	Put(Own / "Program.txt.coming", 8);
	Put(Own / "SaveGames.coming" / "Game01.save", 8);
	REQUIRE(ProfileFolder(Folder.Path, Usual) == Own);
	CHECK(In(Own / "SaveGames" / "Game01.save") == 1);
	CHECK(In(Own / "Program.txt") == 2);
	CHECK(NamesIn(Own) == std::vector<std::string>{"Program.txt", "SaveGames"});
}

TEST_CASE("A new player's Portable folder begins empty", "[Games]")
{
	const FSavesFolder Folder("PortableNew");
	std::filesystem::create_directories(Folder.Path / PortableName);
	CHECK(ProfileFolder(Folder.Path, Folder.Path / "Saved") == Folder.Path / PortableName);
	CHECK(std::filesystem::is_directory(Folder.Path / PortableName / "SaveGames"));
	CHECK_FALSE(std::filesystem::exists(Folder.Path / "Saved"));
}

TEST_CASE("The files of an earlier version move whole into the folder the ports share, once", "[Games]")
{
	const FProfilePlaces Places("Moved");
	REQUIRE(FindProfile(Places.Beside, Places.Programs, "Saved").Folder == Places.Shared / "Saved");
	CHECK_FALSE(std::filesystem::exists(Places.Programs));
	Put(Places.Before / "Saved" / "SaveGames" / "Backups" / "Then" / "Game01.save", 1);
	Put(Places.Before / "Saved" / "Logs" / "Psypher.log", 2);
	Put(Places.Before / "Saved" / "Program.txt", 3);

	const FProfile Found = FindProfile(Places.Beside, Places.Programs, "Saved");
	CHECK(Found.Folder == Places.Shared / "Saved");
	CHECK(Found.Moved.find("moved from") != std::string::npos);
	CHECK(Found.Unmoved.empty());
	CHECK(In(Places.Shared / "Saved" / "SaveGames" / "Backups" / "Then" / "Game01.save") == 1);
	CHECK(In(Places.Shared / "Saved" / "Logs" / "Psypher.log") == 2);
	CHECK(In(Places.Shared / "Saved" / "Program.txt") == 3);
	CHECK_FALSE(std::filesystem::exists(Places.Before));

	// An earlier version played once more begins a folder of its own: that in use stays as it is.
	Put(Places.Before / "Saved" / "SaveGames" / "Game01.save", 4);
	const FProfile Again = FindProfile(Places.Beside, Places.Programs, "Saved");
	CHECK(Again.Folder == Places.Shared / "Saved");
	CHECK(Again.Moved.empty());
	CHECK(In(Places.Shared / "Saved" / "SaveGames" / "Game01.save") == -1);
	CHECK(In(Places.Before / "Saved" / "SaveGames" / "Game01.save") == 4);
}

TEST_CASE("Files that move join those that are there without saved games, and replace none", "[Games]")
{
	const FProfilePlaces Places("Joined");
	// A Mac has nothing between the port's folder and its files.
	Put(Places.Before / "SaveGames" / "Game01.save", 1);
	Put(Places.Before / "Logs" / "Now.log", 2);
	Put(Places.Before / "Logs" / "Older.log", 3);
	Put(Places.Shared / "Logs" / "Now.log", 4);

	CHECK(FindProfile(Places.Beside, Places.Programs).Folder == Places.Shared);
	CHECK(In(Places.Shared / "SaveGames" / "Game01.save") == 1);
	CHECK(In(Places.Shared / "Logs" / "Now.log") == 4);
	CHECK(In(Places.Shared / "Logs" / "Older.log") == 3);
	CHECK(In(Places.Before / "Logs" / "Now.log") == 2);
	CHECK_FALSE(std::filesystem::exists(Places.Before / "SaveGames"));
}

TEST_CASE("The folder a launcher keeps for the game goes before Portable and the usual place, which stay as they are", "[Games]")
{
	const FProfilePlaces Places("Launchers");
	const std::filesystem::path Launchers = Places.Beside / "recompdata";
	Put(Places.Before / "SaveGames" / "Game01.save", 1);
	std::filesystem::create_directories(Places.Beside / PortableName);
	const FProfile Found = FindProfile(Places.Beside, Places.Programs, "Saved", Launchers);
	CHECK(Found.Folder == Launchers / "Saved");
	CHECK(Found.Moved.empty());
	CHECK(Found.Unmoved.empty());
	CHECK(FindProfile(Places.Beside, Places.Programs, "", Launchers).Folder == Launchers);
	CHECK(In(Places.Before / "SaveGames" / "Game01.save") == 1);
	CHECK(NamesIn(Places.Beside / PortableName).empty());
}

TEST_CASE("Files that cannot move stay whole and in use where they are", "[Games]")
{
	const FProfilePlaces Places("Unmoved");
	Put(Places.Before / "SaveGames" / "Game01.save", 1);
	Put(Places.Shared.parent_path(), 9);
	const FProfile Found = FindProfile(Places.Beside, Places.Programs);
	CHECK(Found.Folder == Places.Before);
	CHECK(Found.Moved.empty());
	CHECK(Found.Unmoved.find("stay in") != std::string::npos);
	CHECK(In(Places.Before / "SaveGames" / "Game01.save") == 1);
	CHECK(In(Places.Shared.parent_path()) == 9);
}

#if defined(_WIN32)
TEST_CASE("Files an earlier version still has open are left to it, and move at the next start", "[Games]")
{
	const FProfilePlaces Places("Held");
	Put(Places.Before / "Aside" / "Thing.txt", 1);
	Put(Places.Before / "SaveGames" / "Game01.save", 2);
	Put(Places.Shared / "Logs" / "Now.log", 3);
	{
		const std::ifstream Held(Places.Before / "SaveGames" / "Game01.save");
		REQUIRE(Held);
		// What had gone before it came to that one is put back.
		CHECK(FindProfile(Places.Beside, Places.Programs).Folder == Places.Before);
		CHECK(In(Places.Before / "Aside" / "Thing.txt") == 1);
		CHECK_FALSE(std::filesystem::exists(Places.Shared / "Aside"));
	}
	CHECK(FindProfile(Places.Beside, Places.Programs).Folder == Places.Shared);
	CHECK(In(Places.Shared / "Aside" / "Thing.txt") == 1);
	CHECK(In(Places.Shared / "SaveGames" / "Game01.save") == 2);
}

TEST_CASE("Saved games that cannot be read leave nothing in Portable", "[Games]")
{
	const FSavesFolder Folder("PortableHeld");
	const std::filesystem::path Usual = Folder.Path / "Usual", Own = Folder.Path / PortableName;
	Put(Usual / "SaveGames" / "Game01.save", 1);
	Put(Usual / "SaveGames" / "Game02.save", 2);
	Put(Usual / "Program.txt", 3);
	std::filesystem::create_directories(Own);
	std::FILE* const Held = _wfsopen((Usual / "SaveGames" / "Game02.save").c_str(), L"rb", _SH_DENYRW);
	REQUIRE(Held != nullptr);
	CHECK(ProfileFolder(Folder.Path, Usual) == Usual);
	CHECK(NamesIn(Own).empty());
	std::fclose(Held);
	CHECK(ProfileFolder(Folder.Path, Usual) == Own);
	CHECK(In(Own / "SaveGames" / "Game02.save") == 2);
}
#endif

TEST_CASE("A Portable folder takes an earlier version's saved games from where they are, and leaves them there", "[Games]")
{
	const FProfilePlaces Places("PortableBefore");
	Put(Places.Before / "Saved" / "SaveGames" / "Game01.save", 1);
	std::filesystem::create_directories(Places.Beside / PortableName);
	CHECK(FindProfile(Places.Beside, Places.Programs, "Saved").Folder == Places.Beside / PortableName / "Saved");
	CHECK(In(Places.Beside / PortableName / "Saved" / "SaveGames" / "Game01.save") == 1);
	CHECK(In(Places.Before / "Saved" / "SaveGames" / "Game01.save") == 1);
	CHECK_FALSE(std::filesystem::exists(Places.Shared));
}

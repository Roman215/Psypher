#include "App/PickedFiles.h"
#include "App/ProgramLog.h"

#include <SDL3/SDL_log.h>
#include <catch_amalgamated.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace Psypher;
using namespace Psypher::Sdl;

namespace
{
	struct FScratchFolder
	{
		explicit FScratchFolder(const char* Name) : Path(std::filesystem::temp_directory_path() / Name)
		{
			std::filesystem::remove_all(Path);
			std::filesystem::create_directories(Path);
		}
		~FScratchFolder() { std::filesystem::remove_all(Path); }
		std::filesystem::path Path;
	};

	std::string TextIn(const std::filesystem::path& File)
	{
		std::ifstream Lines(File);
		return {std::istreambuf_iterator<char>(Lines), std::istreambuf_iterator<char>()};
	}
}

TEST_CASE("The files that were picked open the next time too, until they are gone", "[Sdl]")
{
	const FScratchFolder Folder("PsypherTests-PickedFiles");
	const std::filesystem::path List = Folder.Path / "PickedFiles.txt", One = Folder.Path / "One.pkg", Two = Folder.Path / "Two.pkg", Other = Folder.Path / "Moved" / "Two.pkg";
	std::ofstream(One) << "one";
	std::ofstream(Two) << "two";
	{
		FPickedFiles Picked(List);
		CHECK(Picked.Open().empty());
		Picked.Add({One.string(), Two.string()});
	}
	FPickedFiles Again(List);
	REQUIRE(Again.Open().size() == 2);
	const FGivenFile First = Again.Open()[0];
	CHECK(First.Name == "One.pkg");
	REQUIRE(First.Bytes != nullptr);
	CHECK(First.Bytes->Size() == 3);
	const auto Bytes = ReadBytes(*First.Bytes, 1, 2);
	REQUIRE(Bytes);
	CHECK(std::string(Bytes->begin(), Bytes->end()) == "ne");
	CHECK_FALSE(ReadBytes(*First.Bytes, 2, 2));
	CHECK(Again.Gone().empty());

	// Moved, it is told of until it has been picked anew, in the place of the one before.
	std::filesystem::create_directories(Other.parent_path());
	std::filesystem::rename(Two, Other);
	CHECK(Again.Gone() == std::vector<std::string>{"Two.pkg"});
	CHECK(Again.Open()[1].Bytes == nullptr);
	Again.Add({Other.string()});
	CHECK(Again.Open().size() == 2);
	CHECK(Again.Gone().empty());

	std::filesystem::remove(Other);
	Again.ForgetGone();
	CHECK(Again.Gone().empty());
	CHECK(FPickedFiles(List).Open().size() == 1);
}

TEST_CASE("The log of the run before stays beside this one's", "[Sdl]")
{
	const FScratchFolder Folder("PsypherTests-ProgramLog");
	const std::filesystem::path File = Folder.Path / "Logs" / "Run.log";
	for (const char* const Run : {"first", "second", "third"})
	{
		const FProgramLog Log(File);
		CHECK(Log.Before() == Folder.Path / "Logs" / "Run-Before.log");
		SDL_Log("%s", Run);
	}
	CHECK(TextIn(File).find("third") != std::string::npos);
	CHECK(TextIn(File).find("second") == std::string::npos);
	CHECK(TextIn(Folder.Path / "Logs" / "Run-Before.log").find("second") != std::string::npos);
}

#include "Formats/BookScript.h"

#include "Games/GameFiles.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace Psypher;
using namespace std::string_view_literals;

namespace
{
	std::vector<uint8> Bytes(std::string_view Text)
	{
		return std::vector<uint8>(Text.begin(), Text.end());
	}

	FBookScript Read(std::string_view Text)
	{
		TResult<FBookScript> Script = ReadBookScript(Bytes(Text));
		REQUIRE(Script);
		return std::move(*Script);
	}

	using FArguments = std::vector<std::string>;

	void Lay(Tests::FOutcome& Out, const std::string& Text)
	{
		Out.U32(static_cast<uint32>(Text.size()));
		for (const char Letter : Text)
		{
			Out.U8(static_cast<uint8>(Letter));
		}
	}

	/** Every value the reader keeps, as the expected digests of the game's files were made: the command count, then
	 * each command's name and arguments, each a 32-bit length and its bytes. */
	void Lay(Tests::FOutcome& Out, const FBookScript& Script)
	{
		Out.U32(static_cast<uint32>(Script.Commands.size()));
		for (const FBookCommand& Command : Script.Commands)
		{
			Lay(Out, Command.Name);
			Out.U32(static_cast<uint32>(Command.Arguments.size()));
			for (const std::string& Argument : Command.Arguments)
			{
				Lay(Out, Argument);
			}
		}
	}
}

TEST_CASE("A book script's commands and their arguments read", "[Formats][BookScript]")
{
	const FBookScript Script = Read(
		"\xEF\xBB\xBF// A title\r\n"
		"@TITLE()\r\n"
		"@MONE_TEMPLATE(\r\n"
		"\tArchiveFrame00.mbs,\r\n"
		"\tPAPER_01B\t//a sheet, with notes\r\n"
		"\t)\r\n"
		"@FONT_SIZE_X(24)  // 32 dots a letter\r\n"
		"@PAGE_BEGIN\r\n"
		"@FRAME(0);@FRAMEPRIO(1)\r\n"
		"@TEXT(\r\n"
		"@c( 174, 57, 32 )\tLine (one)\r\n"
		"\r\n"
		"  Line two\r\n"
		")\t//------\r\n"
		"//@FRAME(1)\r\n"
		"@PAGE_BEGIN\r\n");

	REQUIRE(Script.Commands.size() == 8);
	CHECK(Script.Commands[0].Name == "TITLE");
	CHECK(Script.Commands[0].Arguments == FArguments{""});
	CHECK(Script.Commands[1].Name == "MONE_TEMPLATE");
	CHECK(Script.Commands[1].Arguments == FArguments{"ArchiveFrame00.mbs", "PAPER_01B"});
	CHECK(Script.Commands[2].Arguments == FArguments{"24"});
	CHECK(Script.Commands[3].Name == "PAGE_BEGIN");
	CHECK(Script.Commands[3].Arguments.empty());
	CHECK(Script.Commands[4].Name == "FRAME");
	CHECK(Script.Commands[5].Name == "FRAMEPRIO");
	CHECK(Script.Commands[6].Name == "TEXT");
	CHECK(Script.Commands[6].Arguments == FArguments{"@c( 174, 57, 32 )Line (one)\n\n  Line two\n"});
	CHECK(Script.Commands[7].Name == "PAGE_BEGIN");
	CHECK(Script.Pages == std::vector<std::size_t>{3, 7});
}

TEST_CASE("A book script's comments are read as the game reads them", "[Formats][BookScript]")
{
	// One slash is nothing; a comment runs to its line's end; a single slash inside a command's argument is kept.
	const FBookScript Slashes = Read("/@ONE(GUI/A.mbs)\n// @TWO\n@THREE\n");
	REQUIRE(Slashes.Commands.size() == 2);
	CHECK(Slashes.Commands[0].Name == "ONE");
	CHECK(Slashes.Commands[0].Arguments == FArguments{"GUI/A.mbs"});
	CHECK(Slashes.Commands[1].Name == "THREE");

	// After its arguments the rest of a command's line still adds arguments at a comma, names the command anew at a
	// parenthesis and reads arguments again, and after an @ names it by what the line holds since its last argument.
	const FBookScript Tail =
		Read("@FRAME(0) // left, right\n@FONT_SIZE_X(24) // dots (one, two)\n@FONT_NUM_X(18) //see@ALIGN\n");
	REQUIRE(Tail.Commands.size() == 3);
	CHECK(Tail.Commands[0].Arguments == FArguments{"0", "//left"});
	CHECK(Tail.Commands[1].Name == "//dots");
	CHECK(Tail.Commands[1].Arguments == FArguments{"24", "one", "two"});
	CHECK(Tail.Commands[2].Name == "//seeALIGN");
	CHECK(Tail.Commands[2].Arguments == FArguments{"18"});

	// A TEXT's first line break is dropped wherever it is, and its parentheses nest.
	const FBookScript Text = Read("@TEXT(a(b)\nc\nd)\n");
	REQUIRE(Text.Commands.size() == 1);
	CHECK(Text.Commands[0].Arguments == FArguments{"a(b)c\nd"});
}

TEST_CASE("A book script's last command may end the file, and one never closed is refused", "[Formats][BookScript]")
{
	const FBookScript Ended = Read("@FRAME(1)\n@PAGE_BEGIN");
	REQUIRE(Ended.Commands.size() == 2);
	CHECK(Ended.Pages == std::vector<std::size_t>{1});

	CHECK(Read("@ONE\n\0@TWO\n"sv).Commands.size() == 1);
	CHECK_FALSE(ReadBookScript(Bytes("@MONE(A.mbs, B.ftx\n")));
	CHECK_FALSE(ReadBookScript(Bytes("@TEXT(\nwords (\n)\n")));
}

TEST_CASE("The bookshelf's list reads a name a line", "[Formats][BookScript]")
{
	const std::vector<std::string> Names =
		ReadBookshelfList(Bytes("\xEF\xBB\xBFProphecy00.txt\r\nSample.txt\r\n{Dummy}.txt\r\n\r\nNote01.txt\r\nLast.txt"));
	CHECK(Names == std::vector<std::string>{"Prophecy00.txt", "Dummy.txt", "", "Note01.txt"});
}

namespace
{
	std::string Lowered(std::string Text)
	{
		std::transform(Text.begin(), Text.end(), Text.begin(),
			[](unsigned char Letter) { return static_cast<char>(std::tolower(Letter)); });
		return Text;
	}
}

// The expected digests are of the game's own files, the same in both releases.
TEST_CASE("Both releases' bookshelves and every book they list read", "[Formats][BookScript][GameData]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release)
		{
			Tests::SkipTest("release not found in Games/");
		}
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));

		const TResult<std::vector<uint8>> ListBytes = Files->Read("ArchiveViewer/ArchiveListBookShelf.txt");
		REQUIRE(ListBytes);
		const std::vector<std::string> Names = ReadBookshelfList(*ListBytes);
		REQUIRE(Names.size() == 652);
		CHECK(Names[9] == "Prophecy02_2.txt");
		CHECK(Names[136] == "Note02.txt");

		std::vector<std::string> Read;
		Tests::FOutcome Out;
		for (const std::string& Name : Names)
		{
			if (std::find(Read.begin(), Read.end(), Lowered(Name)) != Read.end())
			{
				continue;
			}
			Read.push_back(Lowered(Name));
			const TResult<std::vector<uint8>> Bytes = Files->Read("ArchiveViewer/" + Name);
			REQUIRE(Bytes);
			const TResult<FBookScript> Script = ReadBookScript(*Bytes);
			REQUIRE(Script);
			Lay(Out, *Script);
		}
		CHECK(Read.size() == 121);
		CHECK(Out.Digest() == "d790460af01b132c");
	}
}

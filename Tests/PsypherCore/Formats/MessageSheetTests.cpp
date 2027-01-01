#include "Formats/MessageSheet.h"

#include "Foundation/LittleEndian.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <string>
#include <vector>

using namespace Psypher;

namespace
{
	/** A sheet of the given messages laid out as a console stores it: its table of zeroed pointers, the strings, the
	 * body padded to sixteen bytes, the end chunk. */
	std::vector<uint8> Sheet(const std::vector<std::string>& Messages, std::size_t PointerWidth)
	{
		std::vector<uint8> Body(Messages.size() * PointerWidth);
		for (const std::string& Message : Messages)
		{
			Body.insert(Body.end(), Message.begin(), Message.end());
			Body.push_back(0);
		}
		Body.resize((Body.size() + 15) / 16 * 16);
		std::vector<uint8> Bytes(0x20);
		std::copy_n("FMSB", 4, Bytes.begin());
		LittleEndian::WriteU32(Bytes, 4, static_cast<uint32>(Body.size()));
		LittleEndian::WriteU32(Bytes, 8, 0x20);
		LittleEndian::WriteU32(Bytes, 0x14, static_cast<uint32>(Messages.size()));
		Bytes[0x18] = 3;
		Bytes.insert(Bytes.end(), Body.begin(), Body.end());
		const uint8 End[16] = {'F', 'E', 'O', 'C', 0, 0, 0, 0, 0x10, 0, 0, 0, 0, 0, 0, 0};
		Bytes.insert(Bytes.end(), std::begin(End), std::end(End));
		return Bytes;
	}
}

TEST_CASE("A message sheet reads in both consoles' forms, empty messages included", "[Formats][MessageSheet]")
{
	const std::vector<std::string> Messages = {"", "", "Cr\xC3\xAApe", "Two\nlines", "@c(6)Phozon@/c"};
	const TResult<FMessageSheet> Ps3 = ReadMessageSheet(Sheet(Messages, 4), EPlatform::PlayStation3);
	REQUIRE(Ps3);
	CHECK(Ps3->Messages == Messages);
	const TResult<FMessageSheet> Ps4 = ReadMessageSheet(Sheet(Messages, 8), EPlatform::PlayStation4);
	REQUIRE(Ps4);
	CHECK(Ps4->Messages == Messages);
}

TEST_CASE("A damaged or foreign message sheet is refused", "[Formats][MessageSheet]")
{
	const std::vector<uint8> Good = Sheet({"One", "Two"}, 8);

	std::vector<uint8> Foreign = Good;
	Foreign[0] = 'X';
	CHECK_FALSE(ReadMessageSheet(Foreign, EPlatform::PlayStation4));

	std::vector<uint8> Encoding = Good;
	Encoding[0x18] = 1;
	CHECK_FALSE(ReadMessageSheet(Encoding, EPlatform::PlayStation4));

	std::vector<uint8> Body = Good;
	LittleEndian::WriteU32(Body, 4, 0x10000);
	CHECK_FALSE(ReadMessageSheet(Body, EPlatform::PlayStation4));

	std::vector<uint8> Count = Good;
	LittleEndian::WriteU32(Count, 0x14, 0x10000);
	CHECK_FALSE(ReadMessageSheet(Count, EPlatform::PlayStation4));

	// A last message that runs into the end chunk: its terminator is missing from the body.
	std::vector<uint8> Unended = Sheet({"One"}, 8);
	std::fill(Unended.begin() + 0x28, Unended.begin() + 0x30, uint8{'x'});
	CHECK_FALSE(ReadMessageSheet(Unended, EPlatform::PlayStation4));

	CHECK_FALSE(ReadMessageSheet(std::vector<uint8>(Good.begin(), Good.begin() + 0x10), EPlatform::PlayStation4));
}

namespace
{
	FMessageSheet RefinedSheet(EReleaseId Id, std::string_view Path)
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release)
		{
			Tests::SkipTest("release not found in Games/");
		}
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		const TResult<std::vector<uint8>> Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		TResult<FMessageSheet> Sheet = ReadMessageSheet(*Bytes, ReleasePlatform(Id));
		REQUIRE(Sheet);
		return std::move(*Sheet);
	}
}

// The expected messages are the original's text; both releases hold the same English.
TEST_CASE("Both releases' message sheets read alike", "[Formats][MessageSheet][GameData]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const FMessageSheet Common = RefinedSheet(Id, "MSGSHEET/COMMONMSG.FMS");
		REQUIRE(Common.Messages.size() == 28);
		CHECK(Common.Messages[1] == "Checking save data.");
		CHECK(Common.Messages[0x16] == "Create new save data?\nSave data is needed in order to begin.");
		CHECK(Common.Messages[27] == "---");

		const FMessageSheet Items = RefinedSheet(Id, "msgsheet/ItemList.fms");
		REQUIRE(Items.Messages.size() == 2620);
		CHECK(Items.Messages[81] == "Cr\xC3\xAApe");
		CHECK(Items.Messages[99] == "Yogurt Cr\xC3\xA9met d'Anjou");

		const FMessageSheet System = RefinedSheet(Id, "msgsheet/SystemMsg.fms");
		REQUIRE(System.Messages.size() == 1779);
		CHECK(System.Messages[1] == "##(ATTACK)");
		CHECK(System.Messages[22] == "@#(106)");
	}
}

#include "Games/GameFiles.h"

#include "Foundation/Sha1.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

namespace
{
	std::string ArchiveOf(const FGameFiles& Files, std::string_view Path)
	{
		const std::optional<FGameFile> File = Files.Find(Path);
		if (!File)
		{
			return "(none)";
		}
		const std::string& Name = File->Archive->Name();
		return Name.substr(Name.find_last_of(" /\\") + 1);
	}

	std::string Sha1Of(const FGameFiles& Files, std::string_view Path)
	{
		TResult<std::vector<uint8>> Bytes = Files.Read(Path);
		return Bytes ? FSha1::ToHex(FSha1::Hash(*Bytes)) : "(unreadable)";
	}
}

TEST_CASE("A mode's archives stand over the shared ones, the update's over the mode's", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	TResult<FGameFiles> Files = FGameFiles::Open(Release, ELanguage::English);
	REQUIRE(Files);
	CHECK(ArchiveOf(*Files, "msgsheet/CommonMsg.fms") == "Odin2_BT_UK.CPK");
	CHECK(ArchiveOf(*Files, "DbReg/DbReg.drg") == "(none)");

	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	CHECK(ArchiveOf(*Files, "DbReg/DbReg.drg") == "Odin2_RE_UK.CPK");
	// The update spells the path in lower case, the game's own archive with a capital: the update's still stands over it.
	CHECK(ArchiveOf(*Files, "Other/HD_M17.ftx") == "Odin2_EU_PATCH1_RE_UK.CPK");
	CHECK(Sha1Of(*Files, "OTHER/hd_m17.FTX") == "83fd37c060270db424b3aab1328db995af897cd4");
	CHECK(ArchiveOf(*Files, "/Other\\HD_M17.ftx") == "Odin2_EU_PATCH1_RE_UK.CPK");
	CHECK(Sha1Of(*Files, "msgsheet/CommonMsg.fms") == "e80b54a3c863e2fc334ac08cd63c6a91eebdbfc4");
	CHECK(ArchiveOf(*Files, "no/such/file") == "(none)");
	CHECK_FALSE(Files->Read("no/such/file"));

	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Classic));
	CHECK(Sha1Of(*Files, "DbReg/DbReg.drg") == "d7ac7bddcdea5f1fa3fed88d30bf329ff513a47b");
	CHECK(ArchiveOf(*Files, "Other/HD_M17.ftx") == "(none)");
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	CHECK(Sha1Of(*Files, "DbReg/DbReg.drg") == "0935bbc6988d39966c4371740efb6afbf5e8dbd9");
	CHECK(Files->BindMode(EArchiveSet::Shared));
}

TEST_CASE("A language's archives stand over the English ones of their own set only", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	TResult<FGameFiles> German = FGameFiles::Open(Release, ELanguage::German);
	REQUIRE(German);
	REQUIRE_FALSE(German->BindMode(EArchiveSet::Refined));
	CHECK(ArchiveOf(*German, "Other/HD_M35.ftx") == "Odin2_EU_PATCH1_RE_DE.CPK");
	CHECK(Sha1Of(*German, "Other/HD_M35.ftx") == "2d49fa79d7911cc06b9b62659ea2c496d8cdbf31");
	// German's own picture is the game's; the update's English one stands over it.
	CHECK(ArchiveOf(*German, "Other/HD_M17.ftx") == "Odin2_EU_PATCH1_RE_UK.CPK");

	TResult<FGameFiles> French = FGameFiles::Open(Release, ELanguage::French);
	REQUIRE(French);
	CHECK(ArchiveOf(*French, "msgsheet/CommonMsg.fms") == "Odin2_BT_FR.CPK");
	CHECK(Sha1Of(*French, "msgsheet/CommonMsg.fms") == "268188b068ae544f1f0b1ab100c6262c06991b2e");
}

TEST_CASE("The PS3 release has its English only and no update", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation3America);
	CHECK_FALSE(FGameFiles::Open(Release, ELanguage::French));
	TResult<FGameFiles> Files = FGameFiles::Open(Release, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	CHECK(ArchiveOf(*Files, "Other/HD_M17.ftx") == "Odin2_RE_US.CPK");
	CHECK(ArchiveOf(*Files, "msgsheet/CommonMsg.fms") == "Odin2_BT_US.CPK");
	CHECK(ArchiveOf(*Files, "DbReg/DbRegDb.drg") == "Odin2_RE_US.CPK");
}

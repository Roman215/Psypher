#include "Formats/Cri/CpkArchive.h"

#include "Foundation/Sha1.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <fstream>

using namespace Psypher;
using namespace Psypher::Cri;

TEST_CASE("The PS3's shared archive lists its files and unpacks them", "[Formats][Cri][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation3America);
	const FFoundArchive* Shared = Tests::FindArchive(Release, EArchiveSet::Shared, ELanguage::English);
	REQUIRE(Shared != nullptr);
	TResult<FCpkArchive> Archive = OpenArchive(*Shared);
	REQUIRE(Archive);
	CHECK(Archive->Entries().size() == 25);

	const FCpkEntry* Messages = Archive->Find("msgsheet/CommonMsg.fms");
	REQUIRE(Messages != nullptr);
	CHECK(Messages->StoredSize == 1100);
	CHECK(Messages->Size == 1584);
	TResult<std::vector<uint8>> Bytes = Archive->Read(*Messages);
	REQUIRE(Bytes);
	CHECK(FSha1::ToHex(FSha1::Hash(*Bytes)) == "a4660fa89c19c909231d67ff85255eb829384428");

	const FCpkEntry* Booter = Archive->Find("HD_Booter_UI.mbs");
	REQUIRE(Booter != nullptr);
	TResult<std::vector<uint8>> Animation = Archive->Read(*Booter);
	REQUIRE(Animation);
	CHECK(Animation->size() == 60688);
	CHECK(FSha1::ToHex(FSha1::Hash(*Animation)) == "6af2115d6de411e52d7901b47cb5379f1448351f");
	CHECK(Archive->Find("no/such/file") == nullptr);
}

TEST_CASE("A file that is no CPK archive is refused", "[Formats][Cri]")
{
	const std::filesystem::path Path = std::filesystem::temp_directory_path() / "PsypherTests-NotAnArchive.cpk";
	{
		std::ofstream File(Path, std::ios::binary);
		File << "not an archive at all, just some words";
	}
	CHECK_FALSE(FCpkArchive::Open(Path));
	std::filesystem::remove(Path);
	CHECK_FALSE(FCpkArchive::Open(Path));
}

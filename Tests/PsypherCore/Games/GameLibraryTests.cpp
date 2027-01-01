#include "Games/GameLibrary.h"

#include "Foundation/BigEndian.h"
#include "Foundation/PathText.h"
#include "Platforms/PlayStation3/SystemFiles.h"

#include "Support/DiscBuilder.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <fstream>
#include <system_error>

using namespace Psypher;

namespace
{
	/** A fresh, empty folder under the system's temporary folder, removed when the test ends. */
	struct FScratchFolder
	{
		std::filesystem::path Path;

		explicit FScratchFolder(const std::string& Name, const std::filesystem::path& In = std::filesystem::temp_directory_path())
			: Path(In / ("PsypherTests-" + Name))
		{
			std::filesystem::remove_all(Path);
			std::filesystem::create_directories(Path);
		}

		~FScratchFolder()
		{
			std::error_code Ignored;
			std::filesystem::remove_all(Path, Ignored);
		}
	};

	/** An archive of the game's kind that holds no file. */
	std::vector<uint8> EmptyArchive()
	{
		constexpr std::size_t Contents = 0x80;
		std::vector<uint8> Bytes;
		// A table of one row whose columns say the same for all, behind its chunk's header.
		const auto Table = [&Bytes](std::string_view Mark, std::initializer_list<std::pair<std::string_view, uint32>> Columns, uint32 Rows)
		{
			std::vector<uint8> Made(0x20);
			std::string Names("T", 2);
			for (const auto& [Name, Value] : Columns)
			{
				const std::size_t At = Made.size();
				Made.resize(At + 9);
				Made[At] = 0x34;
				BigEndian::WriteU32(Made, At + 1, static_cast<uint32>(Names.size()));
				BigEndian::WriteU32(Made, At + 5, Value);
				Names.append(Name).push_back('\0');
			}
			const uint32 Strings = static_cast<uint32>(Made.size()) - 8;
			Made.insert(Made.end(), Names.begin(), Names.end());
			constexpr std::string_view Signature = "@UTF";
			std::ranges::copy(Signature, Made.begin());
			const uint32 End = static_cast<uint32>(Made.size()) - 8;
			BigEndian::WriteU32(Made, 4, End);
			BigEndian::WriteU16(Made, 0x0A, static_cast<uint16>(Strings));
			BigEndian::WriteU32(Made, 0x0C, Strings);
			BigEndian::WriteU32(Made, 0x10, End);
			BigEndian::WriteU16(Made, 0x18, static_cast<uint16>(Columns.size()));
			BigEndian::WriteU32(Made, 0x1C, Rows);
			Bytes.insert(Bytes.end(), Mark.begin(), Mark.end());
			Bytes.resize(Bytes.size() + 4);
			for (int32 Byte = 0; Byte < 8; ++Byte) { Bytes.push_back(static_cast<uint8>(Made.size() >> (8 * Byte))); }
			Bytes.insert(Bytes.end(), Made.begin(), Made.end());
			return Made.size() + 0x10;
		};
		Table("CPK ", {{"TocOffset", static_cast<uint32>(Contents)}, {"TocSize", 0x32}}, 1);
		Bytes.resize(Contents);
		const std::size_t Size = Table("TOC ", {}, 0);
		REQUIRE(Size == 0x32);
		return Bytes;
	}
}

TEST_CASE("No release is found in an empty folder, a missing one, or among files that are not its archives", "[Games]")
{
	FScratchFolder Folder("Library");
	CHECK(FindReleases(Folder.Path).empty());
	CHECK(FindReleases(Folder.Path / "missing").empty());
	{
		std::filesystem::create_directories(Folder.Path / "USRDIR" / "INST");
		std::ofstream File(Folder.Path / "USRDIR" / "INST" / "Odin2_BT_US.CPK", std::ios::binary);
		File << "CPK  but nothing behind it";
	}
	CHECK(FindReleases(Folder.Path).empty());
	CHECK(SearchGames(Folder.Path).Remarks == std::vector<std::string>{"Odin2_BT_US.CPK: a read past the end of a file."});
}

TEST_CASE("A name in any script is walked over and told of as it is written", "[Games]")
{
	CHECK(PathText(std::filesystem::path(u"Games\u30AA\u30FC\u30C7\u30A3\u30F3/\U0001F409.pkg"))
		== "Games\xE3\x82\xAA\xE3\x83\xBC\xE3\x83\x87\xE3\x82\xA3\xE3\x83\xB3/\xF0\x9F\x90\x89.pkg");
	FScratchFolder Folder("LibraryNames");
	const std::filesystem::path Within = Folder.Path / u"\u30AA\u30FC\u30C7\u30A3\u30F3 \u0416";
	std::filesystem::create_directories(Within);
	for (const std::u16string_view Name : {u"\u738B.pkg", u"\u738B.cpk", u"\u738B.txt"})
	{
		std::ofstream(Within / Name, std::ios::binary) << "neither";
	}
	const FGameSearch Search = SearchGames(Folder.Path);
	CHECK(Search.Releases.empty());
	CHECK(Search.Remarks == std::vector<std::string>{"\xE7\x8E\x8B.pkg is not a PS4 package.", "\xE7\x8E\x8B.cpk is not a CPK archive."});
	CHECK_FALSE(PlayStation3::FindSystemFiles(Folder.Path));
}

TEST_CASE("A release that is not whole says what it lacks", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation3America);
	// Where the build lies, beside the games, so that a link is enough.
	FScratchFolder Folder("LibraryPart", std::filesystem::path(PSYPHER_GAMES_DIR).parent_path() / "out");
	const FFoundArchive* Refined = Tests::FindArchive(Release, EArchiveSet::Refined, ELanguage::English);
	REQUIRE(Refined != nullptr);
	Tests::LinkFile(Refined->Path, Folder.Path / "Odin2_RE_US.CPK");
	const FGameSearch Search = SearchGames(Folder.Path);
	CHECK(Search.Releases.empty());
	CHECK(Search.Remarks == std::vector<std::string>{
		"PlayStation 3 (Americas): not all of it is here. Missing: the files both modes share, Classic mode's files."});
}

TEST_CASE("A disc image that holds nothing to play says why", "[Games]")
{
	FScratchFolder Folder("LibraryDiscs");
	const auto Write = [&Folder](const char* Name, const std::vector<uint8>& Bytes)
	{
		std::ofstream(Folder.Path / Name, std::ios::binary).write(reinterpret_cast<const char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size()));
	};
	Tests::FDiscBuilder Encrypted(20), Other(20);
	Encrypted.Add("ODIN2_BT_US.CPK;1", 19, 0x800);
	Encrypted.Put(19, "nothing anyone can read");
	Write("Encrypted.iso", Encrypted.Bytes);
	Write("Other.ISO", Other.Bytes);
	Write("Broken.iso", std::vector<uint8>(0x20));
	FGameSearch Search = SearchGames(Folder.Path);
	CHECK(Search.Releases.empty());
	std::ranges::sort(Search.Remarks);
	CHECK(Search.Remarks == std::vector<std::string>{"Broken.iso is not a disc image.",
		"Encrypted.iso is still encrypted. Psypher needs the disc image decrypted.", "Other.ISO is not from a release Psypher plays."});
	CHECK_FALSE(PlayStation3::FindSystemFiles(Folder.Path));
}

TEST_CASE("The PS3 release is found in its disc's image, the same as in its folder, with the system's files", "[Games][GameData]")
{
	const std::filesystem::path Games = PSYPHER_GAMES_DIR;
	std::filesystem::path Disc;
	// The folder is the player's to make: a fresh checkout has none.
	std::error_code Missing;
	for (const auto& Each : std::filesystem::directory_iterator(Games, Missing))
	{
		Disc = Each.path().extension() == ".iso" ? Each.path() : Disc;
	}
	if (Disc.empty())
	{
		Tests::SkipTest("no disc image in Games/");
	}
	FScratchFolder Folder("LibraryDisc", Games.parent_path() / "out");
	Tests::LinkFile(Disc, Folder.Path / "Disc.iso");
	const std::optional<FFoundRelease> Release = Tests::FindTestRelease(EReleaseId::PlayStation3America, Folder.Path);
	REQUIRE(Release);
	CHECK(Release->Archives.size() == 3);
	CHECK(Release->Trophies != nullptr);
	const FFoundArchive* Shared = Tests::FindArchive(*Release, EArchiveSet::Shared, ELanguage::English);
	REQUIRE(Shared != nullptr);
	CHECK(Shared->PathInPackage == "PS3_GAME/USRDIR/INST/ODIN2_BT_US.CPK");
	CHECK(PlayStation3::FindSystemFiles(Folder.Path));

	PSYPHER_REQUIRE_RELEASE(Other, EReleaseId::PlayStation3America);
	for (const FFoundArchive& Archive : Release->Archives)
	{
		const FFoundArchive* Same = Tests::FindArchive(Other, Archive.Role.Set, Archive.Role.Language);
		REQUIRE(Same != nullptr);
		REQUIRE(Archive.Bytes->Size() == Same->Bytes->Size());
		// The shared archive is past a gibibyte, where a disc's files are cut in two.
		constexpr uint64 Step = 0x4000000, Length = 0x10000;
		for (uint64 At = 0; At + Length < Archive.Bytes->Size(); At += At == 0 ? Step - Length / 2 : Step)
		{
			const auto Here = ReadBytes(*Archive.Bytes, At, Length), There = ReadBytes(*Same->Bytes, At, Length);
			REQUIRE(Here);
			REQUIRE(There);
			CHECK(*Here == *There);
		}
	}
}

TEST_CASE("The PS3 release is found by its archives in a game folder", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation3America);
	CHECK(ReleasePlatform(Release.Release) == EPlatform::PlayStation3);
	CHECK(Release.Archives.size() == 3);
	for (const EArchiveSet Set : {EArchiveSet::Shared, EArchiveSet::Classic, EArchiveSet::Refined})
	{
		CHECK(Tests::FindArchive(Release, Set, ELanguage::English) != nullptr);
	}
	CHECK(ReleaseLanguages(Release.Release).size() == 1);
	CHECK(Release.Trophies != nullptr);
}

TEST_CASE("The PS4 release is found in its packages with its languages and its update", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	CHECK(ReleasePlatform(Release.Release) == EPlatform::PlayStation4);
	CHECK(Release.Archives.size() == 25);
	const FFoundArchive* French = Tests::FindArchive(Release, EArchiveSet::Refined, ELanguage::French);
	REQUIRE(French != nullptr);
	CHECK(French->Path.extension() == ".pkg");
	CHECK(French->PathInPackage == "Odin2_RE_FR.CPK");
	const FFoundArchive* Update = Tests::FindArchive(Release, EArchiveSet::Refined, ELanguage::English, 1);
	REQUIRE(Update != nullptr);
	CHECK(Update->PathInPackage == "Odin2_EU_PATCH1_RE_UK.CPK");
	CHECK(Tests::FindArchive(Release, EArchiveSet::Shared, ELanguage::English, 1) == nullptr);
	CHECK(ReleaseLanguages(Release.Release).size() == 5);
	CHECK(Release.Trophies != nullptr);

	TResult<Cri::FCpkArchive> Archive = OpenArchive(*French);
	REQUIRE(Archive);
	CHECK(Archive->Entries().size() == 348);
}

TEST_CASE("The PS4 release is found in a dump's unpacked folders", "[Games][GameData]")
{
	// The folders a dump tool unpacks the two packages into, kept outside Games/ (PSYPHER_TEST_GAMES names them).
	const std::optional<std::string> Folder = Tests::EnvironmentValue("PSYPHER_TEST_GAMES");
	if (!Folder)
	{
		Tests::SkipTest("PSYPHER_TEST_GAMES names no folder of the PS4 release unpacked");
	}
	const std::optional<FFoundRelease> Release = Tests::FindTestRelease(EReleaseId::PlayStation4Europe, *Folder);
	REQUIRE(Release);
	CHECK(Release->Archives.size() == 25);
	for (const FFoundArchive& Archive : Release->Archives)
	{
		CHECK(Archive.PathInPackage.empty());
	}
}

TEST_CASE("The Hong Kong release is known by its archives' names, and lacks what is not there", "[Games]")
{
	FScratchFolder Folder("LibraryHongKong");
	const std::vector<uint8> Own = EmptyArchive();
	for (const char* Name : {"Odin2_RE_CN.CPK", "Odin2_OR_CN.CPK", "Odin2_OR_KO.CPK", "Odin2_RE_KO.CPK"})
	{
		std::ofstream(Folder.Path / Name, std::ios::binary).write(reinterpret_cast<const char*>(Own.data()), static_cast<std::streamsize>(Own.size()));
	}
	const FGameSearch Search = SearchGames(Folder.Path);
	CHECK(Search.Releases.empty());
	CHECK(Search.Remarks == std::vector<std::string>{"The game's Korean version is not played yet, only the Chinese one beside it.",
		"PlayStation 4 (Hong Kong): not all of it is here. Missing: the files both modes share."});
}

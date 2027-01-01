#include "Platforms/PlayStation4/Package.h"

#include "Foundation/Sha1.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <fstream>
#include <optional>

using namespace Psypher;
using namespace Psypher::PlayStation4;

namespace
{
	/** The PS4 package in Games/ that holds a file, if the player's copy is there. */
	std::optional<FPackage> FindPackage(std::string_view HeldFile)
	{
		std::error_code Error;
		for (auto It = std::filesystem::recursive_directory_iterator(PSYPHER_GAMES_DIR, Error);
			!Error && It != std::filesystem::recursive_directory_iterator(); It.increment(Error))
		{
			if (It->path().extension() == ".pkg")
			{
				TResult<FPackage> Package = FPackage::Open(It->path());
				if (Package && Package->Find(HeldFile) != nullptr)
				{
					return std::move(*Package);
				}
			}
		}
		return std::nullopt;
	}

	std::string Sha1Of(const IByteSource& Bytes, uint64 Offset, uint64 Size, std::size_t Chunk = 1 << 22)
	{
		FSha1 Sha1;
		std::vector<uint8> Buffer(Chunk);
		while (Size > 0)
		{
			const std::size_t Take = static_cast<std::size_t>(std::min<uint64>(Size, Chunk));
			if (Bytes.Read(Offset, std::span<uint8>(Buffer).first(Take)))
			{
				return "(unreadable)";
			}
			Sha1.Update(std::span<const uint8>(Buffer).first(Take));
			Offset += Take;
			Size -= Take;
		}
		return FSha1::ToHex(Sha1.Finish());
	}

	std::string Sha1Of(const FPackage& Package, std::string_view Path)
	{
		const FPfsFile* File = Package.Find(Path);
		if (File == nullptr)
		{
			return "(missing)";
		}
		const FByteSourcePtr Bytes = Package.OpenFile(*File);
		return Sha1Of(*Bytes, 0, Bytes->Size());
	}
}

#define PSYPHER_REQUIRE_PACKAGE(Name, HeldFile)                                       \
	std::optional<FPackage> Name = FindPackage(HeldFile);                              \
	if (!Name)                                                                          \
	{                                                                                   \
		::Psypher::Tests::SkipTest("the PS4 package holding " HeldFile " is not in Games/"); \
	}

TEST_CASE("The PS4 game's package opens in place, its files the same as a dump tool unpacks", "[Platforms][GameData]")
{
	PSYPHER_REQUIRE_PACKAGE(Package, "Odin2_RE_UK.CPK");
	CHECK(Package->ContentId() == "EP1063-CUSA05262_00-ODINSPHERELE0000");
	CHECK(Package->Files().size() == 22);
	REQUIRE(Package->Find("sce_sys/keyston2") != nullptr);
	CHECK(Package->Find("sce_sys/keyston2")->Size == 96);
	CHECK(Package->Find("Odin2_RE_UK.CPK")->Size == 695088288);

	// The expected digests are of the files as the installed game holds them.
	CHECK(Sha1Of(*Package, "eboot.bin") == "8ee9b08878d984858f3399cc965210d7bc1c56d3");
	CHECK(Sha1Of(*Package, "sce_sys/keystone") == "2990b7e7128b77511f0ef062c55990b5721aa8b6");
	CHECK(Sha1Of(*Package, "sce_module/libc.prx") == "5c157c19fb00ad14a524c8756da98929b0879e61");
	CHECK(Sha1Of(*Package, "Odin2_BT_DE.CPK") == "9da4cc04c0e29a1668f199978a99aaa63be88fbd");
	CHECK(Sha1Of(*Package, "Odin2_OR_DE.CPK") == "db4f53808b9b44a2f90b521bcf3063b67a4fb70b");

	// The last mebibyte of the largest archive, near the image's far end.
	const FByteSourcePtr Shared = Package->OpenFile(*Package->Find("Odin2_BT_UK.CPK"));
	REQUIRE(Shared->Size() == 2022730104);
	CHECK(Sha1Of(*Shared, 2021681528, 1 << 20) == "51e1439e363cd7b05fb7c292853fb0c1a74faed8");
}

TEST_CASE("The PS4 update's package opens in place", "[Platforms][GameData]")
{
	PSYPHER_REQUIRE_PACKAGE(Package, "Odin2_EU_PATCH1_RE_UK.CPK");
	CHECK(Package->ContentId() == "EP1063-CUSA05262_00-ODINSPHERELE0000");
	CHECK(Package->Files().size() == 14);
	CHECK(Sha1Of(*Package, "eboot.bin") == "17309f2e87862a53d8822be4070f2a99dbeaf531");
	CHECK(Sha1Of(*Package, "Odin2_EU_PATCH1_RE_UK.CPK") == "326ae4d804e841c2436b9e81b2d7bdb1b5cf8948");
	CHECK(Sha1Of(*Package, "sce_discmap_patch.plt") == "d2cd718de813ff77e0e6d193bc9a848e76396995");
}

TEST_CASE("A package's file reads the same in pieces of any size, and not past its end", "[Platforms][GameData]")
{
	PSYPHER_REQUIRE_PACKAGE(Package, "Odin2_EU_PATCH1_RE_UK.CPK");
	const FByteSourcePtr Bytes = Package->OpenFile(*Package->Find("Odin2_EU_PATCH1_OR_UK.CPK"));
	const std::string Whole = Sha1Of(*Bytes, 0, Bytes->Size());
	// Pieces that straddle the 4 KB sectors and the 64 KB blocks.
	CHECK(Sha1Of(*Bytes, 0, Bytes->Size(), 4093) == Whole);
	CHECK(Sha1Of(*Bytes, 0, Bytes->Size(), 65537) == Whole);
	std::array<uint8, 2> Past{};
	CHECK(Bytes->Read(Bytes->Size() - 1, Past).has_value());
	CHECK_FALSE(Bytes->Read(Bytes->Size() - 2, Past).has_value());
}

TEST_CASE("A file that is no PS4 package is refused", "[Platforms]")
{
	const std::filesystem::path Path = std::filesystem::temp_directory_path() / "PsypherTests-NotAPackage.pkg";
	{
		std::ofstream File(Path, std::ios::binary);
		File << "\x7F" "CNT and then nothing a package needs";
	}
	CHECK_FALSE(FPackage::Open(Path));
	std::filesystem::remove(Path);
	CHECK_FALSE(FPackage::Open(Path));
}

#include "Formats/DiscImage.h"

#include "Support/DiscBuilder.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

namespace
{
	TResult<FDiscImage> Open(const Tests::FDiscBuilder& Disc)
	{
		return FDiscImage::Open(std::make_shared<Tests::FMemorySource>(Disc.Bytes), "Disc.iso");
	}

	std::string Text(const FDiscImage& Image, const FDiscFile& File)
	{
		const FByteSourcePtr Source = Image.OpenFile(File);
		const auto Bytes = ReadBytes(*Source, 0, Source->Size());
		REQUIRE(Bytes);
		return {Bytes->begin(), Bytes->end()};
	}
}

TEST_CASE("A disc image's files are found in all its folders, whole when they lie in pieces", "[Formats]")
{
	Tests::FDiscBuilder Disc(26);
	Disc.Add("README.;1", 19, 5);
	Disc.Add("GAME", 20, Disc.Sector, Disc.Folder);
	Disc.Put(19, "Hello");
	Disc.Begin(20, Disc.Root);
	Disc.Add("APART.CPK;1", 22, Disc.Sector, Disc.GoesOn);
	Disc.Add("APART.CPK;1", 25, 4);
	Disc.Add("BESIDE.CPK;1", 23, Disc.Sector, Disc.GoesOn);
	Disc.Add("BESIDE.CPK;1", 24, 3);
	Disc.Put(22, std::string(Disc.Sector, 'a'));
	Disc.Put(25, "last");
	Disc.Put(23, std::string(Disc.Sector, 'b'));
	Disc.Put(24, "end");

	const auto Image = Open(Disc);
	REQUIRE(Image);
	REQUIRE(Image->Files().size() == 3);
	const FDiscFile &Apart = Image->Files()[0], &Beside = Image->Files()[1], &Readme = Image->Files()[2];
	CHECK(Apart.Path == "GAME/APART.CPK");
	CHECK(Beside.Path == "GAME/BESIDE.CPK");
	CHECK(Readme.Path == "README");
	CHECK(Text(*Image, Readme) == "Hello");
	CHECK(Apart.Pieces.size() == 2);
	CHECK(Text(*Image, Apart) == std::string(Disc.Sector, 'a') + "last");
	CHECK(Beside.Pieces.size() == 1);
	CHECK(Text(*Image, Beside) == std::string(Disc.Sector, 'b') + "end");

	// Across the pieces, within the second, and past the end.
	const FByteSourcePtr Source = Image->OpenFile(Apart);
	const auto Across = ReadBytes(*Source, Disc.Sector - 2, 4), Within = ReadBytes(*Source, Disc.Sector + 1, 3);
	REQUIRE(Across);
	REQUIRE(Within);
	CHECK(std::string(Across->begin(), Across->end()) == "aala");
	CHECK(std::string(Within->begin(), Within->end()) == "ast");
	CHECK(!ReadBytes(*Source, Disc.Sector + 2, 3));
}

TEST_CASE("What is no disc image, cut short or damaged is refused", "[Formats]")
{
	const auto Refusal = [](const Tests::FDiscBuilder& Disc)
	{
		const auto Image = Open(Disc);
		return Image ? std::string() : Image.Error().Message;
	};
	Tests::FDiscBuilder Short(20), NoMark(20), CutShort(20), Round(20), Broken(20);
	NoMark.Bytes[16 * NoMark.Sector + 1] = 'X';
	CHECK(Refusal(NoMark) == "Disc.iso is not a disc image");
	CutShort.Add("LARGE.CPK;1", 19, 2 * CutShort.Sector);
	CHECK(Refusal(CutShort) == "Disc.iso is cut short");
	Round.Add("ROUND", Round.Root, Round.Sector, Round.Folder);
	CHECK(Refusal(Round) == "Disc.iso is damaged");
	Broken.Add("BROKEN", 19, 1);
	Broken.Bytes[Broken.Root * Broken.Sector + 68] = 20;
	CHECK(Refusal(Broken) == "Disc.iso is damaged");
	Short.Bytes.resize(10 * Short.Sector);
	CHECK(Refusal(Short) == "Disc.iso is not a disc image");
}

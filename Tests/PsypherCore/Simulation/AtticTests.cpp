#include "Presentation/Interface/AtticView.h"
#include "Simulation/Objects/Attic.h"

#include <catch_amalgamated.hpp>

#include <array>

using namespace Psypher;

TEST_CASE("The books make room for the one put down among them, within the attic's sides", "[Simulation][Attic]")
{
	const auto Clear = [](std::span<const FLyingBook> Row, const std::vector<float>& Places)
	{
		for (std::size_t Index = 1; Index < Row.size(); ++Index)
		{
			if (Places[Index] - Row[Index].Leftward() < Places[Index - 1] + Row[Index - 1].Rightward() - 0.01f)
			{
				return false;
			}
		}
		return true;
	};
	// Put down right on the middle of three, the neighbours are pushed off to both sides; one far enough stays.
	const std::array<FLyingBook, 4> Crowded{{{300.0f, -1.0f}, {320.0f, 1.0f}, {330.0f, -1.0f}, {600.0f, -1.0f}}};
	const std::vector<float> Places = MakeRoom(Crowded, 1, 0.0f, 1000.0f);
	REQUIRE(Places.size() == 4);
	CHECK(Places[1] == 320.0f);
	CHECK(Places[0] == 320.0f - 23.0f - 23.0f);
	CHECK(Places[2] == 320.0f + 50.0f + 50.0f);
	CHECK(Places[3] == 600.0f);
	CHECK(Clear(Crowded, Places));
}

TEST_CASE("A stage's number names its place", "[Simulation][Attic]")
{
	CHECK(PlaceLine(1) == 0x3AC);
	CHECK(PlaceLine(51) == 0x3AC);
	CHECK(PlaceLine(8) == 0x3B4);
	CHECK(PlaceLine(45) == 0x3C8);
	CHECK(PlaceLine(100) == 0x3CA);
	CHECK(PlaceLine(101) == 0x3B0);
	CHECK(PlaceLine(0) == -1);
	CHECK(PlaceLine(30) == -1);
}

TEST_CASE("A book's plate tells how far it has been read, and for how long", "[Simulation][Attic]")
{
	std::vector<std::string> Lines(0x360);
	Lines[0x35A] = "%d, %d";
	Lines[0x35B] = "before";
	Lines[0x35C] = "last, %d";
	Lines[0x35D] = "come to %d, at %d";
	Lines[0x35E] = "over, at %d";
	Presentation::FInterfaceArtwork Artwork;
	Artwork.Lines = Lines;
	const auto Told = [&](int32 Played, int32 Furthest, int32 Act)
	{
		FBookStanding Book;
		Book.Played = Played;
		Book.Furthest = Furthest;
		Book.Act = Act;
		return Presentation::ChapterLine(Artwork, Book);
	};
	CHECK(Told(0, 0, 1) == "before");
	CHECK(Told(3, 3, 2) == "3, 2");
	CHECK(Told(7, 7, 6) == "last, 6");
	CHECK(Told(2, 5, 1) == "come to 5, at 2");
	CHECK(Told(2, 7, 1) == "over, at 2");
	CHECK(Presentation::TimeLine(0) == "000:00:00");
	CHECK(Presentation::TimeLine(static_cast<uint32>(59.94 * (3600 * 12 + 60 * 34 + 56)) + 1) == "012:34:56");
	CHECK(Presentation::PanelTimeLine(60 * (3600 * 999 + 60 * 34 + 56)) == "999:34:56");
}

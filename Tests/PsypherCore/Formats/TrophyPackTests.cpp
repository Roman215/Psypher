#include "Formats/Png.h"
#include "Formats/TrophyPack.h"

#include "Foundation/ByteSource.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

using namespace Psypher;

namespace
{
	std::vector<FTrophy> TrophiesOf(const FFoundRelease& Release, ELanguage Language)
	{
		const auto Files = FGameFiles::Open(Release, Language);
		REQUIRE(Files);
		const auto Trophies = Files->ReadTrophies();
		REQUIRE(Trophies);
		return *Trophies;
	}

	void CheckTrophies(const std::vector<FTrophy>& Trophies)
	{
		REQUIRE(Trophies.size() == 48);
		const auto Count = [&Trophies](ETrophyGrade Grade) { return std::ranges::count(Trophies, Grade, &FTrophy::Grade); };
		CHECK(Count(ETrophyGrade::Platinum) == 1);
		CHECK(Trophies[0].Grade == ETrophyGrade::Platinum);
		CHECK(Count(ETrophyGrade::Gold) + Count(ETrophyGrade::Silver) + Count(ETrophyGrade::Bronze) == 47);
		for (const FTrophy& Trophy : Trophies)
		{
			CHECK(!Trophy.Name.empty());
			CHECK(!Trophy.Detail.empty());
			const auto Picture = ReadPng(Trophy.Picture);
			REQUIRE(Picture);
			CHECK(Picture->Width == 240);
			CHECK(Picture->Height == 240);
			CHECK(Picture->Levels.front().size() == 240 * 240 * 4);
		}
	}
}

TEST_CASE("The PS3 release's trophies are read from its pack", "[Formats][Trophies][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation3America);
	CheckTrophies(TrophiesOf(Release, ELanguage::English));
}

TEST_CASE("The PS4 release's trophies are read from its pack in each of its languages", "[Formats][Trophies][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	const std::vector<FTrophy> English = TrophiesOf(Release, ELanguage::English);
	CheckTrophies(English);
	for (const ELanguage Language : {ELanguage::French, ELanguage::German, ELanguage::Italian, ELanguage::Spanish})
	{
		const std::vector<FTrophy> Others = TrophiesOf(Release, Language);
		REQUIRE(Others.size() == English.size());
		std::size_t Told = 0;
		for (std::size_t Number = 0; Number < English.size(); ++Number)
		{
			CHECK(Others[Number].Grade == English[Number].Grade);
			CHECK(Others[Number].bHidden == English[Number].bHidden);
			Told += Others[Number].Detail != English[Number].Detail ? 1 : 0;
		}
		CHECK(Told == English.size());
	}
}

TEST_CASE("Of the copies that lie together, each has its own trophies", "[Formats][Trophies][GameData]")
{
	const auto LettersBeyondAscii = [](const std::vector<FTrophy>& Trophies)
	{
		return std::ranges::count_if(Trophies, [](const FTrophy& Trophy)
			{ return std::ranges::any_of(Trophy.Name, [](char Letter) { return static_cast<uint8>(Letter) >= 0x80; }); });
	};
	PSYPHER_REQUIRE_RELEASE(Japans, EReleaseId::PlayStation4Japan);
	CHECK(40 < LettersBeyondAscii(TrophiesOf(Japans, ELanguage::Japanese)));
	PSYPHER_REQUIRE_RELEASE(Americas, EReleaseId::PlayStation4America);
	CHECK(LettersBeyondAscii(TrophiesOf(Americas, ELanguage::English)) < 8);
}

TEST_CASE("What is no trophy pack, or a damaged one, is refused", "[Formats][Trophies]")
{
	std::vector<uint8> Bytes(0x200);
	CHECK(!ReadTrophyPack(Bytes, ELanguage::English));
	CHECK(!TrophyPackPlatform(Bytes));
	// The mark of a pack, with more entries than it has bytes.
	std::copy_n(std::array<uint8, 8>{0xDC, 0xA2, 0x4D, 0x00, 0, 0, 0, 1}.begin(), 8, Bytes.begin());
	Bytes[0x12] = 1;
	Bytes[0x17] = 0x40;
	CHECK(TrophyPackPlatform(Bytes) == EPlatform::PlayStation3);
	CHECK(!ReadTrophyPack(Bytes, ELanguage::English));
	CHECK(!ReadPng(Bytes));
}

#include "Formats/RefinedTables.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <bit>
#include <vector>

using namespace Psypher;

namespace
{
	/** Writes numbers in a console's byte order and pointer width. */
	struct FWriter
	{
		std::vector<uint8> Bytes;
		bool bBigEndian = false;

		std::size_t Width() const { return bBigEndian ? 4 : 8; }

		void U32(std::size_t At, uint32 Value)
		{
			bBigEndian ? BigEndian::WriteU32(Bytes, At, Value) : LittleEndian::WriteU32(Bytes, At, Value);
		}

		void U16(std::size_t At, uint16 Value)
		{
			bBigEndian ? BigEndian::WriteU16(Bytes, At, Value) : LittleEndian::WriteU16(Bytes, At, Value);
		}
	};

	/** An exchange table of two levels, laid out as the game's: header, pointers, records' table, counted records. */
	std::vector<uint8> ExchangeFile(EPlatform Platform)
	{
		FWriter Out{{}, Platform == EPlatform::PlayStation3};
		const std::size_t Width = Out.Width();
		const std::size_t Table = 8 + Width + 2 * Width;
		const std::size_t First = Table + 2 * 16;
		const std::size_t Header = 2 * Width;
		const std::size_t Second = First + Header + 2 * 8;
		Out.Bytes.resize(Second + Header + 8);
		Out.U32(0, 2);
		Out.U32(8, static_cast<uint32>(Table));
		const std::size_t Records[2][2] = {{First, 2}, {Second, 1}};
		for (std::size_t Index = 0; Index < 2; ++Index)
		{
			Out.U32(Table + Index * 16, static_cast<uint32>(Records[Index][0]));
			Out.U32(Table + Index * 16 + 4, static_cast<uint32>(Records[Index][1]));
			Out.U32(Table + Index * 16 + 8, 8);
			Out.U32(Table + Index * 16 + 12, 1);
			Out.U32(Records[Index][0], static_cast<uint32>(Records[Index][1]));
		}
		Out.U32(First + Header, 0xF4);
		Out.Bytes[First + Header + 4] = 25;
		Out.Bytes[First + Header + 5] = 2;
		Out.Bytes[First + Header + 6] = 1;
		Out.U32(First + Header + 8, 0x101);
		Out.Bytes[First + Header + 12] = 75;
		Out.U32(Second + Header, 7);
		Out.Bytes[Second + Header + 4] = 100;
		return Out.Bytes;
	}

	std::vector<uint8> RefinedFile(EReleaseId Id, std::string_view Path)
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release)
		{
			Tests::SkipTest("release not found in Games/");
		}
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		TResult<std::vector<uint8>> Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		return std::move(*Bytes);
	}
}

TEST_CASE("The relocatable tables read in either console's form, and a damaged one is refused", "[Formats][RefinedTables]")
{
	for (const EPlatform Platform : {EPlatform::PlayStation3, EPlatform::PlayStation4})
	{
		const std::vector<uint8> Bytes = ExchangeFile(Platform);
		const TResult<FExchangeTable> Table = ReadExchangeTable(Bytes, Platform);
		REQUIRE(Table);
		REQUIRE(Table->Levels.size() == 2);
		REQUIRE(Table->Levels[0].size() == 2);
		CHECK(Table->Levels[0][0] == FExchangeEntry{0xF4, 25, 2, 1});
		CHECK(Table->Levels[0][1].Item == 0x101);
		CHECK(Table->Levels[0][1].Chance == 75);
		CHECK(Table->Levels[1] == std::vector<FExchangeEntry>{{7, 100, 0, 0}});

		CHECK_FALSE(ReadExchangeTable(std::vector<uint8>(Bytes.begin(), Bytes.end() - 1), Platform));
		std::vector<uint8> Miscounted = Bytes;
		Miscounted[Platform == EPlatform::PlayStation3 ? 3 : 0] = 0x40;
		CHECK_FALSE(ReadExchangeTable(Miscounted, Platform));
		// Not the score's three records.
		CHECK_FALSE(ReadScoreTable(Bytes, Platform));
	}
}

TEST_CASE("The small tables read in either console's form", "[Formats][RefinedTables]")
{
	for (const EPlatform Platform : {EPlatform::PlayStation3, EPlatform::PlayStation4})
	{
		FWriter Pairs{std::vector<uint8>(16), Platform == EPlatform::PlayStation3};
		Pairs.U32(0, 250);
		Pairs.U32(4, 253);
		Pairs.U32(8, 0x100);
		Pairs.U32(12, 0x103);
		const auto Upgrades = ReadSecondGameItems(Pairs.Bytes, Platform);
		REQUIRE(Upgrades);
		CHECK(*Upgrades == std::vector<std::pair<uint32, uint32>>{{250, 253}, {0x100, 0x103}});
		CHECK_FALSE(ReadSecondGameItems(std::vector<uint8>(12), Platform));

		FWriter Rounds{std::vector<uint8>(72), Platform == EPlatform::PlayStation3};
		Rounds.U32(64, 2);
		Rounds.U16(68, 50);
		Rounds.U16(70, 7);
		const auto Round = ReadRoundInfo(Rounds.Bytes, Platform);
		REQUIRE(Round);
		REQUIRE(Round->size() == 1);
		CHECK((*Round)[0][8] == FRoundInfoEntry{2, 50, 7});
		CHECK_FALSE(ReadRoundInfo(std::vector<uint8>(70), Platform));

		FWriter Map{std::vector<uint8>(0x20 + 32), Platform == EPlatform::PlayStation3};
		Map.Bytes[0] = 'M';
		Map.Bytes[1] = 'P';
		Map.Bytes[2] = 'D';
		LittleEndian::WriteU32(Map.Bytes, 4, 32);
		LittleEndian::WriteU32(Map.Bytes, 8, 0x20);
		Map.U32(0x10, 1);
		Map.U32(0x20, 5);
		Map.U16(0x24, 2);
		Map.U16(0x26, 1);
		Map.U32(0x28, std::bit_cast<uint32>(-48.0f));
		Map.U16(0x38, 1290);
		const auto Areas = ReadMapAreas(Map.Bytes, Platform);
		REQUIRE(Areas);
		REQUIRE(Areas->size() == 1);
		CHECK((*Areas)[0].Index == 5);
		CHECK((*Areas)[0].TextureIndex == 2);
		CHECK((*Areas)[0].Orientation == 1);
		CHECK((*Areas)[0].Corners[0] == -48.0f);
		CHECK((*Areas)[0].Picture[0] == 1290);
		CHECK_FALSE(ReadMapAreas(std::vector<uint8>(Map.Bytes.begin(), Map.Bytes.end() - 1), Platform));
	}
	const std::vector<uint8> Mandra{0, 1, 15, 1, 0, 0, 0, 1, 20, 2, 3, 50, 0, 0, 0};
	const auto Draws = ReadMandraTable(Mandra);
	REQUIRE(Draws);
	REQUIRE(Draws->size() == 1);
	CHECK((*Draws)[0][3] == FMandraDraw{2, 3, 50});
	CHECK_FALSE(ReadMandraTable(std::vector<uint8>(14)));
}

// Both releases ship the same tables, each in its console's form.
TEST_CASE("Both releases' Refined tables read, and are the same", "[Formats][RefinedTables][GameData]")
{
	const EReleaseId Ids[2] = {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe};
	std::vector<FScoreTable> Scores;
	std::vector<FExchangeTable> Exchanges;
	std::vector<std::vector<std::pair<uint32, uint32>>> Upgrades;
	std::vector<std::vector<std::array<FMandraDraw, 5>>> Mandras;
	std::vector<std::vector<std::array<FRoundInfoEntry, 9>>> Rounds;
	std::vector<std::vector<FMapArea>> Maps;
	for (const EReleaseId Id : Ids)
	{
		const EPlatform Platform = ReleasePlatform(Id);
		TResult<FScoreTable> Score = ReadScoreTable(RefinedFile(Id, "Other/ScoreParam.bin"), Platform);
		REQUIRE(Score);
		Scores.push_back(std::move(*Score));
		TResult<FExchangeTable> Exchange = ReadExchangeTable(RefinedFile(Id, "Other/ExchangeItem.bin"), Platform);
		REQUIRE(Exchange);
		Exchanges.push_back(std::move(*Exchange));
		auto Upgrade = ReadSecondGameItems(RefinedFile(Id, "Other/SecondGameItem.bin"), Platform);
		REQUIRE(Upgrade);
		Upgrades.push_back(std::move(*Upgrade));
		auto Mandra = ReadMandraTable(RefinedFile(Id, "Other/Mandra.mgt"));
		REQUIRE(Mandra);
		Mandras.push_back(std::move(*Mandra));
		auto Round = ReadRoundInfo(RefinedFile(Id, "Other/RoundInfoList.ril"), Platform);
		REQUIRE(Round);
		Rounds.push_back(std::move(*Round));
		auto Map = ReadMapAreas(RefinedFile(Id, "GUI/HD_Maps.mpd"), Platform);
		REQUIRE(Map);
		Maps.push_back(std::move(*Map));
	}
	CHECK(Scores[0] == Scores[1]);
	CHECK(Exchanges[0] == Exchanges[1]);
	CHECK(Upgrades[0] == Upgrades[1]);
	CHECK(Mandras[0] == Mandras[1]);
	CHECK(Rounds[0] == Rounds[1]);
	CHECK(Maps[0] == Maps[1]);

	CHECK(Scores[0].Weights.size() == 10);
	CHECK(Scores[0].Thresholds[0] == std::array<uint32, 4>{1000, 750, 500, 250});
	CHECK(Scores[0].Rewards.size() == 40);
	std::vector<std::size_t> Lists;
	for (const std::vector<FExchangeEntry>& Level : Exchanges[0].Levels)
	{
		Lists.push_back(Level.size());
	}
	CHECK(Lists == std::vector<std::size_t>{4, 4, 7, 6, 6, 8, 6});
	CHECK(Exchanges[0].Levels[0][0] == FExchangeEntry{0xF4, 25, 1, 1});
	CHECK(Upgrades[0].size() == 56);
	CHECK(Upgrades[0][0] == std::pair<uint32, uint32>{250, 253});
	CHECK(Mandras[0].size() == 17);
	CHECK(Rounds[0].size() == 45);
	CHECK(Maps[0].size() == 59);
}

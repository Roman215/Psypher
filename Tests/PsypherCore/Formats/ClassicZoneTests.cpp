#include "Formats/ClassicZone.h"

#include "Formats/ClassicStageScript.h"
#include "Foundation/LittleEndian.h"
#include "Games/GameFiles.h"
#include "Simulation/Classic/ClassicZoneWalk.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <bit>
#include <string>
#include <vector>

using namespace Psypher;

namespace
{
	constexpr std::size_t FirstStage = 0x10 + 0x10 + 0x44 + 0x10, FirstDoor = FirstStage + 0xA4, SecondStage = FirstDoor + 0x20;

	void PutFloat(std::vector<uint8>& Bytes, std::size_t At, float Value) { LittleEndian::WriteU32(Bytes, At, std::bit_cast<uint32>(Value)); }

	void PutShorts(std::vector<uint8>& Bytes, std::size_t At, std::initializer_list<int32> Values)
	{
		for (const int32 Value : Values)
		{
			LittleEndian::WriteU16(Bytes, At, static_cast<uint16>(Value));
			At += 2;
		}
	}

	void PutName(std::vector<uint8>& Bytes, std::size_t At, std::string_view Name) { std::copy(Name.begin(), Name.end(), Bytes.begin() + static_cast<std::ptrdiff_t>(At)); }

	/** A zone of two: its beginning, with a door to the other and one that leads nowhere, and a way out to the world's map. */
	std::vector<uint8> Zone()
	{
		std::vector<uint8> Bytes(SecondStage + 0xA4 + 0x10 + 0x10);
		LittleEndian::WriteU32(Bytes, 0x14, 1);
		PutFloat(Bytes, 0x20 + 0x40, 2.5f);
		LittleEndian::WriteU32(Bytes, 0x64, 1);
		LittleEndian::WriteU32(Bytes, 0x68, 2);

		PutShorts(Bytes, FirstStage, {1, 0, 7, -20, 30, 12});
		PutFloat(Bytes, FirstStage + 0xC, 1.5f);
		LittleEndian::WriteU32(Bytes, FirstStage + 0x14, 2);
		PutName(Bytes, FirstStage + 0x20, "area04.ARD");
		PutName(Bytes, FirstStage + 0x30, "A1_3_S1.SSB");
		LittleEndian::WriteU32(Bytes, FirstStage + 0x60, 0x13);
		PutShorts(Bytes, FirstStage + 0x64, {67, 47, 5, 29, -1});
		PutShorts(Bytes, FirstStage + 0x7C, {1, 2, 3, 4, 5});
		for (uint8 Index = 0; Index < 5; ++Index) { Bytes[FirstStage + 0x88 + Index] = static_cast<uint8>(Index + 1); }
		PutShorts(Bytes, FirstStage + 0x90, {3, 5, 12});
		PutFloat(Bytes, FirstDoor, 2.5f);
		PutShorts(Bytes, FirstDoor + 4, {4, 1, 0, 100, 200});
		Bytes[FirstDoor + 0xE] = 2;
		Bytes[FirstDoor + 0xF] = 0x76;
		PutFloat(Bytes, FirstDoor + 0x10, 1.0f);
		PutShorts(Bytes, FirstDoor + 0x14, {-1, -1, 1, -5, 6});

		PutShorts(Bytes, SecondStage, {1, 2, 4, 0, 0, 10});
		LittleEndian::WriteU32(Bytes, SecondStage + 0x14, 1);
		PutName(Bytes, SecondStage + 0x20, "\x9F\x80.ARD");
		PutShorts(Bytes, SecondStage + 0xA4 + 4, {7, 0, 1, 0, 0});
		LittleEndian::WriteU32(Bytes, SecondStage + 0xA4 + 0x10, 0xFFFF);
		return Bytes;
	}
}

TEST_CASE("A zone's stages and their doors read", "[Formats][ClassicZone]")
{
	const TResult<FClassicZone> Read = ReadClassicZone(Zone());
	REQUIRE(Read);
	CHECK(Read->Level == 2.5f);
	REQUIRE(Read->Stages.size() == 2);
	const FZoneStage& First = Read->Stages[0];
	CHECK(First.Way == FZoneStage::EWay::Stage);
	CHECK(First.Number == 7);
	CHECK(First.OnMap == std::array<int16, 2>{-20, 30});
	CHECK(First.Size == 12);
	CHECK(First.Angle == 1.5f);
	CHECK(First.Area == "area04.ARD");
	CHECK(First.Script == "A1_3_S1.SSB");
	CHECK(First.Flags == 0x13);
	CHECK(First.Rewards[1].Item == 47);
	CHECK(First.Rewards[1].Count == 2);
	CHECK(First.Rewards[4].Item == -1);
	CHECK(First.Rewards[4].Grade == 5);
	CHECK(First.Kind == 3);
	CHECK(First.Hardness == 5);
	CHECK(First.Mandragoras == 12);
	REQUIRE(First.Doors.size() == 2);
	CHECK(First.Doors[0].X == 1500.0f);
	REQUIRE(First.Doors[0].To);
	CHECK(First.Doors[0].To->Stage == 4);
	CHECK(First.Doors[0].To->Door == 1);
	CHECK(First.Doors[0].Side == EZoneDoorSide::Right);
	CHECK(First.Doors[0].OnMap == std::array<int16, 2>{100, 200});
	CHECK_FALSE(First.Doors[1].To);
	CHECK(First.Doors[1].Number == 1);

	const FZoneStage& Second = Read->Stages[1];
	CHECK(Second.Way == FZoneStage::EWay::WorldMap);
	CHECK(Second.Area.empty());
	CHECK(Read->Find(4) == &Second);
	CHECK(Read->Find(5) == nullptr);
	CHECK(Read->Beginning() == &First);
}

TEST_CASE("A zone that does not hold together is an error", "[Formats][ClassicZone]")
{
	const std::vector<uint8> Good = Zone();
	REQUIRE(ReadClassicZone(Good));
	for (const std::size_t Size : {std::size_t{4}, std::size_t{0x30}, FirstStage + 8, FirstDoor + 4, Good.size() - 1})
	{
		CHECK_FALSE(ReadClassicZone(std::span(Good).first(Size)));
	}
	const auto With = [&Good](std::size_t At, uint8 Byte)
	{
		std::vector<uint8> Bytes = Good;
		Bytes[At] = Byte;
		return ReadClassicZone(Bytes);
	};
	CHECK_FALSE(With(0x64, 2));
	CHECK_FALSE(With(FirstStage + 2, 1));
	CHECK_FALSE(With(FirstStage + 0x17, 0x7F));
	CHECK_FALSE(With(FirstStage + 0x60, 0));
	CHECK_FALSE(With(FirstDoor + 4, 5));
	CHECK_FALSE(With(FirstDoor + 6, 3));
	CHECK_FALSE(With(FirstDoor + 0xE, 4));
}

// The expected digest is of the game's own files, read another way; both releases hold the same.
TEST_CASE("Every zone of the game reads", "[Formats][ClassicZone][GameData]")
{
	std::vector<std::string> Names;
	for (const char Book : std::string_view("ABCDE"))
	{
		Names.push_back(std::string{Book, '0'} + "_3S");
		for (char Chapter = '1'; Chapter <= '7'; ++Chapter)
		{
			Names.push_back(std::string{Book, Chapter} + "_1H");
			Names.push_back(std::string{Book, Chapter} + "_3S");
		}
	}
	for (char Battle = '1'; Battle <= '5'; ++Battle) { Names.push_back(std::string{'F', Battle} + "_2S"); }
	for (const char* Name : {"AR2_3S_A", "AR2_3S_B", "AR3_3S_A", "AR5_3S_A", "AR6_3S_A", "BR1_3S_A", "BR3_3S_A", "BR4_3S_A", "BR6_3S_A",
		"CR1_3S_A", "CR1_3S_B", "CR3_3S_A", "CR4_3S_A", "CR5_3S_A", "CR6_3S_A", "DR3_3S_A", "DR3_3S_B", "DR3_3S_C", "DR5_3S_A", "DR6_3S_A",
		"ER1_3S_A", "ER2_3S_A", "ER4_3S_A", "ER5_3S_A", "ER6_3S_A", "Z_area01", "Z_area01_entrance", "Z_area02", "Z_area03", "Z_area04_north",
		"Z_area04_south", "Z_area05", "Z_area06", "Z_area06_b", "Z_area07", "Z_area08", "pookatown", "savezone"})
	{
		Names.emplace_back(Name);
	}
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release) { Tests::SkipTest("release not found in Games/"); }
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Classic));
		Tests::FOutcome Out;
		const auto Float = [&Out](float Value) { Out.U32(std::bit_cast<uint32>(Value)); };
		const auto Short = [&Out](int32 Value) { Out.U16(static_cast<uint16>(Value)); };
		const auto Name = [&Out](const std::string& Text)
		{
			Out.U8(static_cast<uint32>(Text.size()));
			for (const char Letter : Text) { Out.U8(static_cast<uint8>(Letter)); }
		};
		for (const std::string& File : Names)
		{
			const TResult<std::vector<uint8>> Bytes = Files->Read(File + ".ZLD");
			REQUIRE(Bytes);
			const TResult<FClassicZone> Read = ReadClassicZone(*Bytes);
			REQUIRE(Read);
			// The zones of a chapter's battles can be mastered: each battle that counts is one whose winning is kept.
			Simulation::FClassicZonePlace Best;
			Best.Best = ~0u;
			const bool bBattles = File.ends_with("_3S") && File[1] != '0';
			if (bBattles)
			{
				INFO(File);
				CHECK(Simulation::FClassicZoneWalk(*Read, Best).IsMastered());
			}
			Float(Read->Level);
			for (const FZoneStage& Stage : Read->Stages)
			{
				for (const int32 Value : {static_cast<int32>(Stage.Way), Stage.Number, static_cast<int32>(Stage.OnMap[0]),
					static_cast<int32>(Stage.OnMap[1]), Stage.Size}) { Short(Value); }
				Float(Stage.Angle);
				if (!Stage.Script.empty())
				{
					INFO(File << " " << Stage.Script);
					const TResult<std::vector<uint8>> Script = Files->Read(Stage.Script);
					REQUIRE(Script);
					const TResult<FClassicStageScript> Told = ReadClassicStageScript(*Script);
					REQUIRE(Told);
					const bool bRanked = std::ranges::any_of(Told->Commands, [](const FStageCommand& Each) { return Each.Code == StageCommands::EndBattle; });
					if (bBattles && Simulation::FClassicZoneWalk::IsOnMap(Stage) && Stage.Kind <= ZoneStageKinds::MiddleBoss) { CHECK(bRanked); }
				}
				Name(Stage.Area);
				Name(Stage.Script);
				Out.U32(Stage.Flags);
				for (const FZoneStage::FReward& Reward : Stage.Rewards)
				{
					Short(Reward.Item);
					Short(Reward.Count);
					Out.U8(Reward.Grade);
				}
				Short(Stage.Kind);
				Short(Stage.Hardness);
				Out.U8(static_cast<uint32>(Stage.Doors.size()));
				for (const FZoneDoor& Door : Stage.Doors)
				{
					Float(Door.X);
					Short(Door.To ? Door.To->Stage : -1);
					Short(Door.To ? Door.To->Door : -1);
					for (const int32 Value : {Door.Number, static_cast<int32>(Door.OnMap[0]), static_cast<int32>(Door.OnMap[1])}) { Short(Value); }
					Out.U8(static_cast<uint32>(Door.Side));
				}
			}
		}
		CHECK(Out.Digest() == "7bad96a8a9af5e37");
	}
}

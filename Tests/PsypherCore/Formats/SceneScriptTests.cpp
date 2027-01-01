#include "Formats/BalloonLayouts.h"
#include "Formats/MessageSheet.h"
#include "Formats/SceneScript.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <bit>
#include <cstring>
#include <string>
#include <vector>

using namespace Psypher;

namespace
{
	void Put(std::vector<uint8>& Bytes, std::size_t At, std::string_view Text)
	{
		std::memcpy(Bytes.data() + At, Text.data(), Text.size());
	}

	void PutFloat(std::vector<uint8>& Bytes, std::size_t At, float Value)
	{
		LittleEndian::WriteU32(Bytes, At, std::bit_cast<uint32>(Value));
	}

	std::vector<uint8> Key(uint8 Kind, uint16 Start, uint16 Length, std::string_view Command)
	{
		std::vector<uint8> Bytes(0x80);
		Bytes[0] = Kind;
		LittleEndian::WriteU16(Bytes, 2, Start);
		LittleEndian::WriteU16(Bytes, 4, Length);
		LittleEndian::WriteU16(Bytes, 6, 0xFFFF);
		LittleEndian::WriteU16(Bytes, 0xA, 0x81);
		LittleEndian::WriteU16(Bytes, 0xC, 0xD200);
		for (std::size_t Index = 0; Index < 4; ++Index)
		{
			PutFloat(Bytes, 0x10 + Index * 4, 1.5f * static_cast<float>(Index + 1));
			LittleEndian::WriteU32(Bytes, 0x30 + Index * 4, static_cast<uint32>(-static_cast<int32>(Index)));
		}
		Put(Bytes, 0x20, Command);
		Put(Bytes, 0x40, "TALK_A");
		Put(Bytes, 0x58, "IDLE_A");
		return Bytes;
	}

	std::vector<uint8> Track(std::string_view Actor, const std::vector<std::vector<uint8>>& Keys)
	{
		std::vector<uint8> Bytes(0x40);
		Put(Bytes, 0, "ODBT");
		LittleEndian::WriteU32(Bytes, 8, static_cast<uint32>(0x40 + 0x80 * Keys.size()));
		LittleEndian::WriteU16(Bytes, 0x10, static_cast<uint16>(Keys.size()));
		Bytes[0x13] = 1;
		Bytes[0x14] = 225;
		Bytes[0x17] = 255;
		PutFloat(Bytes, 0x18, 340.0f);
		PutFloat(Bytes, 0x1C, 142.0f);
		Bytes[0x20] = 3;
		Bytes[0x21] = 0xFE;
		Put(Bytes, 0x28, Actor);
		for (const std::vector<uint8>& Key : Keys)
		{
			Bytes.insert(Bytes.end(), Key.begin(), Key.end());
		}
		return Bytes;
	}

	/** A one-page script of the given tracks, laid out as the game's files are, with its end chunk. */
	std::vector<uint8> Script(const std::vector<std::vector<uint8>>& Tracks)
	{
		std::vector<uint8> Body;
		for (const std::vector<uint8>& Track : Tracks)
		{
			Body.insert(Body.end(), Track.begin(), Track.end());
		}
		std::vector<uint8> Page(0x30);
		Put(Page, 0, "ODBP");
		LittleEndian::WriteU32(Page, 4, static_cast<uint32>(Body.size()));
		LittleEndian::WriteU32(Page, 8, 0x30);
		LittleEndian::WriteU16(Page, 0xC, static_cast<uint16>(Tracks.size()));
		Page[0x10] = static_cast<uint8>(Tracks.size());
		Page[0x11] = 3;
		LittleEndian::WriteU16(Page, 0x12, 878);
		PutFloat(Page, 0x18, 0.9f);
		Page[0x1F] = 128;
		LittleEndian::WriteU32(Page, 0x20, 5);
		Page.insert(Page.end(), Body.begin(), Body.end());
		std::vector<uint8> Bytes(0x20);
		Put(Bytes, 0, "ODB0");
		LittleEndian::WriteU32(Bytes, 4, static_cast<uint32>(Page.size()));
		LittleEndian::WriteU32(Bytes, 8, 0x20);
		LittleEndian::WriteU16(Bytes, 0xC, 1);
		Bytes.insert(Bytes.end(), Page.begin(), Page.end());
		const uint8 End[16] = {'F', 'E', 'O', 'C', 0, 0, 0, 0, 0x10, 0, 0, 0, 0, 0, 0, 0};
		Bytes.insert(Bytes.end(), std::begin(End), std::end(End));
		return Bytes;
	}

	void DigestName(Tests::FOutcome& Out, const std::string& Text)
	{
		Out.U8(static_cast<uint32>(Text.size()));
		for (const char Letter : Text)
		{
			Out.U8(static_cast<uint8>(Letter));
		}
	}

	/** Every value the reader keeps, little-endian page by page, track by track, key by key (names as a length byte
	 * and their bytes), digested as the expected digests of the game's files were made. */
	std::string SceneDigest(const FSceneScript& Script)
	{
		Tests::FOutcome Out;
		Out.U8(static_cast<uint32>(Script.Pages.size()));
		for (const FScenePage& Page : Script.Pages)
		{
			Out.U8(Page.Flags);
			Out.U16(Page.Length);
			Out.U32(std::bit_cast<uint32>(Page.Zoom));
			for (const uint8 Channel : Page.Tint)
			{
				Out.U8(Channel);
			}
			Out.U32(static_cast<uint32>(Page.Sound));
			Out.U8(static_cast<uint32>(Page.Tracks.size()));
			for (const FSceneTrack& Track : Page.Tracks)
			{
				DigestName(Out, Track.Actor);
				Out.U8(Track.Flags);
				for (const uint8 Channel : Track.Colour)
				{
					Out.U8(Channel);
				}
				Out.U32(std::bit_cast<uint32>(Track.X));
				Out.U32(std::bit_cast<uint32>(Track.Y));
				Out.U8(Track.Layer);
				Out.U8(static_cast<uint8>(Track.Slot));
				Out.U16(static_cast<uint32>(Track.Keys.size()));
				for (const FSceneKey& Key : Track.Keys)
				{
					Out.U8(static_cast<uint8>(Key.Kind));
					Out.U16(Key.Start);
					Out.U16(Key.Length);
					Out.U16(static_cast<uint16>(Key.Message));
					Out.U16(Key.Flags);
					Out.U16(Key.Options);
					Out.U16(Key.Fields);
					for (const float Value : Key.Values)
					{
						Out.U32(std::bit_cast<uint32>(Value));
					}
					for (const int32 Value : Key.Integers)
					{
						Out.U32(static_cast<uint32>(Value));
					}
					DigestName(Out, Key.Command);
					DigestName(Out, Key.Animation);
					DigestName(Out, Key.NextAnimation);
				}
			}
		}
		return Out.Digest();
	}
}

TEST_CASE("A scene script's every field reads", "[Formats][SceneScript]")
{
	const TResult<FSceneScript> Read =
		ReadSceneScript(Script({Track("dramaman", {}), Track("dwarfA", {Key(2, 0, 391, ""), Key(12, 1, 1, "TALK_START")})}));
	REQUIRE(Read);
	REQUIRE(Read->Pages.size() == 1);
	const FScenePage& Page = Read->Pages[0];
	CHECK(Page.Flags == 3);
	CHECK(Page.Length == 878);
	CHECK(Page.Zoom == 0.9f);
	CHECK(Page.Tint[3] == 128);
	CHECK(Page.Sound == 5);
	REQUIRE(Page.Tracks.size() == 2);
	CHECK(Page.Tracks[0].Actor == "dramaman");
	CHECK(Page.Tracks[0].Keys.empty());

	const FSceneTrack& Dwarf = Page.Tracks[1];
	CHECK(Dwarf.Actor == "dwarfA");
	CHECK(Dwarf.Flags == 1);
	CHECK(Dwarf.Colour == std::array<uint8, 4>{225, 0, 0, 255});
	CHECK(Dwarf.X == 340.0f);
	CHECK(Dwarf.Y == 142.0f);
	CHECK(Dwarf.Layer == 3);
	CHECK(Dwarf.Slot == -2);
	REQUIRE(Dwarf.Keys.size() == 2);
	CHECK(Dwarf.Keys[0].Kind == ESceneKeyKind::Balloon);
	CHECK(Dwarf.Keys[0].Length == 391);

	const FSceneKey& Talk = Dwarf.Keys[1];
	CHECK(Talk.Kind == ESceneKeyKind::Command);
	CHECK(Talk.Start == 1);
	CHECK(Talk.Message == -1);
	CHECK(Talk.Options == 0x81);
	CHECK(Talk.Fields == 0xD200);
	CHECK(Talk.Values == std::array<float, 4>{1.5f, 3.0f, 4.5f, 6.0f});
	CHECK(Talk.Integers == std::array<int32, 4>{0, -1, -2, -3});
	CHECK(Talk.Command == "TALK_START");
	CHECK(Talk.Animation == "TALK_A");
	CHECK(Talk.NextAnimation == "IDLE_A");
}

TEST_CASE("A damaged or foreign scene script is refused", "[Formats][SceneScript]")
{
	const std::vector<uint8> Good = Script({Track("actor", {Key(1, 0, 10, "")})});
	REQUIRE(ReadSceneScript(Good));

	std::vector<uint8> Foreign = Good;
	Foreign[0] = 'X';
	CHECK_FALSE(ReadSceneScript(Foreign));

	std::vector<uint8> Pages = Good;
	LittleEndian::WriteU32(Pages, 4, 0x10000);
	CHECK_FALSE(ReadSceneScript(Pages));

	std::vector<uint8> NotAPage = Good;
	Put(NotAPage, 0x20, "ODBT");
	CHECK_FALSE(ReadSceneScript(NotAPage));

	std::vector<uint8> Keys = Good;
	LittleEndian::WriteU16(Keys, 0x50 + 0x10, 2);
	CHECK_FALSE(ReadSceneScript(Keys));

	std::vector<uint8> Tracks = Good;
	Tracks[0x30] = 2;
	CHECK_FALSE(ReadSceneScript(Tracks));

	for (const std::size_t At : {0x20u, 0x50u})
	{
		auto Short = Good;
		Short.resize(At + 0x10);
		LittleEndian::WriteU32(Short, 4, static_cast<uint32>(Short.size() - 0x20));
		if (At == 0x50) { LittleEndian::WriteU32(Short, 0x24, 0x10); }
		LittleEndian::WriteU32(Short, At + 4, 0);
		LittleEndian::WriteU32(Short, At + 8, 0x10);
		CHECK_FALSE(ReadSceneScript(Short));
	}

	CHECK_FALSE(ReadSceneScript(std::vector<uint8>(Good.begin(), Good.begin() + 0x40)));
}

TEST_CASE("The balloons' layouts read in both consoles' forms", "[Formats][SceneScript]")
{
	for (const EPlatform Platform : {EPlatform::PlayStation3, EPlatform::PlayStation4})
	{
		const bool bBig = Platform == EPlatform::PlayStation3;
		const std::size_t Width = bBig ? 4 : 8;
		const auto WriteU32 = [bBig](std::vector<uint8>& Bytes, std::size_t At, uint32 Value)
		{
			bBig ? BigEndian::WriteU32(Bytes, At, Value) : LittleEndian::WriteU32(Bytes, At, Value);
		};
		const auto WriteU16 = [bBig](std::vector<uint8>& Bytes, std::size_t At, uint16 Value)
		{
			bBig ? BigEndian::WriteU16(Bytes, At, Value) : LittleEndian::WriteU16(Bytes, At, Value);
		};
		const std::size_t Record = 8 + Width;
		std::vector<uint8> Bytes(Record + 12 + 4 + Width + 2 * 8);
		WriteU32(Bytes, 0, 1);
		WriteU32(Bytes, 8, static_cast<uint32>(Record));
		Put(Bytes, Record, "COR1");
		WriteU32(Bytes, Record + 12, 2);
		const std::size_t First = Record + 16 + Width;
		WriteU16(Bytes, First, 300);
		WriteU16(Bytes, First + 8, 125);
		WriteU16(Bytes, First + 10, 2);
		WriteU16(Bytes, First + 12, 1000);
		WriteU16(Bytes, First + 14, static_cast<uint16>(-5));

		const TResult<FBalloonLayouts> Layouts = ReadBalloonLayouts(Bytes, Platform);
		REQUIRE(Layouts);
		REQUIRE(Layouts->Sheets.count("COR1") == 1);
		const std::vector<FBalloonLayout>& Sheet = Layouts->Sheets.at("COR1");
		REQUIRE(Sheet.size() == 2);
		CHECK(Sheet[0].Width == 300);
		CHECK(Sheet[1].Width == 125);
		CHECK(Sheet[1].Raise == 2);
		CHECK(Sheet[1].Across == 1000);
		CHECK(Sheet[1].Down == -5);

		CHECK_FALSE(ReadBalloonLayouts(std::vector<uint8>(Bytes.begin(), Bytes.end() - 1), Platform));
		std::vector<uint8> Table = Bytes;
		WriteU32(Table, 0, 0x10000);
		CHECK_FALSE(ReadBalloonLayouts(Table, Platform));
	}
}

TEST_CASE("A Classic message sheet reads, and a damaged one is refused", "[Formats][MessageSheet]")
{
	std::vector<uint8> Bytes(0x40);
	LittleEndian::WriteU32(Bytes, 0x10, 3);
	const std::string Strings("\0Two\nlines\0What!?\0", 18);
	Bytes.insert(Bytes.end(), Strings.begin(), Strings.end());
	const TResult<FMessageSheet> Sheet = ReadClassicMessageSheet(Bytes);
	REQUIRE(Sheet);
	CHECK(Sheet->Messages == std::vector<std::string>{"", "Two\nlines", "What!?"});

	CHECK_FALSE(ReadClassicMessageSheet(std::vector<uint8>(Bytes.begin(), Bytes.end() - 1)));
	CHECK_FALSE(ReadClassicMessageSheet(std::vector<uint8>(Bytes.begin(), Bytes.begin() + 0x20)));
}

namespace
{
	std::vector<uint8> ModeFile(EReleaseId Id, EArchiveSet Mode, std::string_view Path)
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release)
		{
			Tests::SkipTest("release not found in Games/");
		}
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(Mode));
		TResult<std::vector<uint8>> Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		return std::move(*Bytes);
	}

	std::string SceneDigestOf(EReleaseId Id, EArchiveSet Mode, std::string_view Path)
	{
		const TResult<FSceneScript> Script = ReadSceneScript(ModeFile(Id, Mode, Path));
		REQUIRE(Script);
		return SceneDigest(*Script);
	}
}

// The expected digests are of the game's own files; most scenes are the same in both releases, a few of the English
// voice's timed apart.
TEST_CASE("Both releases' scenes, their lines and their balloons read", "[Formats][SceneScript][GameData]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		CHECK(SceneDigestOf(Id, EArchiveSet::Refined, "EventTxt/A1_1_1.ODB") == "15b79818963f268e");
		CHECK(SceneDigestOf(Id, EArchiveSet::Classic, "A1_6_1.ODB") == "5fecc8b9132985fd");

		const TResult<FMessageSheet> Lines = ReadClassicMessageSheet(ModeFile(Id, EArchiveSet::Classic, "A1_1.txt"));
		REQUIRE(Lines);
		REQUIRE(Lines->Messages.size() == 34);
		CHECK(Lines->Messages[3] == "What!?");

		const TResult<FBalloonLayouts> Classic =
			ReadBalloonLayouts(ModeFile(Id, EArchiveSet::Classic, "EventMsgInfo.bin"), ReleasePlatform(Id));
		REQUIRE(Classic);
		CHECK(Classic->Sheets.size() == 241);
		REQUIRE(Classic->Sheets.at("A1_1").size() == 34);
		CHECK(Classic->Sheets.at("A1_1")[0].Width == 252);
		CHECK(Classic->Sheets.at("A1_1")[0].Raise == 1);

		const TResult<FBalloonLayouts> Refined =
			ReadBalloonLayouts(ModeFile(Id, EArchiveSet::Refined, "Other/EventMsgInfo_RE.bin"), ReleasePlatform(Id));
		REQUIRE(Refined);
		CHECK(Refined->Sheets.size() == 72);
		CHECK(Refined->Sheets.at("COMMON")[0].Width == 300);
	}
	CHECK(SceneDigestOf(EReleaseId::PlayStation3America, EArchiveSet::Refined, "EventTxt/US_C3_1_4.ODB") ==
		"735f5080c19c63a5");
	CHECK(SceneDigestOf(EReleaseId::PlayStation4Europe, EArchiveSet::Refined, "EventTxt/US_C3_1_4.ODB") ==
		"5439e09d83fa2078");
}

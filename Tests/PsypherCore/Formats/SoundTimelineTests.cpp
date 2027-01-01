#include "Formats/SoundTimeline.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <string_view>
#include <vector>

using namespace Psypher;

namespace
{
	/** A timeline of three animations (none, one sequence of two cues, two sequences of a cue each), in either order. */
	std::vector<uint8> TimelineFile(bool bBigEndian)
	{
		std::vector<uint8> Bytes(0x78 + 3 * 4 + 3 * 4 + 4 * 16);
		const auto U16 = [&](std::size_t At, uint16 Value)
		{ bBigEndian ? BigEndian::WriteU16(Bytes, At, Value) : LittleEndian::WriteU16(Bytes, At, Value); };
		const auto U32 = [&](std::size_t At, uint32 Value)
		{ bBigEndian ? BigEndian::WriteU32(Bytes, At, Value) : LittleEndian::WriteU32(Bytes, At, Value); };
		std::copy_n("OTBM", 4, Bytes.begin());
		LittleEndian::WriteU32(Bytes, 4, static_cast<uint32>(Bytes.size() - 0x78));
		LittleEndian::WriteU32(Bytes, 8, 0x78);
		std::copy_n("REHD_ALICE.MBS", 14, Bytes.begin() + 0x10);
		Bytes[0x50] = bBigEndian ? 1 : 0;
		U16(0x54, 5);
		U16(0x56, 3);
		U16(0x58, 3);
		U16(0x5A, 4);
		for (const auto& [Slot, Offset] : {std::pair{0x60, 0x78}, std::pair{0x68, 0x84}, std::pair{0x70, 0x90}})
		{
			bBigEndian ? BigEndian::WriteU32(Bytes, Slot, Offset) : LittleEndian::WriteU32(Bytes, Slot, Offset);
		}
		const uint16 Animations[3][2] = {{0, 0}, {0, 1}, {1, 2}};
		const uint16 Sequences[3][3] = {{0, 2, 1}, {2, 1, 0}, {3, 1, 2}};
		for (std::size_t Index = 0; Index < 3; ++Index)
		{
			U16(0x78 + 4 * Index, Animations[Index][0]);
			Bytes[0x78 + 4 * Index + 2] = static_cast<uint8>(Animations[Index][1]);
			U16(0x84 + 4 * Index, Sequences[Index][0]);
			Bytes[0x84 + 4 * Index + 2] = static_cast<uint8>(Sequences[Index][1]);
			Bytes[0x84 + 4 * Index + 3] = static_cast<uint8>(Sequences[Index][2]);
		}
		const FSoundCue Cues[4] = {{6, 0, 90, 232, 0, 0, 0}, {264, 1, 70, 232, 4, 0, 0}, {2, 0, 100, 160419, 0, -12, 30},
			{8, 0, 0, 7, 1, 5, 0}};
		for (std::size_t Index = 0; Index < 4; ++Index)
		{
			const std::size_t At = 0x90 + 16 * Index;
			U16(At, Cues[Index].Step);
			Bytes[At + 2] = Cues[Index].Action;
			Bytes[At + 3] = Cues[Index].Level;
			U32(At + 4, Cues[Index].Sound);
			Bytes[At + 8] = Cues[Index].Flags;
			U16(At + 12, static_cast<uint16>(Cues[Index].OffsetX));
			U16(At + 14, static_cast<uint16>(Cues[Index].OffsetY));
		}
		return Bytes;
	}

	/** Every value the reader keeps, as the expected digests of the game's files were made: little-endian, the sprite
	 * file's name, then each animation's tracks, each its sequence and cues. */
	std::string TimelineDigest(const FSoundTimeline& Timeline)
	{
		Tests::FOutcome Out;
		Out.U16(static_cast<uint32>(Timeline.SpriteFile.size()));
		for (const char Letter : Timeline.SpriteFile)
		{
			Out.U8(static_cast<uint8>(Letter));
		}
		Out.U16(static_cast<uint32>(Timeline.Animations.size()));
		for (const std::vector<FSoundCueTrack>& Tracks : Timeline.Animations)
		{
			Out.U8(static_cast<uint32>(Tracks.size()));
			for (const FSoundCueTrack& Track : Tracks)
			{
				Out.U8(Track.Sequence);
				Out.U8(static_cast<uint32>(Track.Cues.size()));
				for (const FSoundCue& Cue : Track.Cues)
				{
					Out.U16(Cue.Step);
					Out.U8(Cue.Action);
					Out.U8(Cue.Level);
					Out.U32(Cue.Sound);
					Out.U8(Cue.Flags);
					Out.U16(static_cast<uint16>(Cue.OffsetX));
					Out.U16(static_cast<uint16>(Cue.OffsetY));
				}
			}
		}
		return Out.Digest();
	}
}

TEST_CASE("A sound timeline reads in either byte order, the one its file names", "[Formats][SoundTimeline]")
{
	for (const bool bBigEndian : {true, false})
	{
		const TResult<FSoundTimeline> Timeline = ReadSoundTimeline(TimelineFile(bBigEndian));
		REQUIRE(Timeline);
		CHECK(Timeline->SpriteFile == "REHD_ALICE.MBS");
		REQUIRE(Timeline->Animations.size() == 3);
		CHECK(Timeline->Animations[0].empty());
		REQUIRE(Timeline->Animations[1].size() == 1);
		CHECK(Timeline->Animations[1][0].Sequence == 1);
		CHECK(Timeline->Animations[1][0].Cues ==
			std::vector<FSoundCue>{{6, 0, 90, 232, 0, 0, 0}, {264, 1, 70, 232, 4, 0, 0}});
		REQUIRE(Timeline->Animations[2].size() == 2);
		CHECK(Timeline->Animations[2][1].Sequence == 2);
		CHECK(Timeline->Animations[2][0].Cues == std::vector<FSoundCue>{{2, 0, 100, 160419, 0, -12, 30}});
		CHECK(Timeline->Animations[2][1].Cues == std::vector<FSoundCue>{{8, 0, 0, 7, 1, 5, 0}});
	}
}

TEST_CASE("A damaged sound timeline is refused", "[Formats][SoundTimeline]")
{
	const std::vector<uint8> Good = TimelineFile(false);
	REQUIRE(ReadSoundTimeline(Good));
	CHECK_FALSE(ReadSoundTimeline(std::span(Good).first(Good.size() - 1)));
	std::vector<uint8> Foreign = Good;
	Foreign[0] = 'X';
	CHECK_FALSE(ReadSoundTimeline(Foreign));
	std::vector<uint8> Crowded = Good;
	LittleEndian::WriteU16(Crowded, 0x56, 9);
	CHECK_FALSE(ReadSoundTimeline(Crowded));
	std::vector<uint8> Overrun = Good;
	Overrun[0x78 + 4 + 2] = 9;
	CHECK_FALSE(ReadSoundTimeline(Overrun));
	std::vector<uint8> CuesOverrun = Good;
	CuesOverrun[0x84 + 2] = 9;
	CHECK_FALSE(ReadSoundTimeline(CuesOverrun));
}

namespace
{
	std::string TimelineDigestOf(EReleaseId Id, std::string_view Path)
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
		const TResult<FSoundTimeline> Timeline = ReadSoundTimeline(*Bytes);
		REQUIRE(Timeline);
		return TimelineDigest(*Timeline);
	}
}

// The expected digests are of the game's own files, the same in both releases.
TEST_CASE("Both releases' sound timelines read alike", "[Formats][SoundTimeline][GameData]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		CHECK(TimelineDigestOf(Id, "OTM/Alice.otm") == "0975a5deef455c1a");
		CHECK(TimelineDigestOf(Id, "OTM/Velbet.otm") == "6402ff65dedab931");
		CHECK(TimelineDigestOf(Id, "OTM/Interface.otm") == "cc55d3d1a5757865");
	}
}

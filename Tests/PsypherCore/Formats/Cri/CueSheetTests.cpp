#include "Formats/Cri/CueSheet.h"

#include "Formats/Cri/HcaHeader.h"
#include "Foundation/LittleEndian.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/Outcome.h"
#include "Support/SoundBanks.h"

#include <catch_amalgamated.hpp>

#include <map>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;

TEST_CASE("An AFS2 archive's waves start at their offsets rounded up to its alignment", "[Formats][Cri][Afs2]")
{
	std::vector<uint8> Bytes(0x10 + 3 * 2 + 4 * 4);
	std::copy_n("AFS2", 4, Bytes.begin());
	Bytes[4] = 1;
	Bytes[5] = 4;
	Bytes[6] = 2;
	LittleEndian::WriteU32(Bytes, 8, 3);
	LittleEndian::WriteU16(Bytes, 12, 0x20);
	const uint16 Ids[3] = {4, 9, 10};
	const uint32 Offsets[4] = {0x26, 0x51, 0x60, 0x75};
	for (std::size_t Index = 0; Index < 3; ++Index)
	{
		LittleEndian::WriteU16(Bytes, 0x10 + 2 * Index, Ids[Index]);
	}
	for (std::size_t Index = 0; Index < 4; ++Index)
	{
		LittleEndian::WriteU32(Bytes, 0x16 + 4 * Index, Offsets[Index]);
	}
	const TResult<FAfs2Archive> Archive = FAfs2Archive::Parse(Bytes);
	REQUIRE(Archive);
	CHECK(Archive->Alignment() == 0x20);
	CHECK(Archive->Waves() == std::vector<FAfs2Wave>{{4, 0x40, 0x51}, {9, 0x60, 0x60}, {10, 0x60, 0x75}});
	REQUIRE(Archive->Find(9));
	CHECK(Archive->Find(9)->Start == 0x60);
	CHECK_FALSE(Archive->Find(5));

	CHECK_FALSE(FAfs2Archive::Parse(std::span(Bytes).first(Bytes.size() - 1)));
	std::vector<uint8> Backwards = Bytes;
	LittleEndian::WriteU32(Backwards, 0x16 + 4, 0x30);
	CHECK_FALSE(FAfs2Archive::Parse(Backwards));
}

TEST_CASE("A command list reads as records of a code, a size and its bytes", "[Formats][Cri][CueSheet]")
{
	const uint8 List[] = {0x07, 0xD0, 0x04, 0x00, 0x02, 0x00, 0x05, 0x07, 0xD1, 0x04, 0x00, 0x00, 0x23, 0x43, 0x00, 0x00};
	const TResult<std::vector<FCueCommand>> Commands = FCueSheet::Commands(List);
	REQUIRE(Commands);
	REQUIRE(Commands->size() == 2);
	CHECK((*Commands)[0].Code == 2000);
	CHECK((*Commands)[0].Bytes.size() == 4);
	CHECK((*Commands)[1].Code == 2001);
	CHECK((*Commands)[1].Bytes[3] == 0x43);
	CHECK_FALSE(FCueSheet::Commands(std::span(List).first(12)));
}

namespace
{
	/** Every value the reader keeps, little-endian, in the order the expected digests of the game's banks were made. */
	std::string SheetDigest(const FCueSheet& Sheet)
	{
		Tests::FOutcome Out;
		const auto Listed = [&](const std::vector<uint16>& Values)
		{
			Out.U16(static_cast<uint32>(Values.size()));
			for (const uint16 Value : Values)
			{
				Out.U16(Value);
			}
		};
		const auto Text = [&](const std::string& Value)
		{
			for (const char Letter : Value)
			{
				Out.U8(static_cast<uint8>(Letter));
			}
			Out.U8(0);
		};
		Text(Sheet.Name());
		Out.U32(Sheet.Version());
		for (const FCue& Cue : Sheet.Cues())
		{
			Out.U32(Cue.Id);
			Out.U8(static_cast<uint8>(Cue.Reference));
			Out.U16(Cue.ReferenceIndex);
			Out.U32(Cue.Length);
			Text(Cue.Name);
			Text(Cue.UserData);
		}
		for (const FCueSequence& Sequence : Sheet.Sequences())
		{
			Out.U16(static_cast<uint32>(Sequence.Tracks.size()));
			Out.U16(Sequence.Command);
			Out.U8(Sequence.Type);
			for (const uint16 Track : Sequence.Tracks)
			{
				Out.U16(Track);
			}
			Out.U16(static_cast<uint32>(Sequence.TrackWeights.size()));
			for (const uint16 Weight : Sequence.TrackWeights)
			{
				Out.U16(Weight);
			}
			Listed(Sequence.LocalAisacs);
		}
		for (const FCueTrack& Track : Sheet.Tracks())
		{
			Out.U16(Track.Event);
			Out.U16(Track.Command);
			Listed(Track.LocalAisacs);
		}
		for (const FSynth& Synth : Sheet.Synths())
		{
			Out.U16(static_cast<uint32>(Synth.Items.size()));
			Out.U16(Synth.Command);
			Out.U8(Synth.Type);
			for (const FSynthItem& Item : Synth.Items)
			{
				Out.U16(static_cast<uint16>(Item.Kind));
				Out.U16(Item.Index);
			}
			Text(Synth.VoiceLimitGroup);
			Listed(Synth.LocalAisacs);
		}
		for (const std::vector<uint8>& List : Sheet.CommandLists())
		{
			Out.U16(static_cast<uint32>(List.size()));
			for (const uint8 Byte : List)
			{
				Out.U8(Byte);
			}
		}
		for (const FWaveform& Waveform : Sheet.Waveforms())
		{
			Out.U16(Waveform.MemoryId);
			Out.U16(Waveform.StreamId);
			Out.U8(Waveform.EncodeType);
			Out.U8(Waveform.bStreamed ? 1 : 0);
			Out.U8(Waveform.Channels);
			Out.U8(Waveform.LoopFlag);
			Out.U16(Waveform.Rate);
			Out.U32(Waveform.Samples);
			Out.U16(Waveform.Extension);
		}
		for (const auto& [Start, End] : Sheet.Loops())
		{
			Out.U32(Start);
			Out.U32(End);
		}
		for (const std::string& Name : Sheet.StringValues())
		{
			Text(Name);
		}
		for (const FCueAisac& Aisac : Sheet.Aisacs())
		{
			Out.U16(Aisac.Control);
			Out.U8(Aisac.Type);
			Out.U32(Simulation::FloatBits(Aisac.RandomRange));
			Out.U16(Aisac.AutoModulation);
			Listed(Aisac.Graphs);
		}
		for (const FCueGraph& Graph : Sheet.Graphs())
		{
			Out.U16(Graph.Type);
			Out.U16(static_cast<uint32>(Graph.Controls.size()));
			for (const float Control : Graph.Controls)
			{
				Out.U32(Simulation::FloatBits(Control));
			}
			for (const int16 Destination : Graph.Destinations)
			{
				Out.U16(static_cast<uint16>(Destination));
			}
		}
		for (const std::optional<FAfs2Archive>* Archive : {&Sheet.MemoryArchive(), &Sheet.StreamArchive()})
		{
			if (!*Archive)
			{
				Out.U8(0xFF);
				continue;
			}
			Out.U8((*Archive)->Version());
			Out.U16((*Archive)->Alignment());
			Out.U16(static_cast<uint32>((*Archive)->Waves().size()));
			for (const FAfs2Wave& Wave : (*Archive)->Waves())
			{
				Out.U16(Wave.Id);
				Out.U32(static_cast<uint32>(Wave.Start));
				Out.U32(static_cast<uint32>(Wave.End));
			}
		}
		return Out.Digest();
	}
}

// The expected digests are of the game's own banks, the same in both releases.
TEST_CASE("Both releases' cue sheets read alike", "[Formats][Cri][CueSheet][GameData]")
{
	const std::map<std::string, std::string> Expected = {{"all_or", "3234c9702ff5fb53"}, {"all_re", "335843542cc1e353"},
		{"bgm", "4eb9363f33a9ac6f"}, {"event", "44f353009aebf463"}, {"event_us", "a802ed38c43184d8"},
		{"npc_or", "3e9eab8807d04f69"}, {"npc_re", "89ead2e8d4aa6516"}};
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release)
		{
			Tests::SkipTest("release not found in Games/");
		}
		for (const char* Name : Tests::SoundBankNames)
		{
			INFO(Name);
			CHECK(SheetDigest(Tests::OpenTestBank(*Release, Name).Sheet) == Expected.at(Name));
		}
	}
}

TEST_CASE("Every waveform of the game's banks agrees with its wave's header", "[Formats][Cri][CueSheet][GameData]")
{
	const FFoundRelease Release = Tests::RequireSoundRelease();
	for (const char* Name : Tests::SoundBankNames)
	{
		const Tests::FTestBank Bank = Tests::OpenTestBank(Release, Name);
		for (const FWaveform& Waveform : Bank.Sheet.Waveforms())
		{
			INFO(Name << " wave " << (Waveform.bStreamed ? Waveform.StreamId : Waveform.MemoryId));
			const std::vector<uint8> Head = Bank.Wave(Waveform, 0x1000);
			const TResult<FHcaHeader> Header = FHcaHeader::Parse(Head);
			REQUIRE(Header);
			CHECK(Waveform.EncodeType == 2);
			CHECK(Waveform.Channels == Header->Channels);
			CHECK(Waveform.Rate == Header->Rate);
			CHECK(Waveform.LoopFlag == (Header->Loops() ? 2 : 1));
			CHECK(Waveform.Samples == (Header->Loops() ? Header->LoopEndSample() : Header->Samples()));
			if (Header->Loops())
			{
				REQUIRE(Waveform.Extension < Bank.Sheet.Loops().size());
				CHECK(Bank.Sheet.Loops()[Waveform.Extension] ==
					std::pair<uint32, uint32>(static_cast<uint32>(Header->LoopStartSample()), static_cast<uint32>(Header->LoopEndSample())));
			}
			const FAfs2Wave Place = Bank.Place(Waveform);
			CHECK(Place.End - Place.Start >= Header->HeaderSize + uint64{Header->Blocks} * Header->BlockSize);
		}
	}
}

TEST_CASE("A damaged cue sheet is refused", "[Formats][Cri][CueSheet][GameData]")
{
	const FFoundRelease Release = Tests::RequireSoundRelease();
	TResult<FGameFiles> Files = FGameFiles::Open(Release, ELanguage::English);
	REQUIRE(Files);
	TResult<std::vector<uint8>> Bytes = Files->Read("Sound/bgm.acb");
	REQUIRE(Bytes);
	REQUIRE(FCueSheet::Parse(*Bytes));
	CHECK_FALSE(FCueSheet::Parse(std::span(*Bytes).first(Bytes->size() / 2)));
	std::vector<uint8> Foreign = *Bytes;
	Foreign[0] = 'X';
	CHECK_FALSE(FCueSheet::Parse(Foreign));
}

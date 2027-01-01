#include "Formats/Fmbs.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"
#include "Support/SpriteAnimationDigest.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <bit>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace Psypher;

namespace
{
	/** Writes an animation file's fields in one console's byte order. */
	class FAnimationWriter
	{
	public:
		explicit FAnimationWriter(bool bInBigEndian) : bBigEndian(bInBigEndian), Bytes(0x120) {}

		void U8(std::size_t At, uint8 Value) { Bytes[At] = Value; }

		void U16(std::size_t At, uint16 Value)
		{
			bBigEndian ? BigEndian::WriteU16(Bytes, At, Value) : LittleEndian::WriteU16(Bytes, At, Value);
		}

		void U32(std::size_t At, uint32 Value)
		{
			bBigEndian ? BigEndian::WriteU32(Bytes, At, Value) : LittleEndian::WriteU32(Bytes, At, Value);
		}

		void F32(std::size_t At, float Value) { U32(At, std::bit_cast<uint32>(Value)); }

		/** Adds a table of one record after the last, its offset in its slot and its count of 1; the record's place. */
		std::size_t Table(std::size_t Slot, std::size_t CountAt, std::size_t Record, bool bWideCount = false)
		{
			const std::size_t At = Bytes.size();
			Bytes.resize(At + Record);
			U32(Slot, static_cast<uint32>(At));
			bWideCount ? U32(CountAt, 1) : U16(CountAt, 1);
			return At;
		}

		bool bBigEndian;
		std::vector<uint8> Bytes;
	};

	/** A file of one record per table, every field a distinct value. */
	std::vector<uint8> Animation(bool bBigEndian)
	{
		FAnimationWriter File(bBigEndian);
		std::copy_n("FMBS", 4, File.Bytes.begin());
		File.U8(0x17, bBigEndian ? 1 : 0);
		File.U16(0x14, 0x72);
		std::copy_n("Sample.mbs", 10, File.Bytes.begin() + 0x80);
		File.U8(0x68, 1);
		File.U8(0x69, 1);
		const std::size_t Colours = File.Table(0xB0, 0x54, 0x18);
		for (uint8 Index = 0; Index < 24; ++Index)
		{
			File.U8(Colours + Index, static_cast<uint8>(0x10 + Index));
		}
		const std::size_t Uvs = File.Table(0xB8, 0x56, 0x30);
		File.F32(Uvs + 8, 128.0f);
		const std::size_t Positions = File.Table(0xC0, 0x58, 0x30);
		File.F32(Positions + 0x2C, -2.5f);
		const std::size_t Shape = File.Table(0xC8, 0x5A, 0x50);
		File.F32(Shape + 0x18, 3.0f);
		File.F32(Shape + 0x4C, -1.0f);
		const std::size_t Part = File.Table(0xD0, 0x50, 0x10, true);
		File.U32(Part, 77);
		File.U8(Part + 5, 0x05);
		File.U8(Part + 6, 2);
		File.U8(Part + 7, 3);
		File.U16(Part + 8, 0x40);
		const std::size_t Box = File.Table(0xD8, 0x5C, 0x08);
		File.U8(Box + 2, 1);
		File.U32(Box + 4, 0x201);
		const std::size_t Frame = File.Table(0xE0, 0x62, 0x1C);
		File.F32(Frame + 0xC, 41.5f);
		File.U16(Frame + 0x16, 1);
		File.U8(Frame + 0x18, 1);
		File.U8(Frame + 0x19, 0x1E);
		const std::size_t Transform = File.Table(0xE8, 0x5E, 0x24);
		File.F32(Transform + 0x14, 0.5f);
		File.F32(Transform + 0x18, 1.0f);
		const uint8 Colour[] = {0x98, 0xE4, 0xEB, 0xFF};
		std::copy(std::begin(Colour), std::end(Colour), File.Bytes.begin() + static_cast<std::ptrdiff_t>(Transform + 0x20));
		const std::size_t Key = File.Table(0xF0, 0x60, 0x20);
		File.U16(Key + 6, 12);
		File.U32(Key + 8, 0x824);
		File.U16(Key + 0xC, 3);
		const uint8 KeyBytes[] = {2, 3, 1, 2, 1, 0xFF};
		std::copy(std::begin(KeyBytes), std::end(KeyBytes), File.Bytes.begin() + static_cast<std::ptrdiff_t>(Key + 0xE));
		File.U32(Key + 0x14, 9);
		File.U16(Key + 0x18, 6);
		File.U16(Key + 0x1A, 1);
		File.U32(Key + 0x1C, 737);
		const std::size_t Anim = File.Table(0xF8, 0x64, 0x30);
		File.F32(Anim, -136.0f);
		std::copy_n("IDLE", 4, File.Bytes.begin() + static_cast<std::ptrdiff_t>(Anim + 0x10));
		File.U8(Anim + 0x2A, 1);
		File.U8(Anim + 0x2E, 1);
		const std::size_t Sequence = File.Table(0x100, 0x66, 0x18);
		File.U16(Sequence + 2, 1);
		File.U32(Sequence + 4, 210);
		File.U32(Sequence + 8, 0xFFFFFFFF);
		File.U8(Sequence + 0x13, 1);
		const std::size_t Event = File.Table(0x108, 0x6A, 0x14);
		File.U32(Event, 36);
		File.U16(Event + 4, 18);
		File.U32(Event + 0x10, 737);
		return File.Bytes;
	}
}

TEST_CASE("An animation file reads alike in both consoles' byte orders", "[Formats][Fmbs]")
{
	for (const bool bBigEndian : {true, false})
	{
		const TResult<FSpriteAnimationSet> Set = ReadFmbs(Animation(bBigEndian));
		REQUIRE(Set);
		CHECK(Set->Name == "Sample.mbs");
		CHECK(Set->MostTracks == 1);
		REQUIRE(Set->ColourFans.size() == 1);
		CHECK(Set->ColourFans[0][1].R == 0x14);
		CHECK(Set->ColourFans[0][5].A == 0x27);
		CHECK(Set->TextureFans[0][1].X == 128.0f);
		CHECK(Set->PositionFans[0][5].Y == -2.5f);
		CHECK(Set->BoxShapes[0].Corners[3].X == 3.0f);
		CHECK(Set->BoxShapes[0].Edges[3][2] == -1.0f);
		const FSpritePart& Part = Set->Parts.at(0);
		CHECK(Part.Flags == (SpritePartFlags::Bilinear | SpritePartFlags::Untextured));
		CHECK(Part.Blend == 2);
		CHECK(Part.Texture == 3);
		CHECK(Part.Mask == 0x40);
		CHECK(Set->Boxes.at(0).Group == 1);
		CHECK(Set->Boxes.at(0).Kind == 0x201);
		CHECK(Set->Frames.at(0).Bounds[3] == 41.5f);
		CHECK(Set->Frames.at(0).Flags == 0x1E);
		CHECK(Set->Transforms.at(0).Rotation[2] == 0.5f);
		CHECK(Set->Transforms.at(0).Colour.R == 0x98);
		CHECK(Set->Transforms.at(0).Colour.A == 0xFF);
		const FSpriteKey& Key = Set->Keys.at(0);
		CHECK(Key.Duration == 12);
		CHECK(Key.Flags == 0x824);
		CHECK(Key.Jump == 3);
		CHECK(Key.BoxInterpolation == 2);
		CHECK(Key.Step == 3);
		CHECK(Key.FrameInterpolation == 2);
		CHECK(Key.Blend == 1);
		CHECK(Key.Layer == -1);
		CHECK(Key.Event == FSpriteEventValues{9, 6, 1, 737});
		CHECK(Set->Animations.at(0).Name == "IDLE");
		CHECK(Set->Animations.at(0).Bounds[0] == -136.0f);
		CHECK(Set->Sequences.at(0).Duration == 210);
		CHECK(Set->Sequences.at(0).LoopTime == -1);
		CHECK(Set->Sequences.at(0).Start == 1);
		CHECK(Set->Events.at(0).Time == 36);
		CHECK(Set->Events.at(0).Key == 18);
		CHECK(Set->Events.at(0).Values[3] == 737);
	}
}

TEST_CASE("A damaged animation file is an error", "[Formats][Fmbs]")
{
	const std::vector<uint8> Good = Animation(false);
	std::vector<uint8> Bad = Good;
	Bad[0x14] = 0x71;
	CHECK_FALSE(ReadFmbs(Bad));
	Bad = Good;
	Bad.resize(Good.size() - 4);
	CHECK_FALSE(ReadFmbs(Bad));
	Bad = Good;
	LittleEndian::WriteU16(Bad, 0x60, 0xFFFF);
	CHECK_FALSE(ReadFmbs(Bad));
	// A frame naming more parts than the file has.
	Bad = Good;
	LittleEndian::WriteU16(Bad, LittleEndian::ReadU32(Bad, 0xE0) + 0x16, 2);
	CHECK_FALSE(ReadFmbs(Bad));
	// Records in a table the game never uses.
	Bad = Good;
	LittleEndian::WriteU32(Bad, 0x110, 0x120);
	LittleEndian::WriteU16(Bad, 0x6C, 1);
	CHECK_FALSE(ReadFmbs(Bad));
	CHECK(ReadFmbs(Good));
}

namespace
{
	FSpriteAnimationSet RefinedAnimation(EReleaseId Id, std::string_view Path)
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release)
		{
			Tests::SkipTest("release not found in Games/");
		}
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		const TResult<std::vector<uint8>> Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		TResult<FSpriteAnimationSet> Set = ReadFmbs(*Bytes);
		REQUIRE(Set);
		return std::move(*Set);
	}
}

TEST_CASE("Both consoles' animation files read to the same values", "[Formats][Fmbs][GameData]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const FSpriteAnimationSet Common = RefinedAnimation(Id, "Character/REHD_Oswald_Common.mbs");
		REQUIRE(Common.Animations.size() == 6);
		CHECK(Common.Animations[0].Name == "C_CHARGE");
		CHECK(Common.Animations[3].Name == "SPECIAL_SPACE02");
		CHECK(Common.Animations[0].Tracks == 6);
		CHECK(Common.Animations[0].MainTrack == 5);
		CHECK(Common.Sequences[5].FirstKey == 40);
		CHECK(Common.Sequences[5].Duration == 76);
		CHECK(Common.Sequences[5].LoopTime == 12);
		CHECK(Common.Parts[7].Flags == 0x0D);
		CHECK(Common.Parts[7].Positions == 3);
		CHECK(Common.Transforms[3].Colour.G == 174);
		CHECK(Common.Keys[5].Flags == SpriteKeyFlags::NoDisplayItem);
		CHECK(Common.PositionFans[0][1].Y == -226.53125f);
		// Every value of a character's whole file, and of the interface's, which each release has its own of.
		CHECK(Tests::SpriteAnimationDigest(Common) == "5a1d4d4e44b3f20d");
		CHECK(Tests::SpriteAnimationDigest(RefinedAnimation(Id, "Character/REHD_Oswald.mbs")) == "64c03fbe0c6ac384");
	}
	CHECK(Tests::SpriteAnimationDigest(RefinedAnimation(EReleaseId::PlayStation3America, "GUI/REHD_Interface.mbs")) == "a72cc78a48e20ae3");
	CHECK(Tests::SpriteAnimationDigest(RefinedAnimation(EReleaseId::PlayStation4Europe, "GUI/REHD_Interface.mbs")) == "06acd44f28659eaf");
}

#include "Formats/ClassicArea.h"
#include "Formats/ClassicStageScript.h"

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
	void PutFloats(std::vector<uint8>& Bytes, std::size_t At, std::initializer_list<float> Values)
	{
		for (const float Value : Values)
		{
			LittleEndian::WriteU32(Bytes, At, std::bit_cast<uint32>(Value));
			At += 4;
		}
	}

	std::vector<uint8> Chunk(std::string_view Tag, std::vector<uint8> Header, const std::vector<uint8>& Body, uint16 Children)
	{
		std::memcpy(Header.data(), Tag.data(), Tag.size());
		LittleEndian::WriteU32(Header, 4, static_cast<uint32>(Body.size()));
		LittleEndian::WriteU32(Header, 8, static_cast<uint32>(Header.size()));
		LittleEndian::WriteU16(Header, 0xC, Children);
		Header.insert(Header.end(), Body.begin(), Body.end());
		return Header;
	}

	/** An area of one lane with a part and a floor, and a shade of the lanes'. */
	std::vector<uint8> Area(uint16 AnimationFile = 0)
	{
		std::vector<uint8> Lane(0x20 + 0x30 + 0x14);
		PutFloats(Lane, 0x10, {0.5f, 0.75f});
		LittleEndian::WriteU16(Lane, 0x18, 1);
		LittleEndian::WriteU16(Lane, 0x1A, 1);
		LittleEndian::WriteU16(Lane, 0x1C, 1);
		LittleEndian::WriteU16(Lane, 0x1E, 2);
		PutFloats(Lane, 0x20, {10.0f, 20.0f, 1.5f, 2.5f, 0.25f});
		LittleEndian::WriteU16(Lane, 0x34, AnimationFile);
		LittleEndian::WriteU16(Lane, 0x36, 1);
		LittleEndian::WriteU16(Lane, 0x38, 7);
		LittleEndian::WriteU16(Lane, 0x3A, 5);
		Lane[0x3C] = 11;
		Lane[0x3F] = 14;
		Lane[0x42] = 23;
		PutFloats(Lane, 0x44, {51.0f});
		LittleEndian::WriteU16(Lane, 0x48, 0xFFFF);
		LittleEndian::WriteU32(Lane, 0x4C, 30);
		PutFloats(Lane, 0x50, {1.0f, 2.0f, 3.0f, 4.0f});
		LittleEndian::WriteU32(Lane, 0x60, 1);

		std::vector<uint8> Stage(0x60 + 2 * 0x20);
		LittleEndian::WriteU16(Stage, 0x10, 2);
		PutFloats(Stage, 0x14, {6000.0f, 1344.0f});
		PutFloats(Stage, 0x40, {-1.0f, -2.0f, 3.0f, 4.0f, -5.0f, -6.0f, 7.0f, 8.0f});
		std::memcpy(Stage.data() + 0x60, "A.FTP", 5);
		std::memcpy(Stage.data() + 0x80, "A.MBP", 5);

		std::vector<uint8> Shades(0x20), Span(0x20);
		LittleEndian::WriteU16(Shades, 0x10, 1);
		LittleEndian::WriteU32(Shades, 0x14, 3);
		PutFloats(Span, 0, {100.0f, 200.0f});
		Span[8] = 2;
		Span[0xA] = 1;
		Span[0xF] = 6;
		PutFloats(Span, 0x10, {0.25f, 0.5f});
		Span[0x1B] = 0x80;

		std::vector<uint8> Body = Chunk("OSTG", Stage, Chunk("OLAN", Lane, {}, 0), 1);
		const std::vector<uint8> Light = Chunk("OSSE", Shades, Span, 0);
		Body.insert(Body.end(), Light.begin(), Light.end());
		std::vector<uint8> Header(0x20);
		LittleEndian::WriteU32(Header, 0x18, 1);
		return Chunk("OARE", Header, Body, 1);
	}

	void DigestName(Tests::FOutcome& Out, const std::string& Text)
	{
		Out.U8(static_cast<uint32>(Text.size()));
		for (const char Letter : Text) { Out.U8(static_cast<uint8>(Letter)); }
	}

	void DigestFloats(Tests::FOutcome& Out, std::initializer_list<float> Values)
	{
		for (const float Value : Values) { Out.U32(std::bit_cast<uint32>(Value)); }
	}

	template <std::size_t Count>
	void DigestBytes(Tests::FOutcome& Out, const std::array<uint8, Count>& Values)
	{
		for (const uint8 Value : Values) { Out.U8(Value); }
	}

	void DigestSpans(Tests::FOutcome& Out, const std::vector<FAreaShadeSpan>& Spans)
	{
		Out.U8(static_cast<uint32>(Spans.size()));
		for (const FAreaShadeSpan& Span : Spans)
		{
			DigestFloats(Out, {Span.From, Span.To});
			Out.U16(static_cast<uint16>(Span.Shade));
			DigestBytes(Out, Span.Colours[0]);
			DigestBytes(Out, Span.Colours[1]);
			DigestFloats(Out, {Span.Darkness[0], Span.Darkness[1]});
			DigestBytes(Out, Span.Lights[0]);
			DigestBytes(Out, Span.Lights[1]);
		}
	}

	void DigestArea(Tests::FOutcome& Out, const FClassicArea& Area)
	{
		DigestFloats(Out, {Area.Width, Area.Height});
		for (const std::array<float, 4>& Box : {Area.ViewBounds, Area.ActorBounds})
		{
			DigestFloats(Out, {Box[0], Box[1], Box[2], Box[3]});
		}
		Out.U8(static_cast<uint32>(Area.Files.size()));
		for (const std::string& File : Area.Files) { DigestName(Out, File); }
		Out.U8(static_cast<uint32>(Area.Lanes.size()));
		for (const FAreaLane& Lane : Area.Lanes)
		{
			DigestFloats(Out, {Lane.FactorX, Lane.FactorY});
			Out.U16(Lane.Flags);
			Out.U16(static_cast<uint16>(Lane.Shade));
			Out.U16(static_cast<uint32>(Lane.Parts.size()));
			Out.U16(static_cast<uint32>(Lane.Floors.size()));
			for (const FAreaPart& Part : Lane.Parts)
			{
				DigestFloats(Out, {Part.X, Part.Y, Part.ScaleX, Part.ScaleY, Part.Turn});
				for (const uint16 Value : {Part.AnimationFile, Part.Picture, Part.Animation, Part.Flags}) { Out.U16(Value); }
				DigestBytes(Out, Part.Colour);
				DigestBytes(Out, Part.FogColour);
				DigestFloats(Out, {Part.Clear});
				Out.U16(static_cast<uint16>(Part.Shade));
				Out.U32(static_cast<uint32>(Part.Delay));
			}
			for (const FAreaFloor& Floor : Lane.Floors)
			{
				DigestFloats(Out, {Floor.From[0], Floor.From[1], Floor.To[0], Floor.To[1]});
				Out.U32(Floor.Kind);
			}
		}
		if (!Area.LaneShades.empty())
		{
			Out.U32(static_cast<uint32>(Area.Shades));
			DigestSpans(Out, Area.LaneShades);
		}
		if (!Area.ActorShades.empty()) { DigestSpans(Out, Area.ActorShades); }
	}

	void Word(std::vector<uint8>& Bytes, uint32 Value)
	{
		Bytes.resize(Bytes.size() + 4);
		LittleEndian::WriteU32(Bytes, Bytes.size() - 4, Value);
	}

	void Name(std::vector<uint8>& Bytes, std::string_view Text)
	{
		const std::size_t At = Bytes.size();
		Bytes.resize(At + ((Text.size() + 4) & ~std::size_t{3}));
		std::memcpy(Bytes.data() + At, Text.data(), Text.size());
	}

	/** Every story scene's stage: each book's, and the last one's. */
	std::vector<std::string> StoryStages()
	{
		std::vector<std::string> Names;
		for (const char Book : {'A', 'B', 'C', 'D', 'E'})
		{
			Names.push_back(std::string(1, Book) + "0_2");
			Names.push_back(std::string(1, Book) + "0_6");
			for (const char Chapter : {'1', '2', '3', '4', '5', '6', '7'})
			{
				for (const char Part : {'2', '4', '6'}) { Names.push_back(std::string{Book, Chapter, '_', Part}); }
			}
		}
		Names.push_back("F0_1");
		for (const char Boss : {'1', '2', '3', '4', '5'})
		{
			for (const char Part : {'1', '2'}) { Names.push_back(std::string{'F', Boss, '_', Part}); }
		}
		for (const char* Last : {"F6_1", "F6_1_B", "F6_2_A", "F6_2_B", "F6_2"}) { Names.emplace_back(Last); }
		return Names;
	}

	FGameFiles ClassicFiles(EReleaseId Id)
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release) { Tests::SkipTest("release not found in Games/"); }
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Classic));
		return std::move(*Files);
	}
}

TEST_CASE("An area's every field reads", "[Formats][ClassicStage]")
{
	const TResult<FClassicArea> Read = ReadClassicArea(Area());
	REQUIRE(Read);
	CHECK(Read->Width == 6000.0f);
	CHECK(Read->Height == 1344.0f);
	CHECK(Read->ViewBounds == std::array<float, 4>{-1.0f, -2.0f, 3.0f, 4.0f});
	CHECK(Read->ActorBounds == std::array<float, 4>{-5.0f, -6.0f, 7.0f, 8.0f});
	CHECK(Read->Files == std::vector<std::string>{"A.FTP", "A.MBP"});
	REQUIRE(Read->Lanes.size() == 1);
	const FAreaLane& Lane = Read->Lanes[0];
	CHECK(Lane.FactorX == 0.5f);
	CHECK(Lane.FactorY == 0.75f);
	CHECK(Lane.Flags == AreaLaneFlags::Ground);
	CHECK(Lane.Shade == 2);
	REQUIRE(Lane.Parts.size() == 1);
	const FAreaPart& Part = Lane.Parts[0];
	CHECK(Part.X == 10.0f);
	CHECK(Part.ScaleY == 2.5f);
	CHECK(Part.Turn == 0.25f);
	CHECK(Part.AnimationFile == 0);
	CHECK(Part.Picture == 1);
	CHECK(Part.Animation == 7);
	CHECK(Part.Flags == (AreaPartFlags::FlipX | AreaPartFlags::MovesUnseen));
	CHECK(Part.Colour == std::array<uint8, 4>{11, 0, 0, 14});
	CHECK(Part.FogColour == std::array<uint8, 3>{0, 0, 23});
	CHECK(Part.Clear == 51.0f);
	CHECK(Part.Shade == -1);
	CHECK(Part.Delay == 30);
	REQUIRE(Lane.Floors.size() == 1);
	CHECK(Lane.Floors[0].To == std::array<float, 2>{3.0f, 4.0f});
	CHECK(Lane.Floors[0].Kind == 1);
	CHECK(Read->Shades == 3);
	CHECK(Read->ActorShades.empty());
	REQUIRE(Read->LaneShades.size() == 1);
	const FAreaShadeSpan& Span = Read->LaneShades[0];
	CHECK(Span.To == 200.0f);
	CHECK(Span.Shade == 2);
	CHECK(Span.Colours[0][0] == 1);
	CHECK(Span.Colours[1][2] == 6);
	CHECK(Span.Darkness == std::array<float, 2>{0.25f, 0.5f});
	CHECK(Span.Lights[0][3] == 0x80);
}

TEST_CASE("A damaged area is refused", "[Formats][ClassicStage]")
{
	const std::vector<uint8> Good = Area();
	REQUIRE(ReadClassicArea(Good));
	CHECK_FALSE(ReadClassicArea(std::vector<uint8>(Good.begin(), Good.end() - 1)));
	CHECK_FALSE(ReadClassicArea(std::vector<uint8>(Good.begin(), Good.begin() + 8)));
	CHECK_FALSE(ReadClassicArea(Area(2)));
	const auto With = [&Good](std::size_t At, uint32 Value)
	{
		std::vector<uint8> Bytes = Good;
		LittleEndian::WriteU32(Bytes, At, Value);
		return Bytes;
	};
	// The stage's tag, its names' count, its lane's parts, the shade's spans, a lane more than there is.
	CHECK_FALSE(ReadClassicArea(With(0x20, 0)));
	CHECK_FALSE(ReadClassicArea(With(0x30, 3)));
	CHECK_FALSE(ReadClassicArea(With(0x20 + 0xA0 + 0x18, 2)));
	CHECK_FALSE(ReadClassicArea(With(0x20 + 0xA0 + 0x64 + 0x10, 2)));
	CHECK_FALSE(ReadClassicArea(With(0x2C, 2)));
	CHECK_FALSE(ReadClassicArea(With(0x18, 0)));
}

TEST_CASE("A stage's script reads, its jumps going to commands", "[Formats][ClassicStage]")
{
	std::vector<uint8> Bytes;
	Word(Bytes, StageCommands::JumpUnless);
	Word(Bytes, 0x2C);
	Word(Bytes, StageCommands::LoadActor);
	Name(Bytes, "ring");
	Name(Bytes, "a");
	Word(Bytes, StageCommands::PushNumber);
	Word(Bytes, std::bit_cast<uint32>(2.5f));
	Word(Bytes, StageCommands::Jump);
	Word(Bytes, 8);
	Word(Bytes, 0x8001);
	Word(Bytes, StageCommands::End);

	const TResult<FClassicStageScript> Read = ReadClassicStageScript(Bytes);
	REQUIRE(Read);
	REQUIRE(Read->Commands.size() == 5);
	CHECK(Read->Commands[0].Whole(0) == 5);
	CHECK(Read->Commands[1].Name(0) == "ring");
	CHECK(Read->Commands[1].Name(1) == "a");
	CHECK(Read->Commands[2].Number(0) == 2.5f);
	CHECK(Read->Commands[3].Whole(0) == 1);

	std::vector<uint8> Between = Bytes;
	LittleEndian::WriteU32(Between, 4, 0xC);
	CHECK_FALSE(ReadClassicStageScript(Between));
	std::vector<uint8> Unknown = Bytes;
	LittleEndian::WriteU32(Unknown, 0x28, 0x80FF);
	CHECK_FALSE(ReadClassicStageScript(Unknown));
	CHECK_FALSE(ReadClassicStageScript(std::vector<uint8>(Bytes.begin(), Bytes.begin() + 0x0E)));
}

// The expected digests are of the game's own files, read another way; both releases hold the same.
TEST_CASE("Every stage of the story's scenes reads, and its area", "[Formats][ClassicStage][GameData]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const FGameFiles Files = ClassicFiles(Id);
		Tests::FOutcome Areas, Scripts;
		for (const char* Number : {"01", "01_B1", "02", "03", "04", "04_A1", "04_A2", "05", "06", "10", "11", "12", "12_2",
			"13", "13_2", "14", "15", "16", "17", "18", "18_2", "19", "20", "20_2", "21", "30", "31", "33", "40", "41",
			"41_2", "42", "43", "44", "45", "46", "47"})
		{
			const TResult<std::vector<uint8>> Bytes = Files.Read("AREA" + std::string(Number) + ".ARD");
			REQUIRE(Bytes);
			const TResult<FClassicArea> Read = ReadClassicArea(*Bytes);
			REQUIRE(Read);
			DigestArea(Areas, *Read);
		}
		CHECK(Areas.Digest() == "1775c53ffa8eaf3c");
		for (const std::string& Stage : StoryStages())
		{
			const TResult<std::vector<uint8>> Bytes = Files.Read(Stage + ".SSB");
			REQUIRE(Bytes);
			const TResult<FClassicStageScript> Read = ReadClassicStageScript(*Bytes);
			REQUIRE(Read);
			for (const FStageCommand& Command : Read->Commands)
			{
				Scripts.U16(Command.Code);
				for (const FStageArgument& Argument : Command.Arguments)
				{
					if (const std::string* Text = std::get_if<std::string>(&Argument)) { DigestName(Scripts, *Text); }
					else if (const float* Number = std::get_if<float>(&Argument)) { DigestFloats(Scripts, {*Number}); }
					else { Scripts.U32(static_cast<uint32>(std::get<int32>(Argument))); }
				}
			}
		}
		CHECK(Scripts.Digest() == "e7390e73827a66d3");
	}
}

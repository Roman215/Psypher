#include "Presentation/Classic/ClassicStage.h"

#include "Games/ClassicArt.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;

namespace
{
	/** One drawing, 16 by 8 about its place, that stays. */
	FSpriteAnimationSet OneDrawing()
	{
		FSpriteAnimationSet Set;
		Set.Parts.resize(1);
		Set.Frames.push_back(FSpriteFrame{{-8, -4, 8, 4}, 0, 0, 1, 0, 0});
		Set.Transforms.push_back(FSpriteTransform{{0, 0, 0}, {0, 0, 0}, {1, 1}, {255, 255, 255, 255}});
		FSpriteKey Key;
		Key.Duration = 4;
		Key.Flags = SpriteKeyFlags::Jump;
		Set.Keys.push_back(Key);
		Set.Sequences.push_back(FSpriteSequence{0, 1, 4, -1, 0});
		Set.Animations.push_back(FSpriteAnimation{"a", {-8, -4, 8, 4}, 0, 1, 0, 0, 0, 0});
		return Set;
	}

	FAreaPart PartAt(float X, float Y, uint16 Flags = 0)
	{
		FAreaPart Part;
		Part.X = X;
		Part.Y = Y;
		Part.Flags = Flags;
		Part.Colour = {255, 255, 255, 255};
		return Part;
	}

	/** A far lane, the ground's, a near one, and one held to an actor. */
	FClassicArea FourLanes()
	{
		FClassicArea Area;
		Area.Width = 2000.0f;
		Area.Height = 1000.0f;
		Area.Files = {"A.FTP", "A.MBP"};
		Area.Lanes.resize(4);
		Area.Lanes[0].FactorX = 0.5f;
		Area.Lanes[0].FactorY = 0.25f;
		Area.Lanes[1].Flags = AreaLaneFlags::Ground;
		Area.Lanes[2].FactorX = 1.5f;
		Area.Lanes[3].Flags = AreaLaneFlags::HeldToActor;
		for (FAreaLane& Lane : Area.Lanes) { Lane.Parts = {PartAt(100.0f, 50.0f)}; }
		return Area;
	}

	struct FFixture
	{
		FSpriteAnimationSet Set = OneDrawing();
		FClassicArea Area = FourLanes();
		FClassicAreaArt Art{{nullptr, &Set}, {7, 0}};
		FDisplayList List;

		FFixture()
		{
			for (FAreaLane& Lane : Area.Lanes)
			{
				for (FAreaPart& Part : Lane.Parts) { Part.AnimationFile = 1; }
			}
		}

		FDisplayFrame Frame(FClassicStage& Stage, bool bStill = false)
		{
			Stage.Step(bStill);
			Stage.PlaceViews(List);
			Stage.Draw(List, bStill);
			return List.FinishFrame();
		}
	};

	const FSpriteDrawItem& Sprite(const FDisplayFrame& Frame, uint32 View, std::size_t Which = 0)
	{
		REQUIRE(Which < Frame.Views()[View].Items.size());
		return std::get<FSpriteDrawItem>(Frame.Views()[View].Items[Which]);
	}
}

TEST_CASE("An area's name gives its number, its letter and its figure", "[Presentation][ClassicStage]")
{
	const auto Is = [](std::string_view File, int32 Number, int32 Letter, int32 Figure)
	{
		const FClassicAreaName Name = FClassicAreaName::Of(File);
		CHECK(Name.Number == Number);
		CHECK(Name.Letter == Letter);
		CHECK(Name.Figure == Figure);
	};
	Is("AREA06.ARD", 6, -1, -1);
	Is("AREA06_A3.ARD", 6, 0, 3);
	Is("AREA01_B1.ARD", 1, 1, 1);
	Is("AREA12_2.ARD", 12, -1, -1);
	Is("X.ARD", 0, -1, -1);
}

TEST_CASE("An area's lanes go by their own factors as the view goes", "[Presentation][ClassicStage]")
{
	FFixture Given;
	FClassicStage Stage(Given.Area, {}, Given.Art);
	Stage.ViewX = 200.0f;
	Stage.ViewY = 80.0f;
	Stage.SetScale(2.0f);
	const FDisplayFrame Frame = Given.Frame(Stage);

	// The far lane has one view, the ground eight, and those after it theirs behind them.
	CHECK(Stage.GroundView() == 1);
	const auto Shift = [&Frame](uint32 View) { return Frame.Views()[View].Settings.View.Rows[3]; };
	CHECK(Shift(0) == std::array<float, 4>{-200.0f, -40.0f, 0.0f, 1.0f});
	for (const uint32 View : {1u, 8u, 0x25u, 0x27u}) { CHECK(Shift(View) == std::array<float, 4>{-400.0f, -160.0f, 0.0f, 1.0f}); }
	CHECK(Shift(9) == std::array<float, 4>{-600.0f, -160.0f, 0.0f, 1.0f});
	CHECK(Shift(10) == std::array<float, 4>{0.0f, 0.0f, 0.0f, 1.0f});
	CHECK(Frame.Views()[0].Settings.View.Rows[0][0] == 2.0f);

	// A drawing's place is by its lane's factors too.
	CHECK(Sprite(Frame, 0).World.Rows[3] == std::array<float, 4>{50.0f, 12.5f, 0.0f, 1.0f});
	CHECK(Sprite(Frame, 1).World.Rows[3] == std::array<float, 4>{100.0f, 50.0f, 0.0f, 1.0f});
	CHECK(Sprite(Frame, 1).Picture == 7);

	Stage.Held = std::array<float, 2>{150.0f, 60.0f};
	CHECK(Given.Frame(Stage).Views()[10].Settings.View.Rows[3] == std::array<float, 4>{-100.0f, -40.0f, 0.0f, 1.0f});
}

TEST_CASE("An area without a ground goes round nowhere", "[Presentation][ClassicStage]")
{
	FFixture Given;
	Given.Area.Lanes[1].Flags = 0;
	FClassicStage Stage(Given.Area, {}, Given.Art);
	Stage.ViewX = 1900.0f;
	const FDisplayFrame Frame = Given.Frame(Stage);
	CHECK(Stage.GroundView() == 0);
	CHECK(Stage.GroundWidth() == 600.0f);
	CHECK(Stage.Around(100.0f) == 100.0f);
	// Its lanes have a view each, and their drawings still go round.
	CHECK(Sprite(Frame, 1).World.Rows[3][0] == 2100.0f);
	CHECK(Frame.Views()[2].Items.size() == 1);
}

TEST_CASE("An area goes round, and draws what is in the view", "[Presentation][ClassicStage]")
{
	FFixture Given;
	FClassicStage Stage(Given.Area, {}, Given.Art);
	Stage.ViewX = 1900.0f;
	CHECK(Sprite(Given.Frame(Stage), 1).World.Rows[3][0] == 2100.0f);
	CHECK(Stage.Around(100.0f) == 2100.0f);
	CHECK(Stage.Around(1000.0f) == 1000.0f);

	// Half of 800 to a side, its own half of 16 beside it.
	Stage.ViewX = 508.0f;
	CHECK(Given.Frame(Stage).Views()[1].Items.size() == 1);
	Stage.ViewX = 508.5f;
	CHECK(Given.Frame(Stage).Views()[1].Items.empty());
	Stage.SetScale(0.5f);
	CHECK(Given.Frame(Stage).Views()[1].Items.size() == 1);
	Stage.ViewX = 100.0f;
	Stage.ViewY = 50.0f + 448.0f + 4.5f;
	CHECK(Given.Frame(Stage).Views()[1].Items.empty());

	// The scale has its bounds.
	Stage.SetScale(0.01f);
	CHECK(Stage.Scale() == 0.1f);
	CHECK(Stage.InverseScale() == 1.0f / 0.1f);
}

TEST_CASE("An area's spans set the light of its lanes and of its actors", "[Presentation][ClassicStage]")
{
	FFixture Given;
	Given.Area.Shades = 1;
	Given.Area.Lanes[1].Shade = 0;
	FAreaShadeSpan Span;
	Span.From = 100.0f;
	Span.To = 300.0f;
	Span.Colours = {{{0, 100, 200}, {100, 200, 0}}};
	Span.Darkness = {0.0f, 1.0f};
	Span.Lights = {{{255, 255, 255, 255}, {55, 155, 255, 255}}};
	Given.Area.LaneShades = {Span};
	Given.Area.ActorShades = {Span};
	FClassicStage Stage(Given.Area, {}, Given.Art);

	Stage.ViewX = 200.0f;
	const FDisplayFrame Half = Given.Frame(Stage);
	CHECK(Sprite(Half, 1).FogSwitch == 1);
	CHECK(Sprite(Half, 1).FogColours[1] == std::array<uint8, 4>{50, 150, 100, 255});
	CHECK(Sprite(Half, 1).Colour == std::array<uint8, 4>{155, 205, 255, 255});
	// A lane without a shade stays in full light.
	CHECK(Sprite(Half, 0).Colour == std::array<uint8, 4>{255, 255, 255, 255});

	// Left to the right, what the end it was left by casts stays.
	Stage.ViewX = 310.0f;
	CHECK(Sprite(Given.Frame(Stage), 1).Colour == std::array<uint8, 4>{55, 155, 255, 255});

	FClassicShade Shade;
	CHECK_FALSE(Stage.ActorShade(50.0f, 40.0f, Shade));
	CHECK(Stage.ActorShade(100.0f, 90.0f, Shade));
	CHECK(Shade.Clear == 255.0f);
	CHECK(Stage.ActorShade(250.0f, 240.0f, Shade));
	CHECK(Shade.Clear == 63.75f);
	CHECK(Shade.Colour == std::array<uint8, 4>{75, 175, 50, 255});
	// Once round the area is the same place.
	CHECK(Stage.ActorShade(2250.0f, 2240.0f, Shade) == false);
	Stage.ViewX = 1900.0f;
	CHECK(Stage.ActorShade(2250.0f, 2240.0f, Shade));
}

TEST_CASE("An area just come to shows none of its shades' fog until it is put right", "[Presentation][ClassicStage]")
{
	FFixture Given;
	FClassicStage Stage(Given.Area, {}, Given.Art);
	const auto Hazes = [&]
	{
		const FDisplayFrame Frame = Given.Frame(Stage);
		return std::array<float, 3>{Sprite(Frame, 0).FogScale, Sprite(Frame, 1).FogScale, Sprite(Frame, 9).FogScale};
	};
	CHECK(Hazes() == std::array<float, 3>{0.0f, 0.0f, 0.0f});
	CHECK(Hazes() == std::array<float, 3>{0.0f, 0.0f, 0.0f});

	// The haze alone moves nothing: it goes while the tints do.
	Stage.FadeFarHaze(0.0f, 1.0f, 1.0f);
	Stage.FadeNearHaze(0.0f, 1.0f, 1.0f);
	CHECK(Hazes() == std::array<float, 3>{0.0f, 0.0f, 0.0f});
	CHECK(Hazes() == std::array<float, 3>{0.0f, 0.0f, 0.0f});

	// As the end of a scene leaves it: the lanes behind and before the ground in a step, the ground's never.
	constexpr std::array<uint8, 4> White{255, 255, 255, 255};
	Stage.FadeFar(White, White, 1.0f);
	Stage.FadeNear(White, White, 1.0f);
	Stage.FadeFarHaze(0.0f, 1.0f, 1.0f);
	Stage.FadeNearHaze(0.0f, 1.0f, 1.0f);
	CHECK(Hazes() == std::array<float, 3>{0.0f, 0.0f, 0.0f});
	CHECK(Hazes() == std::array<float, 3>{1.0f, 0.0f, 1.0f});
	CHECK(Hazes() == std::array<float, 3>{1.0f, 0.0f, 1.0f});
}

TEST_CASE("The drawings of an area go on, out of sight as each has it", "[Presentation][ClassicStage]")
{
	FFixture Given;
	// Two steps white, then two dark, over and over.
	Given.Set.Transforms.push_back(FSpriteTransform{{0, 0, 0}, {0, 0, 0}, {1, 1}, {51, 51, 51, 255}});
	Given.Set.Keys[0].Duration = 2;
	Given.Set.Keys[0].Flags = 0;
	Given.Set.Keys.push_back(Given.Set.Keys[0]);
	Given.Set.Keys[1].Transform = 1;
	Given.Set.Keys[1].Flags = SpriteKeyFlags::Jump;
	Given.Set.Sequences[0].Keys = 2;
	FAreaPart Waits = PartAt(100.0f, 50.0f), Goes = PartAt(100.0f, 50.0f, AreaPartFlags::MovesUnseen),
		Anew = PartAt(100.0f, 50.0f, AreaPartFlags::RestartsUnseen), Late = PartAt(100.0f, 50.0f);
	Late.Delay = 3;
	Given.Area.Lanes[1].Parts = {Waits, Goes, Anew, Late};
	for (FAreaPart& Part : Given.Area.Lanes[1].Parts) { Part.AnimationFile = 1; }
	FClassicStage Stage(Given.Area, {}, Given.Art);
	const auto Steps = [&](int32 Count, bool bStill)
	{
		std::array<std::string, 4> Seen;
		for (int32 Step = 0; Step < Count; ++Step)
		{
			const FDisplayFrame Frame = Given.Frame(Stage, bStill);
			for (std::size_t I = 0; I < Frame.Views()[1].Items.size(); ++I) { Seen[I] += Sprite(Frame, 1, I).Colour[0] == 255 ? 'w' : 'd'; }
		}
		return Seen;
	};
	CHECK(Steps(9, false) == std::array<std::string, 4>{"wwddwwddw", "wwddwwddw", "wwddwwddw", "wwwwwddww"});
	CHECK(Steps(3, true) == std::array<std::string, 4>{"www", "www", "www", "ddd"});

	// Three steps out of sight.
	Stage.ViewX = 900.0f;
	CHECK(Steps(3, false) == std::array<std::string, 4>{});
	Stage.ViewX = 100.0f;
	CHECK(Steps(4, false) == std::array<std::string, 4>{"wddw", "wwdd", "wwdd", "ddww"});
}

TEST_CASE("A wider picture shows a drawing each time its lane comes round", "[Presentation][ClassicStage][Wide]")
{
	FFixture Given;
	Given.Area.Width = 1000.0f;
	FClassicStage Stage(Given.Area, {}, Given.Art);
	Stage.ViewX = 500.0f;
	const auto Places = [&Given, &Stage](uint32 View)
	{
		const FDisplayFrame Frame = Given.Frame(Stage);
		std::vector<float> At;
		for (std::size_t Which = 0; Which < Frame.Views()[View].Items.size(); ++Which) { At.push_back(Sprite(Frame, View, Which).World.Rows[3][0]); }
		return At;
	};
	constexpr uint32 Far = 0, Ground = 1, Near = 9;
	CHECK(Places(Far) == std::vector{50.0f});
	CHECK(Places(Ground) == std::vector{100.0f});
	Stage.Picture = Simulation::FClassicSight{500.0f, 1600.0f};
	// The one the original shows lies over the others.
	CHECK(Places(Far) == std::vector{-450.0f, 550.0f, 1050.0f, 50.0f});
	CHECK(Places(Ground) == std::vector{1100.0f, 100.0f});
	CHECK(Places(Near) == std::vector{150.0f});
	// Held farther in at an area's end, it shows what is about its own middle.
	Stage.Picture = Simulation::FClassicSight{900.0f, 1600.0f};
	CHECK(Places(Ground) == std::vector{1100.0f, 100.0f});
	Stage.Picture = Simulation::FClassicSight{1000.0f, 1600.0f};
	CHECK(Places(Ground) == std::vector{1100.0f});
}

TEST_CASE("What only a wider picture shows moves there, and stays as it was for the original's", "[Presentation][ClassicStage][Wide]")
{
	FFixture Given;
	// Two steps white, then two dark, over and over.
	Given.Set.Transforms.push_back(FSpriteTransform{{0, 0, 0}, {0, 0, 0}, {1, 1}, {51, 51, 51, 255}});
	Given.Set.Keys[0].Duration = 2;
	Given.Set.Keys[0].Flags = 0;
	FSpriteKey Dark = Given.Set.Keys[0];
	Dark.Transform = 1;
	Dark.Flags = SpriteKeyFlags::Jump;
	Given.Set.Keys.push_back(Dark);
	Given.Set.Sequences[0].Keys = 2;
	Given.Area.Lanes[1].Parts[0].X = 1200.0f;
	FClassicStage Stage(Given.Area, {}, Given.Art);
	Stage.ViewX = 500.0f;
	Stage.Picture = Simulation::FClassicSight{500.0f, 1600.0f};
	const auto Shown = [&Given, &Stage] { return Sprite(Given.Frame(Stage), 1).Colour[0]; };
	const auto Four = [&Shown] { return std::array{Shown(), Shown(), Shown(), Shown()}; };
	const std::array<uint8, 4> Blinks{255, 255, 51, 51};
	CHECK(Four() == Blinks);
	(void)Shown();
	(void)Shown();
	Stage.Picture.reset();
	CHECK(Given.Frame(Stage).Views()[1].Items.empty());
	Stage.ViewX = 1200.0f;
	CHECK(Four() == Blinks);
}

TEST_CASE("What was painted for the original's picture alone goes on past its end on a wider one", "[Presentation][ClassicStage][Wide][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	TResult<FGameFiles> Files = FGameFiles::Open(Release, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Classic));
	const auto EndsOf = [&Files](const std::string& Name)
	{
		const TResult<std::vector<uint8>> Bytes = Files->Read(Name);
		REQUIRE(Bytes);
		const TResult<FClassicArea> Area = ReadClassicArea(*Bytes);
		REQUIRE(Area);
		FScenePictures Pictures;
		FSceneAnimations Animations;
		const TResult<FClassicAreaArt> Art = LoadClassicAreaArt(*Files, *Area, Pictures, Animations);
		REQUIRE(Art);
		return FClassicStage(*Area, FClassicAreaName::Of(Name), *Art).EndsOfLanes();
	};
	/** A piece that fills the original's picture may lack a little, and fades at its edge. */
	constexpr float Fills = 360.0f;
	const auto Within = [](float At, float Least, float Most)
	{
		CAPTURE(At);
		CHECK(Least <= At);
		return At <= Most;
	};
	// The battlefield goes round: only its sky, which stands, ends. It fills the original's picture.
	const std::vector<FPaintedSpan> Field = EndsOf("AREA04.ARD");
	CHECK(Within(Field[0].Left, -500.0f, -Fills));
	CHECK(Within(Field[0].Right, Fills, 500.0f));
	CHECK(std::ranges::count_if(Field, [](const FPaintedSpan& Lane) { return Lane.Left != -FPaintedSpan::Endless; }) == 1);
	// The castle's bedroom has ends itself: its sky passes half as fast as the ground, and is painted as far as the original's view
	// goes, from 328 to 930, sees of it.
	const std::vector<FPaintedSpan> Bedroom = EndsOf("AREA31.ARD");
	CHECK(Within(Bedroom[0].Right, 465.0f + Fills, 960.0f));
	// The dark about her in the Netherworld goes with her, and fades at its own edges: it ends well before those.
	const std::vector<FPaintedSpan> Netherworld = EndsOf("AREA01_B1.ARD");
	CHECK(Netherworld[9].Left == Catch::Approx(-692.4f).margin(1.0f));
	CHECK(Netherworld[9].Right == Catch::Approx(711.6f).margin(1.0f));
}

TEST_CASE("The lanes before the ground are dimmed over some steps", "[Presentation][ClassicStage]")
{
	FFixture Given;
	FClassicStage Stage(Given.Area, {}, Given.Art);
	Stage.FadeNear({0, 0, 0, 255}, {200, 100, 0, 255}, 2.0f);
	const auto Tint = [&](uint32 View, bool bStill) { return Sprite(Given.Frame(Stage, bStill), View).Colour; };
	CHECK(Tint(9, true) == std::array<uint8, 4>{0, 0, 0, 255});
	CHECK(Tint(9, false) == std::array<uint8, 4>{0, 0, 0, 255});
	CHECK(Tint(9, false) == std::array<uint8, 4>{100, 50, 0, 255});
	CHECK(Tint(9, false) == std::array<uint8, 4>{200, 100, 0, 255});
	CHECK(Tint(9, false) == std::array<uint8, 4>{200, 100, 0, 255});
	CHECK(Tint(1, false) == std::array<uint8, 4>{255, 255, 255, 255});
}

TEST_CASE("Every area of the story's scenes draws about its whole round", "[Presentation][ClassicStage][GameData]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release) { Tests::SkipTest("release not found in Games/"); }
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Classic));
		for (const char* Number : {"01", "01_B1", "02", "03", "04", "04_A1", "04_A2", "05", "06", "10", "11", "12", "12_2",
			"13", "13_2", "14", "15", "16", "17", "18", "18_2", "19", "20", "20_2", "21", "30", "31", "33", "40", "41",
			"41_2", "42", "43", "44", "45", "46", "47"})
		{
			const std::string Name = "AREA" + std::string(Number) + ".ARD";
			INFO(Name);
			const TResult<std::vector<uint8>> Bytes = Files->Read(Name);
			REQUIRE(Bytes);
			const TResult<FClassicArea> Area = ReadClassicArea(*Bytes);
			REQUIRE(Area);
			FScenePictures Pictures;
			FSceneAnimations Animations;
			const TResult<FClassicAreaArt> Art = LoadClassicAreaArt(*Files, *Area, Pictures, Animations);
			REQUIRE(Art);
			for (const FAreaLane& Lane : Area->Lanes)
			{
				for (const FAreaPart& Part : Lane.Parts)
				{
					REQUIRE(Art->Animations[Part.AnimationFile] != nullptr);
					REQUIRE(Art->Animations[Part.Picture] == nullptr);
					REQUIRE(Part.Animation < Art->Animations[Part.AnimationFile]->Animations.size());
				}
			}
			FClassicStage Stage(*Area, FClassicAreaName::Of(Name), *Art);
			FDisplayList List;
			std::size_t Drawn = 0;
			for (int32 Quarter = 0; Quarter < 5; ++Quarter)
			{
				Stage.ViewX = Area->Width * 0.25f * static_cast<float>(Quarter);
				Stage.ViewY = 0.0f;
				Stage.Step(false);
				Stage.PlaceViews(List);
				Stage.Draw(List, false);
				const FDisplayFrame Frame = List.FinishFrame();
				for (const FDisplayView& View : Frame.Views()) { Drawn += View.Items.size(); }
			}
			CHECK(0 < Drawn);
		}
	}
}

#include "Presentation/Classic/ClassicShow.h"

#include "Presentation/Classic/ClassicBalloons.h"
#include "Presentation/Classic/ClassicNarration.h"
#include "Simulation/Classic/ClassicCamera.h"
#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicShots.h"
#include "Support/ClassicFixture.h"
#include "Support/ClassicPlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

namespace
{
	constexpr uint32 Others = 7, Letters = 9;

	template <typename T>
	std::vector<T> ItemsOf(const FDisplayFrame& Frame, uint32 View)
	{
		std::vector<T> Found;
		for (const FDisplayItem& Item : Frame.Views()[View].Items)
		{
			if (const T* Of = std::get_if<T>(&Item)) { Found.push_back(*Of); }
		}
		return Found;
	}

	/** One who speaks, and the balloons over the area. */
	struct FTalk
	{
		Tests::FClassicFixture Fixture;
		FDisplayList List;
		FClassicCamera& Camera = static_cast<FClassicCamera&>(Fixture.World.Add(std::make_unique<FClassicCamera>(Fixture.World)));
		FClassicActor& Speaker = Fixture.Make("ordyne_ev");
		FClassicBalloons Balloons{EReleaseId::PlayStation4Europe, Letters};
		FSceneKey Key;
		int32 Frames = 0;

		FTalk()
		{
			SetupClassicViews(List);
			Balloons.Use({{"@s(3)Hello there", "Yes"}, {}});
			Key.Message = 0;
			Key.Length = 120;
			Key.Integers = {1, 0, 0, 0};
			Key.Values = {0.0f, 0.0f, 40.0f, -60.0f};
			Fixture.World.View = {};
			Fixture.World.bGoesRound = false;
			Speaker.Place = {0.0f, 0.0f};
		}

		void Open() { Balloons.Open(Speaker, Key, List, Fixture.World, Camera); }

		FDisplayFrame Frame(bool bHeld = false)
		{
			Frames += bHeld ? 0 : 1;
			Balloons.Draw(List, Fixture.World, Camera, bHeld);
			return List.FinishFrame();
		}

		/** Where its letters are once the first of them have come. */
		std::array<float, 2> LettersAt()
		{
			while (Frames < 10) { (void)Frame(); }
			const FDisplayFrame Seen = Frame();
			const std::vector<FTextDrawItem> Drawn = ItemsOf<FTextDrawItem>(Seen, 0x2B);
			REQUIRE_FALSE(Drawn.empty());
			const FMatrix44& World = Drawn.back().World;
			return {World.Rows[3][0], World.Rows[3][1]};
		}
	};
}

TEST_CASE("An actor's shadow lies on its floors, its trail follows it", "[Presentation][ClassicShow]")
{
	Tests::FClassicFixture Fixture;
	FDisplayList List;
	SetupClassicViews(List);
	FClassicActor& Actor = Fixture.World.Add(std::make_unique<FClassicActor>(Fixture.World));
	Actor.UseArt({&Fixture.Set, 1});
	Actor.SetAnimation(0);
	Actor.Place = {1990.0f, 0.0f};
	Actor.Layer = 0x22;
	Fixture.Step();
	REQUIRE(Actor.Shadow);
	FClassicTrail Trail;
	Trail.bShown = true;
	Trail.Layer = 0x23;
	Trail.Colour = {1, 2, 3};
	for (std::size_t I = 0; I < FClassicTrail::Places; ++I)
	{
		Trail.Points[I] = {1000.0f - 10.0f * static_cast<float>(I), -50.0f};
		Trail.Sides[I] = {0.0f, 4.0f};
	}
	Trail.Interval = 4;
	Trail.Left = 1;
	Actor.Trail = Trail;
	DrawClassicActors(List, Fixture.World, Others);
	{
		const FDisplayFrame Frame = List.FinishFrame();
		const std::vector<FShapeDrawItem> Shadows = ItemsOf<FShapeDrawItem>(Frame, Fixture.World.GroundLayer + 1);
		REQUIRE(Shadows.size() == 1);
		CHECK(Shadows[0].Texture == FTextureReference{Others, 1});
		REQUIRE(Shadows[0].Vertices.size() == 4 * Actor.Shadow->Stretches.size());
		CHECK(Shadows[0].Vertices[0].Position[1] == -Actor.Shadow->Up);
		CHECK(Shadows[0].Vertices[2].Position[1] == Actor.Shadow->Down);
		CHECK(Shadows[0].Vertices[0].Colour == std::array<uint8, 4>{0, 0, 0, Actor.Shadow->Opacity});

		const std::vector<FShapeDrawItem> Trails = ItemsOf<FShapeDrawItem>(Frame, 0x23);
		REQUIRE(Trails.size() == 1);
		CHECK(Trails[0].Kind == static_cast<uint32>(EShapeKind::TriangleStrip));
		REQUIRE(Trails[0].Vertices.size() == 2 * FClassicTrail::Places);
		CHECK(Trails[0].Vertices[0].Position == std::array<float, 3>{1000.0f, -54.0f, 0.0f});
		CHECK(Trails[0].Vertices[1].Position == std::array<float, 3>{1000.0f, -46.0f, 0.0f});
		CHECK(Trails[0].Vertices[0].Colour == std::array<uint8, 4>{1, 2, 3, 64});
		// Its end comes in from its place to the one before: a quarter of the way is left.
		CHECK(Trails[0].Vertices[14].Position[0] == 937.5f);
		CHECK(Trails[0].Vertices[14].Colour[3] == 8);
	}

	// Far from what is seen there is no trail.
	Fixture.World.View = {1400.0f, 0.0f};
	DrawClassicActors(List, Fixture.World, Others);
	CHECK(ItemsOf<FShapeDrawItem>(List.FinishFrame(), 0x23).empty());
}

TEST_CASE("A phozon glows over its trail, larger and smaller", "[Presentation][ClassicShow]")
{
	Tests::FClassicFixture Fixture;
	FDisplayList List;
	SetupClassicViews(List);
	FClassicActor& Actor = Fixture.World.Add(std::make_unique<FClassicActor>(Fixture.World));
	Actor.bBody = false;
	Actor.Layer = 0x25;
	Actor.Place = {100.0f, 50.0f};
	Actor.Mote.emplace();
	Actor.Mote->bShown = true;
	Actor.Mote->Opacity = 0.5f;
	const auto Draw = [&](uint32 Drawn)
	{
		Actor.Mote->Drawn = Drawn;
		DrawClassicActors(List, Fixture.World, Others);
		return List.FinishFrame();
	};
	const FDisplayFrame Small = Draw(32);
	const std::vector<FShapeDrawItem> Items = ItemsOf<FShapeDrawItem>(Small, 0x25);
	REQUIRE(Items.size() == 2);
	REQUIRE(Items[0].Vertices.size() == 2 * FClassicMote::Places);
	CHECK(Items[0].Vertices[0].Colour == std::array<uint8, 4>{200, 0, 255, 32});
	CHECK(Items[0].Vertices[30].Colour[3] == 0);
	CHECK(Items[1].Texture == FTextureReference{Others, 0});
	CHECK(Items[1].Blend == 1);
	CHECK(Items[1].Vertices[0].Position == std::array<float, 3>{82.0f, 26.0f, 0.0f});
	CHECK(Items[1].Vertices[0].Colour == std::array<uint8, 4>{255, 255, 255, 127});
	const FDisplayFrame Large = Draw(16);
	CHECK(ItemsOf<FShapeDrawItem>(Large, 0x25)[1].Vertices[0].Position == std::array<float, 3>{76.0f, 18.0f, 0.0f});
}

TEST_CASE("Where a phozon was taken the screen is seen drawn together in a growing disc", "[Presentation][ClassicShow]")
{
	Tests::FClassicFixture Fixture;
	FDisplayList List;
	SetupClassicViews(List);
	FMatrix44 Looks = FMatrix44::Identity();
	Looks.Rows[3] = {-100.0f, -50.0f, 0.0f, 1.0f};
	SetView(List.Settings[0x25], Looks);
	Fixture.World.Glints.push_back({{100.0f, 50.0f}, 15});
	DrawClassicActors(List, Fixture.World, Others);
	const FDisplayFrame Frame = List.FinishFrame();
	CHECK(ItemsOf<FSnapshotItem>(Frame, 0x25).size() == 1);
	const std::vector<FShapeDrawItem> Items = ItemsOf<FShapeDrawItem>(Frame, 0x25);
	REQUIRE(Items.size() == 1);
	CHECK(Items[0].Kind == static_cast<uint32>(EShapeKind::TriangleFan));
	REQUIRE(Items[0].Vertices.size() == 14);
	CHECK(Items[0].Vertices[0].Position == std::array<float, 3>{100.0f, 50.0f, 0.0f});
	CHECK(Items[0].Vertices[0].Texel == std::array<float, 2>{0.5f, 0.5f});
	CHECK(Items[0].Vertices[1].Position == std::array<float, 3>{175.0f, 50.0f, 0.0f});
	// Half its time is left, so a tenth more than it covers is in it.
	CHECK(std::abs(Items[0].Vertices[1].Texel[0] - (0.5f + 82.5f / 800.0f)) < 1e-6f);
}

TEST_CASE("A colour covers the screen whatever its view looks at", "[Presentation][ClassicShow]")
{
	FDisplayList List;
	SetupClassicViews(List);
	FMatrix44 Looks = FMatrix44::Identity();
	Looks.Rows[3] = {-1000.0f, 200.0f, 0.0f, 1.0f};
	SetView(List.Settings[ClassicViews::UnderWords], Looks);
	DrawClassicFade(List, ClassicViews::UnderWords, {1, 2, 3, 0});
	DrawClassicFade(List, ClassicViews::UnderWords, {1, 2, 3, 4});
	const FDisplayFrame Frame = List.FinishFrame();
	const std::vector<FShapeDrawItem> Items = ItemsOf<FShapeDrawItem>(Frame, ClassicViews::UnderWords);
	REQUIRE(Items.size() == 1);
	CHECK(Items[0].World.Rows[3] == std::array<float, 4>{1000.0f, -200.0f, 0.0f, 1.0f});
	CHECK(Items[0].Vertices[0].Colour == std::array<uint8, 4>{1, 2, 3, 4});
}

TEST_CASE("A dark area is dark but for a circle about her, wider under the draught that lights the dark", "[Presentation][ClassicShow]")
{
	Tests::FClassicFixture Fixture;
	FDisplayList List;
	SetupClassicViews(List);
	FClassicPad Pad;
	FClassicFlags Flags;
	FClassicPlayer& Her = Tests::AddPlayer(Fixture.World, Pad, Flags);
	Her.Place = {1100.0f, 300.0f};
	// The shapes' corners are the frame's: it outlasts them.
	FDisplayFrame Frame;
	const auto Drawn = [&]
	{
		DrawClassicDark(List, Fixture.World);
		Frame = List.FinishFrame();
		const std::vector<FDisplayItem> Items(Frame.Views()[0x27].Items.begin(), Frame.Views()[0x27].Items.end());
		REQUIRE(Items.size() == 5);
		// A blank copy, made white over the screen where it is seen, and the screen made less by it at the end.
		CHECK(std::get<FScreenPassItem>(Items[0]).Pass == FScreenPassItem::EPass::Blank);
		CHECK(std::get<FScreenPassItem>(Items[4]).Pass == FScreenPassItem::EPass::Subtract);
		const FShapeDrawItem& Whole = std::get<FShapeDrawItem>(Items[1]);
		CHECK(Whole.World.Rows[3] == std::array<float, 4>{1000.0f, 0.0f, 0.0f, 1.0f});
		CHECK(Whole.Vertices[0].Position == std::array<float, 3>{-400.0f, -224.0f, 0.0f});
		CHECK(Whole.Vertices[2].Colour == std::array<uint8, 4>{255, 255, 255, 255});
		return std::pair{std::get<FShapeDrawItem>(Items[2]), std::get<FShapeDrawItem>(Items[3])};
	};
	{
		const auto [Disc, Ring] = Drawn();
		CHECK(Disc.Kind == static_cast<uint32>(EShapeKind::TriangleStrip));
		CHECK(Disc.World.Rows[3] == std::array<float, 4>{1100.0f, 204.0f, 0.0f, 1.0f});
		REQUIRE(Disc.Vertices.size() == 34);
		REQUIRE(Ring.Vertices.size() == 34);
		// Black in the middle, all but black at the circle's rim, and clear by the ring's.
		CHECK(Disc.Vertices[0].Position == std::array<float, 3>{0.0f, 0.0f, 0.0f});
		CHECK(Disc.Vertices[0].Colour == std::array<uint8, 4>{0, 0, 0, 255});
		CHECK(Disc.Vertices[1].Position == std::array<float, 3>{75.0f, 0.0f, 0.0f});
		CHECK(Disc.Vertices[1].Colour == std::array<uint8, 4>{0, 0, 0, 240});
		CHECK(Ring.Vertices[0].Position == Disc.Vertices[1].Position);
		CHECK(Ring.Vertices[1].Position == std::array<float, 3>{205.0f, 0.0f, 0.0f});
		CHECK(Ring.Vertices[1].Colour == std::array<uint8, 4>{0, 0, 0, 0});
		// A quarter of the way round it is straight down, and it closes where it began.
		CHECK(std::abs(Disc.Vertices[9].Position[0]) < 1e-3f);
		CHECK(Disc.Vertices[9].Position[1] == 75.0f);
		CHECK(Disc.Vertices[33].Position[0] == 75.0f);
	}
	FClassicCharm::Cast(Fixture.World, Flags, Her, ClassicCharm::LightsTheDark);
	const auto [Disc, Ring] = Drawn();
	CHECK(Disc.Vertices[1].Position == std::array<float, 3>{400.0f, 0.0f, 0.0f});
	CHECK(Disc.Vertices[9].Position[1] == 300.0f);
	CHECK(Ring.Vertices[9].Position[1] == 430.0f);
}

TEST_CASE("A penitente lights a dark area wider than she does", "[Presentation][ClassicShow]")
{
	Tests::FClassicFixture Fixture;
	FDisplayList List;
	SetupClassicViews(List);
	FClassicFlags Flags;
	Fixture.World.Add(MakeClassicFoe(Fixture.World, Flags, ClassicFoeKinds::Penitente, 0)).Place = {1100.0f, 300.0f};
	Fixture.World.Add(MakeClassicFoe(Fixture.World, Flags, ClassicFoeKinds::GhoulDog, 0)).Place = {1200.0f, 300.0f};
	DrawClassicDark(List, Fixture.World);
	const FDisplayFrame Frame = List.FinishFrame();
	const auto& Items = Frame.Views()[0x27].Items;
	REQUIRE(Items.size() == 5);
	CHECK(std::get<FShapeDrawItem>(Items[2]).World.Rows[3] == std::array<float, 4>{1100.0f, 204.0f, 0.0f, 1.0f});
	CHECK(std::get<FShapeDrawItem>(Items[2]).Vertices[1].Position == std::array<float, 3>{250.0f, 0.0f, 0.0f});
	CHECK(std::get<FShapeDrawItem>(Items[3]).Vertices[1].Position == std::array<float, 3>{380.0f, 0.0f, 0.0f});
}

TEST_CASE("A balloon stands by its speaker, keeps its size and goes when its time is over", "[Presentation][ClassicBalloons]")
{
	FTalk Talk;
	Talk.Open();
	REQUIRE(Talk.Balloons.Count() == 1);
	const std::array<float, 2> At = Talk.LettersAt();
	Talk.Speaker.Place = {30.0f, -10.0f};
	const std::array<float, 2> Moved = Talk.LettersAt();
	CHECK(Moved[0] - At[0] == Catch::Approx(30.0f));
	CHECK(Moved[1] - At[1] == Catch::Approx(-10.0f));

	// Held, it stands still.
	for (int32 Frame = 0; Frame < 200; ++Frame) { (void)Talk.Frame(true); }
	CHECK(Talk.Balloons.Count() == 1);
	while (Talk.Balloons.Count() != 0 && Talk.Frames < 400) { (void)Talk.Frame(); }
	CHECK(Talk.Frames == 120);

	Talk.Open();
	Talk.Open();
	CHECK(Talk.Balloons.Count() == 2);
	Talk.Balloons.CloseAll();
	CHECK(Talk.Balloons.Count() == 0);

	// A sign stays until it is taken back, whatever is said beside it; and there is one at most.
	const auto Marks = [&Talk] { Talk.Balloons.Mark(Talk.Speaker, "!", {-30.0f, -250.0f}, Talk.List, Talk.Fixture.World, Talk.Camera); };
	Marks();
	Marks();
	CHECK(Talk.Balloons.Count() == 1);
	Talk.Open();
	for (int32 Frame = 0; Frame < 600; ++Frame) { (void)Talk.Frame(); }
	CHECK(Talk.Balloons.Count() == 1);
	Talk.Balloons.Unmark();
	CHECK(Talk.Balloons.Count() == 0);
}

TEST_CASE("A balloon can stay where its speaker was, or have no words to say", "[Presentation][ClassicBalloons]")
{
	FTalk Talk;
	Talk.Key.Flags = 1;
	Talk.Open();
	const std::array<float, 2> At = Talk.LettersAt();
	Talk.Speaker.Place = {30.0f, -10.0f};
	CHECK(Talk.LettersAt() == At);
	Talk.Balloons.CloseAll();

	Talk.Key.Message = 2;
	Talk.Open();
	Talk.Key.Message = -1;
	Talk.Open();
	Talk.Key.Message = 0;
	Talk.Key.Integers[0] = 4;
	Talk.Open();
	CHECK(Talk.Balloons.Count() == 0);
}

TEST_CASE("A line is shown whole at the first press and put on at the next, or at once when it is all there", "[Presentation][ClassicBalloons]")
{
	const auto Seen = [](FTalk& Talk)
	{
		const FDisplayFrame Frame = Talk.Frame();
		std::size_t Count = 0;
		for (const FTextDrawItem& Item : ItemsOf<FTextDrawItem>(Frame, 0x2B)) { Count += Item.Glyphs.size(); }
		return Count;
	};
	for (const bool bOncePressed : {false, true})
	{
		FTalk Talk;
		Talk.Open();
		std::size_t First = 0;
		while (First == 0 && Talk.Frames < 60) { First = Seen(Talk); }
		CHECK(Talk.Balloons.ShowWhole(bOncePressed));
		CHECK(First < Seen(Talk));
		CHECK_FALSE(Talk.Balloons.ShowWhole(bOncePressed));

		FTalk Slow;
		Slow.Open();
		for (int32 Frame = 0; Frame < 60; ++Frame) { (void)Slow.Frame(); }
		REQUIRE(Slow.Balloons.Count() == 1);
		CHECK(Slow.Balloons.ShowWhole(bOncePressed) != bOncePressed);
		CHECK_FALSE(Slow.Balloons.ShowWhole(bOncePressed));
	}
}

TEST_CASE("A balloon's letters come two a frame", "[Presentation][ClassicBalloons]")
{
	FTalk Talk;
	Talk.Open();
	const auto Seen = [&]
	{
		const FDisplayFrame Frame = Talk.Frame();
		const std::vector<FTextDrawItem> Drawn = ItemsOf<FTextDrawItem>(Frame, 0x2B);
		return Drawn.empty() ? std::ptrdiff_t{0}
			: std::ranges::count_if(Drawn.back().Glyphs, [](const FTextGlyph& Glyph) { return Glyph.Colour[3] != 0; });
	};
	std::vector<std::ptrdiff_t> Counts;
	for (int32 Frame = 0; Frame < 8; ++Frame) { Counts.push_back(Seen()); }
	CHECK(Counts == std::vector<std::ptrdiff_t>{0, 2, 4, 6, 8, 10, 11, 11});
}

TEST_CASE("Words are told on black, a letter every five frames in English", "[Presentation][ClassicNarration]")
{
	const std::vector<std::string> Messages{"@s(3)So I have", "gone"};
	const auto SeenAfter = [&](ELanguage Language, int32 Frames)
	{
		FClassicNarration Narration(EReleaseId::PlayStation4Europe, Language, Letters);
		Narration.Tell(Messages);
		for (int32 Frame = 0; Frame < Frames; ++Frame) { Narration.Step(); }
		FDisplayList List;
		SetupClassicViews(List);
		Narration.Draw(List);
		const FDisplayFrame Frame = List.FinishFrame();
		const auto Ground = ItemsOf<FShapeDrawItem>(Frame, ClassicViews::Narration);
		REQUIRE(Ground.size() == 1);
		CHECK(Ground[0].Vertices[0].Colour == std::array<uint8, 4>{0, 0, 0, 255});
		const auto Text = ItemsOf<FTextDrawItem>(Frame, ClassicViews::Narration);
		REQUIRE(Text.size() == 1);
		CHECK(Text[0].Picture == Letters);
		CHECK(Text[0].World.Rows[0][0] == 0.65f);
		return std::ranges::count_if(Text[0].Glyphs, [](const FTextGlyph& Glyph) { return Glyph.Colour[3] != 0; });
	};
	CHECK(SeenAfter(ELanguage::English, 0) == 0);
	CHECK(SeenAfter(ELanguage::English, 5) == 1);
	CHECK(SeenAfter(ELanguage::English, 15) == 3);
	CHECK(SeenAfter(ELanguage::French, 15) == 4);
	// Nine letters, the seven spaces of the line between and the last word's four.
	CHECK(SeenAfter(ELanguage::English, 200) == 20);
}

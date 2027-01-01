#include "Presentation/FarLanes.h"
#include "Presentation/RefinedViews.h"
#include "Simulation/StageCamera.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/RoundWalk.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <functional>
#include <span>
#include <string>
#include <tuple>
#include <vector>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	constexpr float Usual = RefinedScreenWidth, UltraWide = 21.0f / 9.0f, TwiceWide = 32.0f / 9.0f;

	/** All that stands on the stage, as play leaves it, and the next draw of its generator. */
	std::string PlayNow(const FRoundWalk& Walk)
	{
		FOutcome Out;
		const FRefinedObjects& Objects = Walk.Objects();
		for (const FRefinedObject* Object : Objects.Objects())
		{
			Out.U32(static_cast<uint32>(Object->ObjectType));
			Out.U32(static_cast<uint32>(Object->HitPoints));
			Out.U32(static_cast<uint32>(Object->Action()));
			Out.U32(Object->Body.Motion.ContactFlags);
			Out.U32(static_cast<uint32>(Object->Sprite().Animation));
			for (const float Value : {Object->Body.Motion.Position[0], Object->Body.Motion.Position[1], Object->Sprite().Time,
				Object->Sprite().Matrix.Rows[3][0], Object->Sprite().Matrix.Rows[3][1]})
			{
				Out.U32(std::bit_cast<uint32>(Value));
			}
		}
		const FStageCameraPose& Camera = Objects.Camera().Pose();
		for (const float Value : {Camera.X, Camera.Y, Camera.Zoom})
		{
			Out.U32(std::bit_cast<uint32>(Value));
		}
		Simulation::FMersenneTwister Random = Objects.Random();
		Out.U32(Random.Next());
		return Out.Digest();
	}

	/** The stage's sprites drawn that something of can be seen. */
	std::size_t SpritesIn(const FDisplayFrame& Frame)
	{
		constexpr std::size_t FirstLane = 1, LastLane = 37;
		std::size_t Count = 0;
		for (std::size_t View = FirstLane; View <= LastLane; ++View)
		{
			const FDisplayView& Lane = Frame.Views()[View];
			const FDrawView Through = DrawViewOf(Lane.Settings, Frame.Screen().Width, RefinedScreenHeight);
			Count += static_cast<std::size_t>(std::ranges::count_if(Lane.Items, [&Through](const FDisplayItem& Item)
			{
				const FSpriteDrawItem* Sprite = std::get_if<FSpriteDrawItem>(&Item);
				return Sprite != nullptr
					&& DrawSprite(*Sprite, Through, Sprite->Animation->Parts, [](const FTextureReference&) { return FTextureSize{256, 256}; }).Visible;
			}));
		}
		return Count;
	}

	/** The stretches of the picture a view's items are cut to, from left to right each, in the order they are drawn. */
	std::vector<std::array<float, 2>> CutsIn(const FDisplayFrame& Frame, std::size_t View)
	{
		std::vector<std::array<float, 2>> Cuts;
		for (const FDisplayItem& Item : Frame.Views()[View].Items)
		{
			const FScissorItem* Cut = std::get_if<FScissorItem>(&Item);
			if (Cut != nullptr && Cut->Kind == static_cast<uint32>(EScissorKind::Pixels)) { Cuts.push_back({Cut->X, Cut->X + Cut->Width}); }
		}
		return Cuts;
	}

	/** The places farthest out at both sides of what the fixed gauges draw, in pixels from the picture's middle. */
	std::array<float, 2> GaugesReach(const FDisplayFrame& Frame)
	{
		constexpr std::size_t PictureView = 49;
		const FDisplayView& Picture = Frame.Views()[PictureView];
		std::array<float, 2> Reach{};
		for (const FDisplayItem& Item : Picture.Items)
		{
			if (const FSpriteDrawItem* Sprite = std::get_if<FSpriteDrawItem>(&Item))
			{
				const auto& Place = Sprite->World.Rows[3];
				const float At = Simulation::TransformPoint(Picture.Settings.Pixels, Place[0], Place[1])[0] - Frame.Screen().Width * 0.5f;
				Reach = {std::min(Reach[0], At), std::max(Reach[1], At)};
			}
		}
		return Reach;
	}

	/** Her round played by a window of a shape: she walks on and strikes as she goes. */
	std::vector<std::string> Played(FRoundWalk& Walk, float Window, int32 Frames, const std::function<void(int32)>& EachFrame)
	{
		std::vector<std::string> Out;
		for (int32 Tick = 0; Tick < Frames; ++Tick)
		{
			Walk.Scene->SetWindow(Window);
			Walk.Player().HitPoints = std::max(Walk.Player().HitPoints, 100);
			if (Tick % 40 < 4)
			{
				Walk.Run(1, {ELogicalInput::Square, ELogicalInput::Right});
			}
			else
			{
				Walk.Run(1, {Tick / 240 % 2 == 0 ? ELogicalInput::Right : ELogicalInput::Left});
			}
			Out.push_back(PlayNow(Walk));
			EachFrame(Tick);
		}
		return Out;
	}

	FStageCameraLayout Bounded(float Left, float Right)
	{
		FStageCameraLayout Layout;
		Layout.Bounds = {Left, -400.0f, Right, 400.0f};
		return Layout;
	}
}

TEST_CASE("A wider picture is held within the stage by its own edges", "[Presentation][Wide]")
{
	constexpr float Across = 1050.0f;
	const FStageCameraLayout Long = Bounded(0.0f, 4000.0f);
	// The confined camera at the stage's beginning: the wide one stands as much farther in as it is wider.
	const FStageCameraPose First = ConstrainStageCamera({0.0f, 0.0f, 1.0f}, Long, true, false);
	REQUIRE(First.X == 416.0f);
	const FWidenedCamera AtFirst = WidenStageCamera(First, Long, true, false, Across);
	CHECK(AtFirst.Pose.X == 16.0f + Across * 0.5f);
	CHECK(AtFirst.Pose.Zoom == 1.0f);
	CHECK(AtFirst.Shown == Across);
	// In its middle both are the same.
	CHECK(WidenStageCamera({2000.0f, 0.0f, 1.0f}, Long, true, false, Across).Pose.X == 2000.0f);
	CHECK(WidenStageCamera({3900.0f, 0.0f, 0.5f}, Long, true, false, Across).Pose.X == 3984.0f - Across);

	// A stage narrower than the picture stands in its middle, all of it seen and no more.
	const FWidenedCamera Narrow = WidenStageCamera({450.0f, 0.0f, 1.0f}, Bounded(0.0f, 932.0f), true, false, Across);
	CHECK(Narrow.Pose.X == 466.0f);
	CHECK(Narrow.Shown == 900.0f);
	// One as narrow as the original's view is shown as that.
	const FWidenedCamera Least = WidenStageCamera({416.0f, 0.0f, 1.0f}, Bounded(0.0f, 832.0f), true, false, Across);
	CHECK(Least.Pose.X == 416.0f);
	CHECK(Least.Shown == 800.0f);

	// A stage that goes round has no ends, but for the walls of a battle; it is seen once round at the most.
	FStageCameraLayout Round = Bounded(0.0f, 1200.0f);
	Round.Loop = true;
	Round.StageWidth = 1200.0f;
	CHECK(WidenStageCamera({100.0f, 0.0f, 1.0f}, Round, true, false, Across).Pose.X == 100.0f);
	CHECK(WidenStageCamera({100.0f, 0.0f, 1.0f}, Round, true, false, Across).Shown == Across);
	CHECK(WidenStageCamera({100.0f, 0.0f, 0.75f}, Round, true, false, Across).Shown == 900.0f);
	CHECK(WidenStageCamera({416.0f, 0.0f, 1.0f}, Round, true, true, Across).Pose.X == 16.0f + Across * 0.5f);

	// Where the ground under it rises, its farther edge lifts it.
	FStageCameraLayout Sloped = Bounded(0.0f, 4000.0f);
	Sloped.Ground.push_back({{0.0f, 224.0f}, {2400.0f, 224.0f}});
	Sloped.Ground.push_back({{2400.0f, 224.0f}, {4000.0f, 24.0f}});
	const FStageCameraPose Level = ConstrainStageCamera({2000.0f, 0.0f, 1.0f}, Sloped, true, false);
	CHECK(Level.Y == 0.0f);
	CHECK(WidenStageCamera(Level, Sloped, true, false, Across).Pose.Y == Catch::Approx(-200.0f * 125.0f / 1600.0f));
}

TEST_CASE("The views of a wider screen keep what is placed in them about its middle", "[Presentation][Wide]")
{
	FDisplayList List, Wide;
	SetupRefinedViews(List);
	CHECK_FALSE(List.Screen.IsWide());
	SetupRefinedViews(Wide, 2520.0f);
	CHECK(Wide.Screen.IsWide());
	for (std::size_t View = 0; View < 70; ++View)
	{
		// All but the one that counts the screen's own pixels.
		if (View == 38)
		{
			continue;
		}
		CAPTURE(View);
		for (const std::array<float, 2> Place : {std::array{0.0f, 0.0f}, {-120.0f, 50.0f}, {300.0f, -200.0f}})
		{
			const std::array<float, 2> Was = Simulation::TransformPoint(List.Settings[View].Pixels, Place[0], Place[1]);
			const std::array<float, 2> Now = Simulation::TransformPoint(Wide.Settings[View].Pixels, Place[0], Place[1]);
			CHECK(Now[0] - 300.0f == Catch::Approx(Was[0]).margin(0.001));
			CHECK(Now[1] == Was[1]);
		}
	}
}

TEST_CASE("A far lane's painted ends are those of what fills the original's view", "[Presentation][Wide]")
{
	FStageCameraLayout Stage = Bounded(0.0f, 3000.0f);
	Stage.MinimumZoom = 0.8f;
	FLaneFields Sky;
	const auto Ends = [&](const FLaneFields& Lane, const std::vector<std::array<float, 4>>& Pictures)
	{
		std::vector<FPaintedPiece> Pieces;
		for (const auto& [X0, Y0, X1, Y1] : Pictures) { Pieces.push_back({{{X0, Y0}, {X1, Y0}, {X1, Y1}, {X0, Y1}}}); }
		const FPaintedSpan Span = PaintedSpan(Stage, Lane, Pieces);
		return std::array{Span.Left, Span.Right};
	};
	constexpr float Endless = FPaintedSpan::Endless;
	constexpr std::array Nowhere{-Endless, Endless};
	const std::array<float, 4> Whole{-500.0f, -300.0f, 504.0f, 300.0f}, Larger{-700.0f, -300.0f, 900.0f, 300.0f};
	CHECK(Ends(Sky, {}) == Nowhere);
	// Of two that fill it the nearer end at each side; one that stands somewhere in it has no say.
	CHECK(Ends(Sky, {Larger, Whole, {-80.0f, -100.0f, 80.0f, 0.0f}}) == std::array{-494.0f, 498.0f});
	// Two side by side, and with something between them.
	CHECK(Ends(Sky, {{-600.0f, -300.0f, 0.0f, 300.0f}, {0.0f, -300.0f, 640.0f, 300.0f}}) == std::array{-594.0f, 634.0f});
	CHECK(Ends(Sky, {{-600.0f, -300.0f, -20.0f, 300.0f}, {-15.0f, -300.0f, 640.0f, 300.0f}}) == std::array{-Endless, 634.0f});
	// A row of them may fall short where a piece alone may not.
	CHECK(Ends(Sky, {{-470.0f, -300.0f, 470.0f, 300.0f}}) == std::array{-464.0f, 464.0f});
	CHECK(Ends(Sky, {{-470.0f, -300.0f, 470.0f, 300.0f}, {-900.0f, -300.0f, 900.0f, 300.0f}}) == std::array{-894.0f, 894.0f});
	CHECK(Ends(Sky, {{-450.0f, -300.0f, 450.0f, 300.0f}}) == Nowhere);
	// A lane that passes by ends where the view has gone with it to the stage's ends.
	FLaneFields Hills = Sky;
	Hills.ScrollX = 0.5f;
	CHECK(Ends(Hills, {{-250.0f, 0.0f, 900.0f, 200.0f}, {900.0f, 20.0f, 1760.0f, 200.0f}}) == std::array{-244.0f, 1754.0f});
	// One that goes round has none, nor has one that passes by on a stage that does.
	FLaneFields Round = Sky;
	Round.LoopLane = true;
	CHECK(Ends(Round, {Whole}) == Nowhere);
	Stage.Loop = true;
	CHECK(Ends(Hills, {{-250.0f, 0.0f, 1760.0f, 200.0f}}) == Nowhere);
	CHECK(Ends(Sky, {Whole}) == std::array{-494.0f, 498.0f});

	// A shade at each side that leaves the middle open ends nowhere and lies at both; one that stands somewhere does not.
	const auto AtSides = [&](const FLaneFields& Lane, float Left, float Right)
	{
		const std::array Pieces{FPaintedPiece{{{-560.0f, -300.0f}, {Left, -300.0f}, {Left, 300.0f}, {-560.0f, 300.0f}}},
			FPaintedPiece{{{Right, -300.0f}, {552.0f, -300.0f}, {552.0f, 300.0f}, {Right, 300.0f}}}};
		return PaintedSpan(Stage, Lane, Pieces).bAtSides;
	};
	Stage.Loop = false;
	CHECK(AtSides(Sky, -56.0f, 48.0f));
	CHECK_FALSE(AtSides(Sky, 0.0f, 0.0f));
	CHECK_FALSE(AtSides(Hills, -56.0f, 48.0f));
	Stage.Loop = true;

	// A piece that leans ends where it comes nearest.
	const FPaintedPiece Leans{{{-700.0f, -280.0f}, {700.0f, -280.0f}, {840.0f, 280.0f}, {-560.0f, 280.0f}}};
	const FPaintedSpan Span = PaintedSpan(Stage, Sky, std::span(&Leans, 1));
	CHECK(Span.Left == Catch::Approx(-560.0f).margin(8.0));
	CHECK(Span.Right == Catch::Approx(700.0f).margin(8.0));
}

TEST_CASE("A view goes on past two places as mirrors there would show it", "[Presentation][Wide]")
{
	constexpr uint32 View = 1;
	constexpr std::size_t Nothing = 1, Copies = 7;
	const auto Drawn = [](float Width, float Left, float Right)
	{
		FDisplayList List;
		SetupRefinedViews(List, Width);
		FSpriteDrawItem Item;
		Item.World.Rows[3] = {100.0f, 20.0f, 0.0f, 1.0f};
		List.Queue(View, 0, 0, Item);
		FDisplayFrame Frame = List.FinishFrame();
		Frame.MirrorBeyond(View, Left, Right);
		return Frame;
	};
	CHECK(Drawn(1920.0f, -480.0f, 480.0f).Views()[View].Items.size() == Nothing);
	CHECK(Drawn(3840.0f, -900.0f, 900.0f).Views()[View].Items.size() == Nothing);
	const FDisplayFrame Frame = Drawn(3840.0f, -480.0f, 500.0f);
	const FDisplayView& Shown = Frame.Views()[View];
	REQUIRE(Shown.Items.size() == Copies);
	std::array<std::array<int32, 4>, 4> Cuts{};
	for (std::size_t Cut = 0; Cut < Cuts.size(); ++Cut)
	{
		const auto* Scissor = std::get_if<FScissorItem>(&Shown.Items[Cut * 2]);
		REQUIRE(Scissor);
		Cuts[Cut] = ScissorRectangle(*Scissor, Shown.Settings, Frame.Screen().Width, RefinedScreenHeight);
	}
	// 2.4 pixels to a unit, about the middle at 1920: the cuts meet, and the last is the whole view again.
	CHECK(Cuts == std::array<std::array<int32, 4>, 4>{{{0, 0, 768, 1080}, {768, 0, 3120, 1080}, {3120, 0, 3840, 1080}, {0, 0, 3840, 1080}}});
	for (const auto& [Copy, At, Way] : {std::tuple{1, -1060.0f, -1.0f}, {3, 100.0f, 1.0f}, {5, 900.0f, -1.0f}})
	{
		const auto& World = std::get<FSpriteDrawItem>(Shown.Items[static_cast<std::size_t>(Copy)]).World;
		CHECK(World.Rows[3][0] == At);
		CHECK(World.Rows[3][1] == 20.0f);
		CHECK(World.Rows[0][0] == Way);
	}
}

TEST_CASE("The shade at the swamp's sides lies at a wider picture's", "[Games][GameData][Wide]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr std::size_t ShadeView = 18;
	constexpr int32 Endelphia = 7;
	const auto Places = [&](float Window)
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Cornelius, Endelphia, "MAPSTAGE08", "PORTAL00");
		Walk.Scene->SetWindow(Window);
		Walk.Run(60);
		const FDisplayView& Shades = Walk.Frame.Views()[ShadeView];
		std::vector<float> At;
		for (const FDisplayItem& Item : Shades.Items)
		{
			if (const FSpriteDrawItem* Sprite = std::get_if<FSpriteDrawItem>(&Item))
			{
				const auto& Place = Sprite->World.Rows[3];
				At.push_back(Simulation::TransformPoint(Shades.Settings.Pixels, Place[0], Place[1])[0]);
			}
		}
		return At;
	};
	const std::vector<float> Original = Places(16.0f / 9.0f), Wide = Places(TwiceWide);
	REQUIRE(Original.size() == 2);
	REQUIRE(Wide.size() == 2);
	// As far from the picture's edges as on the original's.
	CHECK(Wide[0] == Catch::Approx(Original[0]).margin(0.5f));
	CHECK(Usual * 2.0f - Wide[1] == Catch::Approx(Usual - Original[1]).margin(0.5f));
}

TEST_CASE("What fills the original's screen across goes on to a wider one's edges", "[Presentation][Wide]")
{
	constexpr uint32 View = 49;
	constexpr std::size_t Alone = 1, WithBothEnds = 7;
	const auto Drawn = [](float Width, const std::array<float, 4>& Box, bool bCut)
	{
		FDisplayList List;
		SetupRefinedViews(List, Width);
		const std::array<FShapeVertex, 2> Corners{{{{Box[0], Box[1], 0.0f}, {}, {}}, {{Box[2], Box[3], 0.0f}, {}, {}}}};
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::Rectangles);
		Item.Vertices = Corners;
		if (bCut) { List.Queue(View, 0, 0, FScissorItem{static_cast<uint32>(EScissorKind::Pixels), 0.0f, 0.0f, 500.0f, 500.0f}); }
		List.Queue(View, 0, 0, Item);
		FDisplayFrame Frame = List.FinishFrame();
		Frame.RunOn(View);
		return Frame;
	};
	// 2.4 pixels to a unit: the original's screen is 800 across.
	constexpr std::array<float, 4> Band{-420.0f, -20.0f, 425.0f, 20.0f}, Short{-390.0f, -20.0f, 425.0f, 20.0f}, Picture{-410.0f, -230.0f, 410.0f, 230.0f};
	CHECK(Drawn(1920.0f, Band, false).Views()[View].Items.size() == Alone);
	CHECK(Drawn(2000.0f, Band, false).Views()[View].Items.size() == Alone);
	CHECK(Drawn(3840.0f, Short, false).Views()[View].Items.size() == Alone);
	CHECK(Drawn(3840.0f, Band, true).Views()[View].Items.size() == Alone + 1);
	for (const bool bPicture : {false, true})
	{
		CAPTURE(bPicture);
		const FDisplayFrame Frame = Drawn(3840.0f, bPicture ? Picture : Band, false);
		const FDisplayView& Shown = Frame.Views()[View];
		REQUIRE(Shown.Items.size() == WithBothEnds);
		float Reached = 0.0f;
		// From the left to the right: an end, itself, the other end.
		for (const std::size_t Index : {0, 4, 2})
		{
			CAPTURE(Index);
			const FScissorItem& Cut = std::get<FScissorItem>(Shown.Items[Index]);
			const FShapeDrawItem& Item = std::get<FShapeDrawItem>(Shown.Items[Index + 1]);
			CHECK(Cut.X == Reached);
			Reached = Cut.X + Cut.Width;
			std::array<float, 2> Covers{};
			for (std::size_t Side = 0; Side < Covers.size(); ++Side)
			{
				const std::array<float, 2> At = Simulation::TransformPoint(Item.World, Item.Vertices[Side].Position[0], Item.Vertices[Side].Position[1]);
				Covers[Side] = Simulation::TransformPoint(Shown.Settings.Pixels, At[0], At[1])[0];
			}
			std::ranges::sort(Covers);
			CHECK(Covers[0] <= Cut.X);
			CHECK(Reached <= Covers[1]);
			CHECK(Item.World.Rows[0][0] == (Index == 4 ? 1.0f : bPicture ? -1.0f : -256.0f));
		}
		CHECK(Reached == Frame.Screen().Width);
		CHECK(std::get<FScissorItem>(Shown.Items.back()).Kind == static_cast<uint32>(EScissorKind::View));
	}
}

TEST_CASE("What a sprite has just past the original's screen is never drawn out on a wider one, wherever its pixels lie", "[Presentation][Wide]")
{
	constexpr uint32 View = 49;
	constexpr std::size_t WithBothEnds = 7;
	// A band across the original's screen, and at either side a shade that begins right where it ends.
	constexpr std::array<std::array<float, 4>, 3> Boxes{{{-400.0f, -20.0f, 400.0f, 20.0f}, {-500.0f, -225.0f, -400.0f, 225.0f}, {400.0f, -225.0f, 500.0f, 225.0f}}};
	std::vector<FShapeVertex> Corners;
	for (const std::array<float, 4>& Box : Boxes)
	{
		Corners.push_back({{Box[0], Box[1], 0.0f}, {}, {}});
		Corners.push_back({{Box[2], Box[3], 0.0f}, {}, {}});
	}
	// Widths whose middle lies on a pixel's edge, in its middle and about it, as a window's own share of 1080 lines has it.
	for (const float Width : {2560.0f, 2519.0f, 2519.02f, 2520.6f, 2521.4f})
	{
		CAPTURE(Width);
		FDisplayList List;
		SetupRefinedViews(List, Width);
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::Rectangles);
		Item.Vertices = Corners;
		List.Queue(View, 0, 0, Item);
		FDisplayFrame Frame = List.FinishFrame();
		Frame.RunOn(View);
		const FDisplayView& Shown = Frame.Views()[View];
		REQUIRE(Shown.Items.size() == WithBothEnds);
		for (const std::size_t Index : {0, 2})
		{
			CAPTURE(Index);
			const FScissorItem& Cut = std::get<FScissorItem>(Shown.Items[Index]);
			const FShapeDrawItem& Drawn = std::get<FShapeDrawItem>(Shown.Items[Index + 1]);
			const auto Across = [&](std::size_t Corner)
			{
				const std::array<float, 3>& Position = Drawn.Vertices[Corner].Position;
				const std::array<float, 2> At = Simulation::TransformPoint(Drawn.World, Position[0], Position[1]);
				return Simulation::TransformPoint(Shown.Settings.Pixels, At[0], At[1])[0];
			};
			for (std::size_t Box = 1; Box < Boxes.size(); ++Box)
			{
				const auto [From, To] = std::minmax({Across(2 * Box), Across(2 * Box + 1)});
				// No pixel's middle in the cut is covered by it.
				CHECK((To <= Cut.X + 0.51f || Cut.X + Cut.Width - 0.51f <= From));
			}
		}
	}
}

TEST_CASE("A picture of many pieces goes on past its ends only where its sprite is to, and one moved across the screen only past its own", "[Presentation][Wide]")
{
	constexpr uint32 View = 61;
	// 2.4 pixels to a unit, about the middle at 1920: cut 8 pixels inside the end it has at 420, or at the original screen's edge.
	constexpr float OwnEnd = 2920.0f, ScreensEnd = 2880.0f;
	struct FCase
	{
		bool bRunsOn;
		/** Where its left piece begins and ends, and how far its right end leans. */
		float First, Middle, Leans;
		float Cut, Turned;
		/** It is moved across the screen, all of it seen in turn. */
		bool bWhole = false;
		float Last = 420.0f;
	};
	for (const FCase& Case : {FCase{false, -420.0f, 0.0f, 0.0f, 0.0f, 0.0f}, FCase{true, -420.0f, 0.0f, 0.0f, OwnEnd, -1.0f},
		FCase{true, -420.0f, 0.0f, 30.0f, ScreensEnd, -1.0f}, FCase{false, -420.0f, 420.0f, 0.0f, OwnEnd, -1.0f},
		FCase{false, 100.0f, 200.0f, 0.0f, 0.0f, 0.0f}, FCase{true, 100.0f, 200.0f, 0.0f, OwnEnd, -256.0f},
		FCase{true, -420.0f, 0.0f, 0.0f, OwnEnd, -1.0f, true}, FCase{true, 100.0f, 200.0f, 0.0f, 0.0f, 0.0f, true},
		// Two plates, the one end past the original screen's edge where the other begins; and both past it.
		FCase{true, 300.0f, 420.0f, 0.0f, 3256.0f, -256.0f, false, 560.0f}, FCase{true, 410.0f, 420.0f, 0.0f, 3256.0f, -256.0f, false, 560.0f}})
	{
		CAPTURE(Case.bRunsOn, Case.bWhole, Case.First, Case.Middle, Case.Leans);
		FSpriteAnimationSet Set;
		const auto Piece = [&Set](float Left, float Right, float Leans)
		{
			const std::array<FSpritePoint, 4> Corners{{{Left, -230.0f}, {Right, -230.0f}, {Right + Leans, 230.0f}, {Left, 230.0f}}};
			Set.Parts.emplace_back().Positions = static_cast<uint16>(Set.PositionFans.size());
			Set.PositionFans.push_back({FSpritePoint{(Left + Right) * 0.5f, 0.0f}, Corners[0], Corners[1], Corners[2], Corners[3], Corners[0]});
		};
		Piece(Case.First, Case.Middle, 0.0f);
		if (Case.Middle < Case.Last) { Piece(Case.Middle, Case.Last, Case.Leans); }
		FSpriteFrame Frame;
		Frame.Parts = static_cast<uint16>(Set.Parts.size());
		FSpriteDrawItem Item;
		Item.Animation = &Set;
		Item.Frames[1] = &Frame;
		Item.bRunsOn = Case.bRunsOn;
		Item.bWhole = Case.bWhole;
		FDisplayList List;
		SetupRefinedViews(List, Usual * 2.0f);
		List.Queue(View, 0, 0, Item);
		FDisplayFrame Drawn = List.FinishFrame();
		Drawn.RunOn(View);
		const std::vector<FDisplayItem>& Items = Drawn.Views()[View].Items;
		if (Case.Cut == 0.0f)
		{
			CHECK(Items.size() == 1);
			continue;
		}
		constexpr std::size_t WithRightEnd = 5, WithBothEnds = 7;
		const std::size_t RightCut = Case.First < 0.0f ? 2 : 0;
		REQUIRE(Items.size() == (Case.First < 0.0f ? WithBothEnds : WithRightEnd));
		CHECK(std::get<FScissorItem>(Items[RightCut]).X == Case.Cut);
		CHECK(std::get<FSpriteDrawItem>(Items[RightCut + 1]).World.Rows[0][0] == Case.Turned);
	}
}

TEST_CASE("The line of buttons reaches a wider window's edge", "[Games][GameData][Wide]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr std::size_t KeyLineView = 67;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
	Walk.Scene->SetWindow(TwiceWide);
	Walk.Run(150);
	const FPauseMenu& Pause = Walk.Screens().Pause;
	Walk.Run(1, {ELogicalInput::Pause});
	REQUIRE(Walk.Until([&] { return Pause.Running() && Pause.Sequence.Steps()[1] == 1; }, 300));
	Walk.Run(1, {ELogicalInput::MenuDown});
	Walk.Run(20);
	REQUIRE(Pause.Choice() == FPauseMenu::Equipment);
	Walk.Run(1, {ELogicalInput::MenuConfirm});
	Walk.Run(90);
	const std::vector<std::array<float, 2>> Cuts = CutsIn(Walk.Frame, KeyLineView);
	// What goes on at its right, then itself.
	REQUIRE(Cuts.size() == 2);
	CHECK(Cuts[0][1] == Usual * 2.0f);
	CHECK(Cuts[1] == std::array{0.0f, Cuts[0][0]});
	CHECK(Cuts[0][0] == Usual * 1.5f);
}

TEST_CASE("Her skill's page slides away on a wider window without a step it is not there in, or one it is drawn over in", "[Games][GameData][Wide][Skills]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
	Walk.Scene->SetWindow(UltraWide);
	Walk.Run(150);
	const FPauseMenu& Pause = Walk.Screens().Pause;
	Walk.Run(1, {ELogicalInput::Pause});
	REQUIRE(Walk.Until([&] { return Pause.Running() && Pause.Sequence.Steps()[1] == 1; }, 300));
	Walk.Run(1, {ELogicalInput::MenuConfirm});
	// The first time the page opens by itself.
	REQUIRE(Walk.Until([&] { return Walk.Screens().Skills != nullptr && Walk.Screens().Skills->Running() && Walk.Screens().Skills->PageOpen(); }, 300));
	const FSkillScreen& Skills = *Walk.Screens().Skills;
	// The farthest right the page's plates reach, in pixels, where what they show is cut to go on from there, and the farthest left
	// anything of it does.
	const auto Look = [&Walk]
	{
		const FDisplayView& View = Walk.Frame.Views()[FSkillScreen::PageView];
		std::array<float, 3> Ends{0.0f, 0.0f, Walk.Frame.Screen().Width * 2.0f};
		const float Edge = Walk.Frame.Screen().Width;
		float Cut = Edge;
		for (const FDisplayItem& Item : View.Items)
		{
			if (const FScissorItem* Scissor = std::get_if<FScissorItem>(&Item)) { Cut = Scissor->Kind == static_cast<uint32>(EScissorKind::Pixels) ? Scissor->X + Scissor->Width : Edge; }
			const FSpriteDrawItem* Sprite = std::get_if<FSpriteDrawItem>(&Item);
			if (Sprite == nullptr || !Sprite->bRunsOn || Sprite->World.Rows[0][0] != 1.0f) { continue; }
			for (uint32 Index = 0; Index < Sprite->Frames[1]->Parts; ++Index)
			{
				const FSpritePointFan& Fan = Sprite->Animation->PositionFans[Sprite->Animation->Parts[Sprite->Frames[1]->FirstPart + Index].Positions];
				std::array<float, 2> Down{RefinedScreenHeight, 0.0f};
				float Right = 0.0f;
				for (std::size_t Corner = 1; Corner < 5; ++Corner)
				{
					const std::array<float, 2> Placed = Simulation::TransformPoint(Sprite->World, Fan[Corner].X, Fan[Corner].Y);
					const std::array<float, 2> At = Simulation::TransformPoint(View.Settings.Pixels, Placed[0], Placed[1]);
					Right = std::max(Right, At[0]);
					Ends[2] = std::min(Ends[2], At[0]);
					Down = {std::min(Down[0], At[1]), std::max(Down[1], At[1])};
				}
				if (Down[0] <= 0.0f && RefinedScreenHeight <= Down[1]) { Ends[0] = std::max(Ends[0], Right); }
			}
			Ends[1] = Cut;
		}
		return Ends;
	};
	for (const bool bOpens : {false, true})
	{
		CAPTURE(bOpens);
		Walk.Run(20);
		Walk.Run(1, {bOpens ? ELogicalInput::MenuConfirm : ELogicalInput::MenuCancel});
		int32 Moved = 0;
		float Before = Look()[0];
		for (int32 Step = 0; Step < 60; ++Step)
		{
			CAPTURE(Step);
			Walk.Run(1);
			const std::array<float, 3> Ends = Look();
			Moved += Ends[0] != Before ? 1 : 0;
			Before = Ends[0];
			CHECK(Usual * 0.5f + Walk.Frame.Screen().Width * 0.5f <= Ends[0]);
			CHECK(std::min(Ends[0] - 9.0f, Walk.Frame.Screen().Width) <= Ends[1]);
			// Its words fade to nothing, and no further.
			CHECK(0 <= Skills.NearAlpha());
			CHECK(0 <= Skills.FarAlpha());
		}
		CHECK(5 < Moved);
		REQUIRE(Skills.PageOpen() == bOpens);
		// Shut, nothing of it is left in the wider picture, as nothing is in the original's.
		CHECK((Look()[2] < Walk.Frame.Screen().Width) == bOpens);
		CHECK((bOpens ? Skills.NearAlpha() : Skills.FarAlpha()) == 255);
	}
}

TEST_CASE("The pause menu keeps to a wider window's left edge, its bars no longer than on the original's picture", "[Games][GameData][Wide]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr std::size_t MenuView = 61;
	/** Where what the view draws stands across, in pixels from the picture's middle, in the order drawn: her panel shares the view. */
	const auto Places = [](const FDisplayFrame& Frame)
	{
		const FDisplayView& Menu = Frame.Views()[MenuView];
		std::vector<float> Out;
		for (const FDisplayItem& Item : Menu.Items)
		{
			if (const FSpriteDrawItem* Sprite = std::get_if<FSpriteDrawItem>(&Item))
			{
				const auto& Place = Sprite->World.Rows[3];
				Out.push_back(Simulation::TransformPoint(Menu.Settings.Pixels, Place[0], Place[1])[0] - Frame.Screen().Width * 0.5f);
			}
		}
		return Out;
	};
	std::vector<std::vector<float>> Shown;
	for (const float Window : {Usual / RefinedScreenHeight, UltraWide})
	{
		CAPTURE(Window);
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
		Walk.Scene->SetWindow(Window);
		Walk.Run(150);
		const FPauseMenu& Pause = Walk.Screens().Pause;
		Walk.Run(1, {ELogicalInput::Pause});
		REQUIRE(Walk.Until([&] { return Pause.Running() && Pause.Sequence.Steps()[1] == 1; }, 300));
		Walk.Run(30);
		Shown.push_back(Places(Walk.Frame));
		// Nothing of it is cut at the original's edge and drawn out past it.
		CHECK(CutsIn(Walk.Frame, MenuView).empty());
	}
	// Its backing and eight bars, with what they carry, go out by the half the window adds; her panel stays where it was.
	const float Out = (RefinedScreenHeight * UltraWide - Usual) * 0.5f;
	REQUIRE(Shown[0].size() == Shown[1].size());
	std::size_t Moved = 0, Stayed = 0;
	for (std::size_t Index = 0; Index < Shown[0].size(); ++Index)
	{
		const float By = Shown[1][Index] - Shown[0][Index];
		Moved += std::fabs(By + Out) < 0.01f ? 1 : 0;
		Stayed += std::fabs(By) < 0.01f ? 1 : 0;
	}
	CHECK(FPauseMenu::ItemCount < Moved);
	CHECK(Moved + Stayed == Shown[0].size());
	CHECK(std::ranges::min(Shown[1]) == Catch::Approx(std::ranges::min(Shown[0]) - Out).margin(0.01));
}

TEST_CASE("The results' plate reaches a wider window's edge", "[Games][GameData][Wide]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Elrit = 2;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE08", "PORTAL00");
	Walk.Scene->SetWindow(TwiceWide);
	Walk.Win();
	REQUIRE(Walk.Until([&] { return Walk.Screens().Results.Running(); }, 900));
	Walk.Run(60);
	const std::vector<std::array<float, 2>> Cuts = CutsIn(Walk.Frame, FResultsScreen::View);
	REQUIRE(!Cuts.empty());
	CHECK(std::ranges::max(Cuts, {}, [](const std::array<float, 2>& Cut) { return Cut[1]; })[1] == Usual * 2.0f);
}

TEST_CASE("The wipe between two stages covers a wider window", "[Games][GameData][Wide]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr std::size_t WipeView = FScreenWipe::View;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 2, "MAPSTAGE09", "PORTAL00");
	Walk.Scene->SetWindow(TwiceWide);
	Walk.Run(30);
	Walk.StandAt(Walk.Exit("PORTAL01"));
	Walk.Run(60);
	REQUIRE(Walk.Until([&] { return Walk.Screens().Wipe.Playing() != -1; }, 60, {ELogicalInput::Left}));
	Walk.Run(2, {ELogicalInput::Left});
	const std::vector<FDisplayItem>& Wipe = Walk.Frame.Views()[WipeView].Items;
	REQUIRE_FALSE(Wipe.empty());
	const FSpriteDrawItem* Leaves = std::get_if<FSpriteDrawItem>(&Wipe.front());
	REQUIRE(Leaves);
	CHECK(std::hypot(Leaves->World.Rows[0][0], Leaves->World.Rows[0][1]) >= 1.9f);
}

TEST_CASE("A wider window shows more of the stage and changes nothing of how it plays", "[Games][GameData][Wide]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	struct FCase
	{
		int32 Character, Number;
		std::string_view Label;
	};
	// A battle on a stage that goes round, a stage with ends and breakable things, and a boss's.
	for (const FCase& Case : {FCase{PlayerCharacter::Gwendolyn, 2, "MAPSTAGE08"}, FCase{PlayerCharacter::Gwendolyn, 1, "MAPSTAGE08"},
		FCase{PlayerCharacter::Cornelius, 3, "MAPSTAGE11"}})
	{
		CAPTURE(Case.Number, Case.Label);
		constexpr int32 Frames = 900;
		std::vector<std::size_t> Sprites;
		FRoundWalk Plain = FRoundWalk::Begun(Found, Case.Character, Case.Number, Case.Label, "PORTAL00");
		const std::vector<std::string> Original = Played(Plain, 16.0f / 9.0f, Frames, [&](int32)
		{
			CHECK(Plain.Frame.Screen() == FScreenSpan());
			Sprites.push_back(SpritesIn(Plain.Frame));
		});
		for (const float Window : {UltraWide, TwiceWide})
		{
			CAPTURE(Window);
			FRoundWalk Wide = FRoundWalk::Begun(Found, Case.Character, Case.Number, Case.Label, "PORTAL00");
			int32 Wider = 0, More = 0, Fewer = 0;
			const std::vector<std::string> Widened = Played(Wide, Window, Frames, [&](int32 Tick)
			{
				const std::size_t Now = SpritesIn(Wide.Frame), Was = Sprites[static_cast<std::size_t>(Tick)];
				More += Was < Now ? 1 : 0;
				Fewer += Now < Was ? 1 : 0;
				const FScreenSpan& Screen = Wide.Frame.Screen();
				Wider += Screen.Width == 1080.0f * Window && Usual <= Screen.Shown && Screen.Shown <= Screen.Width ? 1 : 0;
			});
			CHECK(Widened == Original);
			CHECK(Wider == Frames);
			CHECK(0 < More);
			CHECK(Fewer == 0);
		}
	}
}

TEST_CASE("The gauges keep the original's places on a wider picture until they are sent to its sides", "[Games][GameData][Wide][Options]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
	Walk.Run(150);
	const std::array<float, 2> Original = GaugesReach(Walk.Frame);
	// Her gauge at the left, her purse and bag at the right.
	CHECK(Original[0] < -600.0f);
	CHECK(600.0f < Original[1]);
	CHECK(-Usual * 0.5f < Original[0]);
	CHECK(Original[1] < Usual * 0.5f);
	EHudArea& Area = Walk.Scene->Objects()->Settings().Options.Port.HudArea;
	struct FCase
	{
		float Window;
		EHudArea Area;
		float Width;
	};
	for (const FCase& Case : {FCase{TwiceWide, EHudArea::Usual, 1920.0f}, FCase{TwiceWide, EHudArea::Ultrawide, 2560.0f},
		FCase{TwiceWide, EHudArea::Screen, 3840.0f}, FCase{UltraWide, EHudArea::Usual, 1920.0f},
		FCase{UltraWide, EHudArea::Ultrawide, 2520.0f}, FCase{UltraWide, EHudArea::Screen, 2520.0f}})
	{
		CAPTURE(Case.Window, Case.Width);
		Walk.Scene->SetWindow(Case.Window);
		Area = Case.Area;
		Walk.Run(2);
		const std::array<float, 2> Now = GaugesReach(Walk.Frame);
		const float Out = (Case.Width - Usual) * 0.5f;
		CHECK(Now[0] == Catch::Approx(Original[0] - Out).margin(0.5));
		CHECK(Now[1] == Catch::Approx(Original[1] + Out).margin(0.5));
	}
}

TEST_CASE("Only the stage fills a wider window, and only where that is chosen", "[Games][GameData][Wide][Options]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
	Walk.Scene->SetWindow(UltraWide);
	Walk.Run(1);
	CHECK(Walk.Frame.Screen().Width == 2520.0f);
	// No narrower than the original's screen, and no wider than two of them.
	Walk.Scene->SetWindow(4.0f / 3.0f);
	Walk.Run(1);
	CHECK(Walk.Frame.Screen() == FScreenSpan());
	Walk.Scene->SetWindow(6.0f);
	Walk.Run(1);
	CHECK(Walk.Frame.Screen().Width == Usual * 2.0f);
	Walk.Scene->SetWindow(UltraWide);

	Walk.Scene->Objects()->Settings().Options.Port.bWideView = false;
	Walk.Run(2);
	CHECK(Walk.Frame.Screen() == FScreenSpan());
	Walk.Scene->Objects()->Settings().Options.Port.bWideView = true;
	Walk.Run(2);
	CHECK(Walk.Frame.Screen().Width == 2520.0f);

	Walk.WinAll();
	Walk.LeaveForWorld();
	Walk.Run(1);
	CHECK(Walk.Frame.Screen() == FScreenSpan());
}

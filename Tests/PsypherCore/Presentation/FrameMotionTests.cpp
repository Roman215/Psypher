#include "Presentation/FrameMotion.h"
#include "Presentation/RefinedViews.h"
#include "Support/GameFiles.h"
#include "Support/RoundWalk.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <deque>
#include <initializer_list>
#include <vector>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;
using Psypher::Simulation::FMatrix44;

namespace
{
	constexpr uint32 Lane = 5;
	constexpr FTextureReference Glow{3, 1}, Spark{3, 2};

	FMatrix44 At(float X, float Y, float Angle = 0.0f, float Scale = 1.0f)
	{
		FMatrix44 Matrix = Simulation::ScaleRotateZXY({Scale, Scale}, {0.0f, 0.0f, Angle});
		Matrix.Rows[3][0] = X;
		Matrix.Rows[3][1] = Y;
		return Matrix;
	}

	FShapeDrawItem Quad(float X, float Y, FTextureReference Texture = Glow, uint8 Opacity = 255)
	{
		// Kept until each is queued.
		static std::deque<std::array<FShapeVertex, 4>> All;
		const std::array<FShapeVertex, 4>& Corners = All.emplace_back(std::array<FShapeVertex, 4>{{{{X - 8, Y - 8, 0}, {255, 255, 255, Opacity}, {0, 0}}, {{X + 8, Y - 8, 0}, {255, 255, 255, Opacity}, {1, 0}},
			{{X + 8, Y + 8, 0}, {255, 255, 255, Opacity}, {1, 1}}, {{X - 8, Y + 8, 0}, {255, 255, 255, Opacity}, {0, 1}}}});
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
		Item.Texture = Texture;
		Item.Vertices = Corners;
		return Item;
	}

	/** A frame of a lane's items, its camera at a place. */
	FDisplayFrame FrameOf(std::initializer_list<FDisplayItem> Items, float CameraX = 0.0f, bool bCut = false)
	{
		FDisplayList List;
		SetupRefinedViews(List);
		SetView(List.Settings[Lane], At(-CameraX, 0.0f));
		List.Settings[Lane].bCut = bCut;
		for (const FDisplayItem& Item : Items)
		{
			List.Queue(Lane, 0, 0, Item);
		}
		return List.FinishFrame();
	}

	const std::vector<FDisplayItem>& Shown(const FDisplayFrame& Frame) { return Frame.Views()[Lane].Items; }
	const FShapeDrawItem& ShapeOf(const FDisplayFrame& Frame, std::size_t Index) { return std::get<FShapeDrawItem>(Shown(Frame)[Index]); }
	const FSpriteDrawItem& SpriteOf(const FDisplayFrame& Frame, std::size_t Index) { return std::get<FSpriteDrawItem>(Shown(Frame)[Index]); }

	/** Where something of a lane's item lies on the screen. */
	std::array<float, 2> OnScreen(const FDisplayFrame& Frame, const FMatrix44& World, float X = 0.0f, float Y = 0.0f)
	{
		return Simulation::TransformPoint(Simulation::Multiply(World, Frame.Views()[Lane].Settings.Pixels), X, Y);
	}

	/** Animations that are nothing but places in memory: a draw on its way looks at none of them. */
	struct FDrawings
	{
		FSpriteAnimationSet Set;
		std::array<FSpriteFrame, 8> Frames{};

		FSpriteDrawItem Draw(uint32 Sprite, int32 Key, float Time, FMatrix44 World, FMatrix44 Placed, bool bMovesOn = true) const
		{
			const auto Frame = [&](int32 Index) { return &Frames[static_cast<std::size_t>(std::clamp(Index, 0, 7))]; };
			FSpriteDrawItem Item;
			Item.Animation = &Set;
			Item.World = World;
			Item.Frames = {Frame(Key - 1), Frame(Key), Frame(Key + 1), Frame(Key + 2)};
			Item.Progress = {Time, Time * Time, Time * Time * Time};
			Item.FrameMode = 1;
			Item.Source = {.Sprite = Sprite, .Track = 0, .Sequence = 4, .Key = Key, .bMovesOn = bMovesOn, .bEveryStep = true, .Placed = Placed};
			return Item;
		}
	};

	constexpr double Near = 0.02;
}

TEST_CASE("Between two steps what moves is on its way and all else stands", "[Presentation][Motion]")
{
	FFrameMotion Motion;
	FShapeDrawItem Turning = Quad(0, 0, Spark);
	Turning.World = At(100, 50);
	Motion.Take(FrameOf({Quad(10, 20), Turning, Quad(-300, 7, Glow, 80)}));
	// Nothing has come before it: it is what is shown, at any moment.
	CHECK(ShapeOf(Motion.At(0.5f), 0).Vertices[0].Position[0] == 2.0f);

	Turning.World = At(140, 50, 1.2f, 3.0f);
	Motion.Take(FrameOf({Quad(30, 20, Glow, 10), Turning, Quad(-300, 7, Glow, 80)}));
	const FDisplayFrame First = Motion.At(0.0f), Half = Motion.At(0.5f);
	CHECK(ShapeOf(First, 0).Vertices[0].Position[0] == 2.0f);
	CHECK(ShapeOf(Half, 0).Vertices[0].Position[0] == 12.0f);
	// Its colour is the step's, until the next.
	CHECK(ShapeOf(Half, 0).Vertices[0].Colour[3] == 255);
	const FMatrix44& Turned = ShapeOf(Half, 1).World;
	CHECK(Turned.Rows[3][0] == Catch::Approx(120.0f));
	// Turned as the screen shows it, whose pixels are a shade narrower than they are high.
	CHECK(std::atan2(Turned.Rows[0][1], Turned.Rows[0][0])
		== Catch::Approx(std::atan2(At(0, 0, 0.6f).Rows[0][1], At(0, 0, 0.6f).Rows[0][0])).epsilon(0.01));
	CHECK(std::hypot(Turned.Rows[0][0], Turned.Rows[0][1]) == Catch::Approx(2.0f).epsilon(0.01));
	// To the bit.
	CHECK(ShapeOf(Half, 2).World.Rows == FMatrix44::Identity().Rows);
	CHECK(std::ranges::equal(ShapeOf(Half, 2).Vertices, ShapeOf(First, 2).Vertices));
	CHECK(ShapeOf(Motion.Newest(), 0).Vertices[0].Position[0] == 22.0f);
}

TEST_CASE("On a stage that goes round nothing runs back across it between two steps", "[Presentation][Motion]")
{
	// The camera and all it shows are put a lap back; on the screen she has gone on by 6.
	FFrameMotion Motion;
	Motion.Take(FrameOf({Quad(3990, 0), Quad(3800, 0, Spark)}, 3980));
	Motion.Take(FrameOf({Quad(6, 0)}, -10));
	const FDisplayFrame First = Motion.At(0.0f), Half = Motion.At(0.5f), Then = Motion.At(1.0f);
	const auto Corner = [](const FDisplayFrame& Frame, std::size_t Index)
	{
		const FShapeDrawItem& Item = ShapeOf(Frame, Index);
		return OnScreen(Frame, Item.World, Item.Vertices[0].Position[0], Item.Vertices[0].Position[1])[0];
	};
	const float Step = Corner(Then, 0) - Corner(First, 0);
	CHECK(Step == Catch::Approx(6.0f * First.Views()[Lane].Settings.Pixels.Rows[0][0]).margin(Near));
	CHECK(Corner(Half, 0) - Corner(First, 0) == Catch::Approx(Step * 0.5f).margin(Near));
	// What is not there any more stays until it goes.
	CHECK(Corner(Half, 1) == Corner(First, 1));
}

TEST_CASE("A view whose step is a cut stands as it was until the step is shown", "[Presentation][Motion]")
{
	FFrameMotion Motion;
	Motion.Take(FrameOf({Quad(10, 20), Quad(-300, 7, Spark)}));
	Motion.Take(FrameOf({Quad(30, 20)}, 20.0f, true));
	const FDisplayFrame First = Motion.At(0.0f), Half = Motion.At(0.5f);
	REQUIRE(Shown(Half).size() == 2);
	for (std::size_t Index = 0; Index < 2; ++Index)
	{
		CHECK(ShapeOf(Half, Index).World.Rows == ShapeOf(First, Index).World.Rows);
		CHECK(std::ranges::equal(ShapeOf(Half, Index).Vertices, ShapeOf(First, Index).Vertices));
	}
	CHECK(ShapeOf(Motion.Newest(), 0).Vertices[0].Position[0] == 22.0f);
}

TEST_CASE("A wide picture's sides open between two steps, and what is in it moves on meanwhile", "[Presentation][Motion]")
{
	const auto Wide = [](float X, float Shown, float Width = 2520.0f, bool bCut = false)
	{
		FDisplayList List;
		SetupRefinedViews(List, Width);
		SetView(List.Settings[Lane], At(0.0f, 0.0f));
		List.Settings[Lane].bCut = bCut;
		List.Screen.Shown = Shown;
		List.Queue(Lane, 0, 0, Quad(X, 0));
		return List.FinishFrame();
	};
	const auto X = [](const FDisplayFrame& Frame) { return ShapeOf(Frame, 0).Vertices[0].Position[0]; };
	FFrameMotion Motion;
	Motion.Take(Wide(8, 1920));
	Motion.Take(Wide(28, 1980));
	CHECK(X(Motion.At(0.5f)) == 10.0f);
	CHECK(Motion.At(0.5f).Screen().Shown == 1950.0f);
	// Another place is shown with the step, and so are its sides.
	Motion.Take(Wide(48, 2520, 2520, true));
	CHECK(Motion.At(0.5f).Screen().Shown == 1980.0f);
	// A window of another width begins anew.
	Motion.Take(Wide(68, 1920, 1920));
	CHECK(X(Motion.At(0.5f)) == 40.0f);
	CHECK(Motion.At(0.5f).Screen().Shown == 2520.0f);
}

TEST_CASE("What only the first step has goes along with its view", "[Presentation][Motion]")
{
	FFrameMotion Motion;
	Motion.Take(FrameOf({Quad(100, 0)}, 0));
	Motion.Take(FrameOf({}, 20));
	const FDisplayFrame Half = Motion.At(0.5f);
	REQUIRE(Shown(Half).size() == 1);
	const float Scale = Half.Views()[Lane].Settings.Pixels.Rows[0][0];
	CHECK(OnScreen(Half, ShapeOf(Half, 0).World, 100, 0)[0] - OnScreen(Half, FMatrix44::Identity(), 100, 0)[0]
		== Catch::Approx(-10.0f * Scale).margin(Near));
}

TEST_CASE("What is put elsewhere or turned over is there with the step and not before", "[Presentation][Motion]")
{
	const FDrawings Drawings;
	FFrameMotion Motion;
	FMatrix44 Over = At(40, 0);
	Over.Rows[0][0] = -1.0f;
	Motion.Take(FrameOf({Quad(0, 0), Drawings.Draw(7, 2, 0.5f, At(0, 0), At(0, 0)), Drawings.Draw(8, 2, 0.5f, At(10, 0), At(0, 0))}));
	Motion.Take(FrameOf({Quad(300, 0), Drawings.Draw(7, 2, 0.6f, At(600, 0), At(600, 0)), Drawings.Draw(8, 2, 0.6f, Over, At(20, 0))}));
	const FDisplayFrame Half = Motion.At(0.5f);
	CHECK(ShapeOf(Half, 0).Vertices[0].Position[0] == -8.0f);
	CHECK(SpriteOf(Half, 1).World.Rows[3][0] == 0.0f);
	// Turned round, it goes with its sprite, as it was drawn.
	CHECK(SpriteOf(Half, 2).World.Rows[0][0] == Catch::Approx(1.0f));
	CHECK(SpriteOf(Half, 2).World.Rows[3][0] == Catch::Approx(20.0f));
}

TEST_CASE("A sprite's poses go on between two steps, over into its next keyframe", "[Presentation][Motion]")
{
	const FDrawings Drawings;
	FFrameMotion Motion;
	const auto Draws = [&](int32 Key, float Time, float X, bool bMovesOn)
	{
		return FrameOf({Drawings.Draw(7, Key, Time, At(X + 5, 0), At(X, 0), bMovesOn)});
	};
	Motion.Take(Draws(2, 0.25f, 0, true));
	Motion.Take(Draws(2, 0.75f, 8, true));
	CHECK(SpriteOf(Motion.At(0.5f), 0).Progress == std::array<float, 3>{0.5f, 0.25f, 0.125f});

	Motion.Take(Draws(3, 0.25f, 16, true));
	const FDisplayFrame Before = Motion.At(0.25f), Beyond = Motion.At(0.75f);
	CHECK(SpriteOf(Before, 0).Frames[1] == &Drawings.Frames[2]);
	CHECK(SpriteOf(Before, 0).Progress[0] == Catch::Approx(0.875f));
	CHECK(SpriteOf(Beyond, 0).Frames[1] == &Drawings.Frames[3]);
	CHECK(SpriteOf(Beyond, 0).Progress[0] == Catch::Approx(0.125f));
	CHECK(SpriteOf(Beyond, 0).World.Rows[3][0] == Catch::Approx(19.0f));

	// Another drawing, not gone over into: this one until then, where its sprite is.
	Motion.Take(Draws(6, 0.5f, 24, true));
	CHECK(SpriteOf(Motion.At(0.5f), 0).Frames[1] == &Drawings.Frames[3]);
	CHECK(SpriteOf(Motion.At(0.5f), 0).Progress[0] == 0.25f);
	CHECK(SpriteOf(Motion.At(0.5f), 0).World.Rows[3][0] == Catch::Approx(25.0f));
	Motion.Take(Draws(7, 0.0f, 32, true));
	Motion.Take(Draws(7, 0.0f, 32, true));
	CHECK(SpriteOf(Motion.At(0.5f), 0).World.Rows == SpriteOf(Motion.At(0.0f), 0).World.Rows);
}

TEST_CASE("Each of a swarm keeps to itself as others go and come", "[Presentation][Motion]")
{
	FFrameMotion Motion;
	Motion.Take(FrameOf({Quad(0, 0), Quad(30, 0), Quad(60, 0), Quad(90, 0)}));
	Motion.Take(FrameOf({Quad(34, 0), Quad(64, 0), Quad(94, 0), Quad(124, 0)}));
	const FDisplayFrame Half = Motion.At(0.5f);
	CHECK(ShapeOf(Half, 0).Vertices[0].Position[0] == -8.0f);
	for (std::size_t Index = 1; Index < 4; ++Index)
	{
		CHECK(ShapeOf(Half, Index).Vertices[0].Position[0] == 30.0f * static_cast<float>(Index) - 6.0f);
	}

	// Those that lie upon each other all move on.
	Motion.Take(FrameOf({Quad(0, 0), Quad(0, 0), Quad(0, 0)}));
	Motion.Take(FrameOf({Quad(8, 0), Quad(8, 0), Quad(8, 0)}));
	for (std::size_t Index = 0; Index < 3; ++Index)
	{
		CHECK(ShapeOf(Motion.At(0.5f), Index).Vertices[0].Position[0] == -4.0f);
	}
}

TEST_CASE("Thousands alike are told apart in no time", "[Presentation][Motion]")
{
	// As many as the trails of all the phozons there can be are made of. Looked at each with each they take the time of many steps.
	constexpr int32 Across = 72, Down = 48;
	constexpr float Apart = 9.0f;
	const auto Swarm = [](float Gone, bool bTurned)
	{
		FDisplayList List;
		SetupRefinedViews(List);
		SetView(List.Settings[Lane], At(0.0f, 0.0f));
		for (int32 Each = 0; Each < Across * Down; ++Each)
		{
			const int32 Index = bTurned ? Across * Down - 1 - Each : Each;
			const float Way = Gone * (1.0f + 0.25f * static_cast<float>(Index % 5));
			List.Queue(Lane, 0, 0, Quad(Apart * static_cast<float>(Index % Across) + Way, Apart * static_cast<float>(Index / Across) - Way));
		}
		return List.FinishFrame();
	};
	FFrameMotion Motion;
	Motion.Take(Swarm(0.0f, false));
	Motion.Take(Swarm(2.0f, true));
	const auto Begun = std::chrono::steady_clock::now();
	const FDisplayFrame Half = Motion.At(0.5f);
	const std::chrono::duration<double> Took = std::chrono::steady_clock::now() - Begun;
	std::size_t Astray = 0;
	for (int32 Index = 0; Index < Across * Down; ++Index)
	{
		const float Way = 1.0f + 0.25f * static_cast<float>(Index % 5);
		const auto& Corner = ShapeOf(Half, static_cast<std::size_t>(Index)).Vertices[0].Position;
		Astray += Corner[0] == Apart * static_cast<float>(Index % Across) + Way - 8.0f && Corner[1] == Apart * static_cast<float>(Index / Across) - Way - 8.0f ? 0 : 1;
	}
	CHECK(Astray == 0);
	// Far more than it needs on a slow computer that is busy.
	CHECK(Took.count() < 0.1);
}

TEST_CASE("What lies upon each other on a map that moves keeps its own size", "[Presentation][Motion]")
{
	// A frame and a sign in it, each its part of one picture: as the map goes up the sign comes nearer to where the frame was than the
	// frame does.
	const auto Piece = [](float Y, float Half, float U)
	{
		FShapeDrawItem Item = Quad(0, 0);
		static std::deque<std::array<FShapeVertex, 4>> All;
		std::array<FShapeVertex, 4>& Corners = All.emplace_back();
		for (std::size_t Index = 0; Index < 4; ++Index)
		{
			const float Right = Index == 1 || Index == 2 ? 1.0f : 0.0f, Low = Index < 2 ? 0.0f : 1.0f;
			Corners[Index] = {{(Right * 2.0f - 1.0f) * Half, Y + (Low * 2.0f - 1.0f) * Half, 0}, {255, 255, 255, 255}, {U + Right * Half * 2.0f, Low * Half * 2.0f}};
		}
		Item.Vertices = Corners;
		return Item;
	};
	const auto Map = [&](float CameraY)
	{
		FDisplayList List;
		SetupRefinedViews(List);
		SetView(List.Settings[Lane], At(0.0f, -CameraY));
		for (const float Room : {0.0f, 40.0f, 80.0f})
		{
			List.Queue(Lane, 0, 0, Piece(Room, 16.0f, 0.0f));
			List.Queue(Lane, 0, 0, Piece(Room - 3.0f, 10.0f, 32.0f));
		}
		return List.FinishFrame();
	};
	for (const float By : {-9.0f, 9.0f, 40.0f})
	{
		FFrameMotion Motion;
		Motion.Take(Map(0.0f));
		Motion.Take(Map(By));
		const FDisplayFrame First = Motion.At(0.0f), Half = Motion.At(0.5f);
		for (std::size_t Index = 0; Index < Shown(First).size(); ++Index)
		{
			INFO("the map gone by " << By << ", piece " << Index);
			CHECK(std::ranges::equal(ShapeOf(Half, Index).Vertices, ShapeOf(First, Index).Vertices));
			const float Gone = OnScreen(Half, ShapeOf(Half, Index).World)[1] - OnScreen(First, ShapeOf(First, Index).World)[1];
			CHECK(Gone == Catch::Approx(-0.5f * By * First.Views()[Lane].Settings.Pixels.Rows[1][1]).margin(Near));
		}
	}
}

TEST_CASE("Nothing moves on from a stage left, nor over a frame whose picture is kept", "[Presentation][Motion]")
{
	FFrameMotion Motion;
	const auto X = [&Motion] { return ShapeOf(Motion.At(0.5f), 0).Vertices[0].Position[0]; };
	Motion.Take(FrameOf({Quad(0, 0)}));
	Motion.Restart();
	Motion.Take(FrameOf({Quad(8, 0)}));
	CHECK(X() == 0.0f);

	Motion.Take(FrameOf({Quad(16, 0), FSnapshotItem{KeptPicture, {}}}));
	CHECK(Motion.At(0.5f).KeepsPicture());
	CHECK(X() == 8.0f);
	Motion.Take(FrameOf({Quad(24, 0)}));
	CHECK_FALSE(Motion.At(0.5f).KeepsPicture());
	CHECK(X() == 16.0f);
	Motion.Take(FrameOf({Quad(32, 0)}));
	CHECK(X() == 20.0f);
}

TEST_CASE("The game's own frames go over into each other", "[Presentation][Motion][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 2, "MAPSTAGE08", "PORTAL00");
	FFrameMotion Motion;
	const auto Centre = [](const FDisplayFrame& Frame, std::size_t View, const FMatrix44& World)
	{
		return Simulation::TransformPoint(Simulation::Multiply(World, Frame.Views()[View].Settings.Pixels), 0.0f, 0.0f);
	};
	// The lanes of the stage, her own among them.
	constexpr std::size_t FirstLane = 1, LastLane = 37;
	std::size_t Sprites = 0, Moves = 0;
	for (int32 Tick = 0; Tick < 600; ++Tick)
	{
		if (Tick % 40 < 4) { Walk.Run(1, {ELogicalInput::Square, ELogicalInput::Right}); }
		else { Walk.Run(1, {ELogicalInput::Right}); }
		Motion.Take(std::move(Walk.Frame));
		const FDisplayFrame First = Motion.At(0.0f), Half = Motion.At(0.5f), Then = Motion.At(0.999f);
		for (std::size_t View = 0; View < DisplayViewCount; ++View)
		{
			const FMatrix44& Pixels = First.Views()[View].Settings.Pixels;
			for (std::size_t Row = 0; Row < 4; ++Row)
			{
				REQUIRE(Pixels.Rows[Row][3] == (Row == 3 ? 1.0f : 0.0f));
			}
			REQUIRE(Half.Views()[View].Items.size() == First.Views()[View].Items.size());
		}
		for (std::size_t View = FirstLane; View <= LastLane; ++View)
		{
			for (std::size_t Index = 0; Index < First.Views()[View].Items.size(); ++Index)
			{
				const auto* Own = std::get_if<FSpriteDrawItem>(&First.Views()[View].Items[Index]);
				if (Own == nullptr) { continue; }
				CHECK(Own->Source.Sprite != 0);
				const std::array<float, 2> Was = Centre(First, View, Own->World);
				const std::array<float, 2> Is = Centre(Half, View, std::get<FSpriteDrawItem>(Half.Views()[View].Items[Index]).World);
				const std::array<float, 2> Will = Centre(Then, View, std::get<FSpriteDrawItem>(Then.Views()[View].Items[Index]).World);
				++Sprites;
				Moves += Was != Will ? 1 : 0;
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					CHECK(Is[Axis] == Catch::Approx((Was[Axis] + Will[Axis]) * 0.5f).margin(0.5));
				}
			}
		}
	}
	CHECK(1000 < Sprites);
	CHECK(Sprites / 2 < Moves);
}

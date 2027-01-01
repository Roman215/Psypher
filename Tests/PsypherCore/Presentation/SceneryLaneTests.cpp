#include "Presentation/SceneryLane.h"
#include "Support/Outcome.h"

#include <bit>
#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("Lane passes select the original scenery copies and animation steps", "[Presentation]")
{
	Tests::FOutcome Out;
	FStageScenerySprite Scenery;
	for (int N = 0; N < 144; ++N)
	{
		FLaneFields Lane;
		Lane.LoopLane = N%3 != 0;
		Lane.LoopRightToLeft = N%2 == 0;
		Lane.CharaLane = N%5 == 0;
		Lane.ScrollX = 0.375f;
		Lane.LoopX = 150.75f;
		FSceneryLane State{7, std::array{0.f,2.25f,132.5f}[N%3]};
		State.Wrap(Lane, std::array{-200.f,0.f,491.5f,-42.f}[N%4]);
		const float Left = std::array{-720.5f,-100.f,0.f,400.f}[N/3%4];
		const float Width = std::array{140.f,900.f,2400.f}[N/5%3];
		const float X = std::array{-45.f,0.f,120.f,400.f}[N%4], Y = std::array{0.f,90.f,91.f}[N/4%3];
		Scenery.Bounds = {X,Y,X+64,Y+31};
		Scenery.DrawMatrix.Rows[3][0] = X+7.625f;
		const int Flags = N/3%8;
		const FSceneryPlayback Playback{bool(Flags&1), bool(Flags&2), bool(Flags&4)};
		const auto Copies = State.Select(Lane, {Left,-20,Left+Width,90}, Scenery, Playback);
		Out.U32(State.Lap);
		Out.U32(std::bit_cast<uint32>(State.OriginX));
		Out.U8(Copies.Visible);
		Out.U8(Copies.Draws);
		Out.U8(Copies.Step);
		for (uint8 I=0; I<Copies.Draws; ++I) { Out.U32(std::bit_cast<uint32>(Copies.TranslationX[I])); }
	}
	CHECK(Out.Digest() == "902f971d22b0063f");
}

TEST_CASE("Every copy of a lane that goes round is in a wider view, however far off its picture's own place is", "[Presentation][Wide]")
{
	FLaneFields Lane;
	Lane.LoopLane = true;
	Lane.LoopX = 200.0f;
	const FSceneryLane State{0, 30.0f};
	FStageScenerySprite Scenery;
	for (const float X : {-950.0f, 0.0f, 900.0f})
	{
		CAPTURE(X);
		Scenery.Bounds = {X, 0.0f, X + 64.0f, 31.0f};
		Scenery.DrawMatrix.Rows[3][0] = X;
		const auto Copies = State.Select(Lane, {-1000.0f, -20.0f, 1000.0f, 90.0f}, Scenery, {.EveryCopy = true});
		REQUIRE(Copies.Draws == 10);
		CHECK(Copies.TranslationX[0] <= -800.0f);
		CHECK(-1064.0f <= Copies.TranslationX[0]);
		for (std::size_t Copy = 1; Copy < Copies.Draws; ++Copy)
		{
			CHECK(Copies.TranslationX[Copy] - Copies.TranslationX[Copy - 1] == 200.0f);
		}
		CHECK(State.Select(Lane, {-1000.0f, -20.0f, 1000.0f, 90.0f}, Scenery).Draws <= 6);
	}
}

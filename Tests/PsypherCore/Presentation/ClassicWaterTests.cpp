#include "Presentation/Classic/ClassicWater.h"

#include "Presentation/Classic/ClassicShow.h"
#include "Presentation/DisplayList.h"
#include "Presentation/RefinedViews.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <bit>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

namespace
{
	constexpr int32 Columns = static_cast<int32>(FClassicWater::Across), Rows = static_cast<int32>(FClassicWater::Down);
	constexpr float Usual = FScreenSpan::Usual;

	FDisplayFrame Drawn(const FClassicWater& Water, float Width)
	{
		FDisplayList List;
		SetupRefinedViews(List, Width);
		SetupClassicViews(List);
		Water.Draw(List);
		return List.FinishFrame();
	}
}

TEST_CASE("The water over Classic's picture moves as the original's", "[Presentation][ClassicWater]")
{
	// `vectors classicwater`: whether the light comes, the numbers drawn before, the steps it is seen, and where it takes the picture from.
	struct FCase
	{
		FClassicWater::EWay Way;
		int32 Before;
		std::string Digest;
	};
	using enum FClassicWater::EWay;
	for (const FCase& Case : {FCase{Comes, 0, "684185d85f6bcc9c"}, {Comes, 7, "99893e81f2e2cacc"}, {Goes, 0, "a25339e5637444c5"}, {Goes, 3, "87938466b63eeccc"}})
	{
		CAPTURE(Case.Digest);
		// The bench's own player takes the first number.
		FMersenneTwister Luck = FClassicWorld().Luck;
		for (int32 Each = -1; Each < Case.Before; ++Each) { (void)Luck.Next(); }
		FClassicWater Water(Case.Way, Luck);
		Tests::FOutcome Out;
		int32 Steps = 0;
		for (Water.Step(Luck); !Water.IsOver(); Water.Step(Luck), ++Steps)
		{
			Out.U32(static_cast<uint32>(Water.Seen()));
			Out.U32(static_cast<uint32>(Water.Dark()));
			for (int32 Row = 0; Row < Rows; ++Row)
			{
				for (int32 Column = 0; Column < Columns; ++Column)
				{
					Out.U32(static_cast<uint32>(Water.Seen()));
					for (const float Value : Water.TakenFrom(Column, Row, Usual, RefinedScreenHeight)) { Out.U32(std::bit_cast<uint32>(Value)); }
				}
			}
		}
		CHECK(Steps == 121);
		CHECK(Out.Digest() == Case.Digest);
	}
}

TEST_CASE("The water is drawn from the picture beneath it, over all of a wide one too", "[Presentation][ClassicWater][Wide]")
{
	FMersenneTwister Luck;
	FClassicWater Water(FClassicWater::EWay::Comes, Luck);
	for (int32 Steps = 0; Steps < 20; ++Steps) { Water.Step(Luck); }
	for (const float Width : {Usual, 2.0f * Usual})
	{
		CAPTURE(Width);
		const FDisplayFrame Frame = Drawn(Water, Width);
		// It lasts no longer than its frame: those between two may be drawn too.
		CHECK_FALSE(Frame.KeepsPicture());
		const std::vector<FDisplayItem>& Items = Frame.Views()[0x2D].Items;
		REQUIRE(Items.size() == 2);
		CHECK(std::holds_alternative<FSnapshotItem>(Items[0]));
		const FShapeDrawItem& Shape = std::get<FShapeDrawItem>(Items[1]);
		CHECK(Shape.Texture == KeptPicture);
		const float Edge = 400.0f * Width / Usual;
		float Left = 0.0f, Right = 0.0f;
		for (const FShapeVertex& Each : Shape.Vertices)
		{
			Left = std::min(Left, Each.Position[0]);
			Right = std::max(Right, Each.Position[0]);
			CHECK((0.0f <= Each.Texel[0] && Each.Texel[0] < 1.0f));
		}
		CHECK(Left <= -Edge);
		CHECK(Edge <= Right);
	}
	// Beside the usual picture the water goes on from its edge as a mirror there would show it, and at the middle it is the same.
	const std::array<float, 2> Within = Water.TakenFrom(5, 5, Usual, 1080.0f), Wide = Water.TakenFrom(5, 5, 2.0f * Usual, 1080.0f);
	CHECK(Wide[0] == Catch::Approx(Within[0] + Usual * 0.5f));
	CHECK(Wide[1] == Within[1]);
}

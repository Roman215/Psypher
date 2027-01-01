#include "Presentation/DisplayList.h"
#include "Simulation/Sprites/Sprite.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("A sprite track selects its view and layer and can use depth to sort", "[Presentation]")
{
	FDisplayList List;
	List.Settings[41].Order = static_cast<uint32>(ELayerOrder::Ascending);
	Simulation::FSpriteTrack Track;
	Track.DisplayList = -1;
	CHECK_FALSE(List.QueueSprite(Track, 0, {}));
	Track.DisplayList = 41;
	for (uint8 Number = 0; Number < 4; ++Number)
	{
		Track.Priority = Number == 0 ? 8 : 2;
		Track.Depth = -Number;
		FSpriteDrawItem Item;
		Item.Grey = Number;
		REQUIRE(List.QueueSprite(Track, Number == 2 ? Simulation::SpriteFlags::SortByDepth : 0, Item));
	}
	const auto Frame = List.FinishFrame();
	std::vector<uint8> Numbers;
	for (const auto& Item : Frame.Views()[41].Items)
	{
		Numbers.push_back(std::get<FSpriteDrawItem>(Item).Grey);
	}
	CHECK(Numbers == std::vector<uint8>{2, 1, 3, 0});
}

TEST_CASE("Display lists draw each frame in the original's order", "[Presentation]")
{
	// The original's digests for two frames, made by the oracle for each layer order.
	constexpr std::array<std::string_view, 3> Expected = {"8be9c64e5ab40a9b", "530f0e71ab775813", "18728909813d65b1"};
	for (uint32 Order = 0; Order < Expected.size(); ++Order)
	{
		INFO("order " << Order);
		FDisplayList List;
		List.Settings[0].Order = Order;
		List.Settings[82].Order = Order;
		Tests::FOutcome Outcome;
		for (int32 Frame = 0; Frame < 2; ++Frame)
		{
			const int32 Count = Frame == 0 ? 97 : 11;
			for (int32 I = 0; I < Count; ++I)
			{
				const int32 Layer = I % 7 == 0 ? 4 : (I % 3 == 0 ? 0 : -2);
				FSnapshotItem Item;
				Item.Destination.Index = Frame * 100 + I;
				List.Queue(I % 5 == 0 ? 82 : 0, Layer, I % 9 - 4, Item);
			}
			const FDisplayFrame Finished = List.FinishFrame();
			for (uint32 View : {0u, 82u})
			{
				const auto& Items = Finished.Views()[View].Items;
				Outcome.U32(static_cast<uint32>(Items.size()));
				for (const auto& Item : Items)
				{
					Outcome.U8(static_cast<uint32>(std::get<FSnapshotItem>(Item).Destination.Index));
				}
			}
		}
		CHECK(Outcome.Digest() == Expected[Order]);
	}
}

TEST_CASE("Display lists keep frame data and take each view's final settings", "[Presentation]")
{
	FDisplayList List;
	FShapeVertex Vertex;
	Vertex.Colour[0] = 17;
	FShapeDrawItem Shape;
	Shape.Vertices = {&Vertex, 1};
	FTextGlyph Glyph;
	Glyph.Page = 23;
	FTextDrawItem Text;
	Text.Glyphs = {&Glyph, 1};

	CHECK_FALSE(List.Queue(DisplayViewCount, 0, 0, Shape));
	REQUIRE(List.Queue(82, 5, -100, ERenderTarget::Frame));
	REQUIRE(List.Queue(82, -3, 2, Shape));
	REQUIRE(List.Queue(82, 0, 3, Text));
	REQUIRE(List.Queue(0, 0, 0, FSpriteDrawItem{}));
	REQUIRE(List.Queue(82, 0, 2, FScissorItem{}));
	Glyph.Page = 0;
	Vertex.Colour[0] = 0;

	List.Settings[82].Order = static_cast<uint32>(ELayerOrder::Descending);
	List.Settings[1].Flags = ViewFlags::ClearScreen;
	const FDisplayFrame First = List.FinishFrame();
	List.Settings[1].Flags = 0;
	REQUIRE(List.Queue(0, 0, 0, Text));
	const FDisplayFrame Second = List.FinishFrame();

	REQUIRE(First.Views()[0].Items.size() == 1);
	CHECK(std::holds_alternative<FSpriteDrawItem>(First.Views()[0].Items[0]));
	CHECK(First.Views()[1].Items.empty());
	CHECK(BeginView(First.Views()[1].Settings).ClearScreen);
	const auto& Items = First.Views()[82].Items;
	REQUIRE(Items.size() == 4);
	CHECK(std::get<FTextDrawItem>(Items[0]).Glyphs.front().Page == 23);
	CHECK(std::get<FShapeDrawItem>(Items[1]).Vertices.front().Colour[0] == 17);
	CHECK(std::holds_alternative<FScissorItem>(Items[2]));
	CHECK(std::get<ERenderTarget>(Items[3]) == ERenderTarget::Frame);
	CHECK(Second.Views()[82].Items.empty());
	CHECK(Second.Views()[82].Settings.Order == static_cast<uint32>(ELayerOrder::Descending));
	CHECK_FALSE(BeginView(Second.Views()[1].Settings).ClearScreen);
	REQUIRE(Second.Views()[0].Items.size() == 1);
	CHECK(std::get<FTextDrawItem>(Second.Views()[0].Items[0]).Glyphs.front().Page == 0);
}

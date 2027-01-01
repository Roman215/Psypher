#include "Presentation/Interface/PortMark.h"

#include "Simulation/Interface/GameUpdates.h"
#include "Support/InterfaceTexts.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;
using namespace Psypher::Presentation;

namespace
{
	struct FTestUpdates final : IGameUpdates
	{
		const std::string& Running() const override { return Version; }
		const FUpdateNews& News() const override { return Known; }
		bool MayAsk() const override { return true; }
		void Ask() override {}
		void OpenPage() override {}

		std::string Version = "0.1.0";
		FUpdateNews Known;
	};
}

TEST_CASE("The port's mark is drawn clear of its pictures' edges, but for its light", "[Presentation][Updates]")
{
	const std::vector<FTexture> Pictures = FPortMark::Draw();
	REQUIRE(Pictures.size() == 3);
	for (const FTexture& Picture : Pictures)
	{
		REQUIRE(Picture.Levels.size() == 1);
		const std::vector<uint8>& Bytes = Picture.Levels.front();
		REQUIRE(Bytes.size() == std::size_t{Picture.Width} * Picture.Height * 4);
		uint8 AtEdge = 0, Most = 0;
		for (uint32 Row = 0; Row < Picture.Height; ++Row)
		{
			for (uint32 Column = 0; Column < Picture.Width; ++Column)
			{
				const uint8 Cover = Bytes[(std::size_t{Row} * Picture.Width + Column) * 4 + 3];
				const bool bEdge = Row == 0 || Column == 0 || Row + 1 == Picture.Height || Column + 1 == Picture.Width;
				Most = std::max(Most, Cover);
				if (bEdge) { AtEdge = std::max(AtEdge, Cover); }
			}
		}
		CHECK(AtEdge < 0x20);
		CHECK(0x80 < Most);
	}
}

TEST_CASE("The port's mark tells the version that runs, and a newer one in its stead", "[Presentation][Updates]")
{
	const FInterfaceLetters Letters;
	constexpr int32 View = 61;
	constexpr std::array<float, 2> Screen{800.0f, 448.0f};
	FPortMark Mark(Letters.Artwork, 7, View, Screen);
	FTestUpdates Updates;
	const auto Drawn = [&]
	{
		Mark.Follow(Updates);
		FDisplayList List;
		Mark.Draw(List);
		Mark.Step();
		return List.FinishFrame();
	};
	const auto PicturesOn = [](const FDisplayFrame& Frame)
	{
		return std::ranges::count_if(Frame.Views()[View].Items, [](const FDisplayItem& Item) { return std::holds_alternative<FShapeDrawItem>(Item); });
	};
	// It comes up, and stands within the corner.
	CHECK(Drawn().Views()[View].Items.empty());
	for (int32 Frames = 0; Frames < 30; ++Frames) { (void)Drawn(); }
	const FDisplayFrame Plain = Drawn();
	CHECK(Mark.Line() == "0.1.0");
	CHECK_FALSE(Mark.Shines());
	CHECK(PicturesOn(Plain) == 2);
	constexpr std::size_t WithItsShadow = 2;
	CHECK(CountTexts(Plain, View, "0.1.0", EGameFont::A, EReleaseId::PlayStation4Europe) == WithItsShadow);
	for (const FDisplayItem& Item : Plain.Views()[View].Items)
	{
		if (const auto* const Shape = std::get_if<FShapeDrawItem>(&Item))
		{
			for (const FShapeVertex& Corner : Shape->Vertices)
			{
				for (std::size_t Along = 0; Along < Screen.size(); ++Along)
				{
					const float At = Corner.Position[Along] * Shape->World.Rows[Along][Along] + Shape->World.Rows[3][Along];
					CHECK((0.0f < At && At <= Screen[Along] * 0.5f));
				}
			}
		}
	}

	Updates.Known = {EUpdateState::Newer, "0.2.0"};
	for (int32 Frames = 0; Frames < 40; ++Frames) { (void)Drawn(); }
	CHECK(PicturesOn(Drawn()) == 3);
	CHECK(Mark.Shines());
	CHECK(Mark.Line() == "Update Available  0.2.0");
	Updates.Known = {EUpdateState::Current};
	CHECK(PicturesOn(Drawn()) == 2);
	CHECK(Mark.Line() == "0.1.0");
}

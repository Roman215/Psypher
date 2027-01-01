#include "Presentation/BalloonShape.h"
#include "Presentation/DisplayList.h"
#include "Presentation/SceneBalloon.h"
#include "Support/GameFiles.h"
#include "Games/GameFiles.h"
#include "Support/SceneBalloonRecord.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;

namespace
{
	void MarkLayers(FDisplayList& List)
	{
		for (int L = 0; L < 4; ++L)
		{
			List.Queue(46, L, 0, ERenderTarget::Stage);
		}
	}

	void RecordShapes(Tests::FOutcome& Out, const FDisplayFrame& Frame)
	{
		const auto& Items = Frame.Views()[46].Items;
		REQUIRE(Items.size() >= 4);
		Out.U32(static_cast<uint32>(Items.size() - 4));
		int Layer = -1;
		for (const auto& Item : Items)
		{
			if (std::holds_alternative<ERenderTarget>(Item))
			{
				++Layer;
			}
			else
			{
				const auto& Shape = std::get<FShapeDrawItem>(Item);
				REQUIRE_FALSE(Shape.Texture);
				REQUIRE_FALSE(Shape.Mask);
				Tests::RecordBalloonShape(Out, Shape, Layer);
			}
		}
	}
}

TEST_CASE("Balloon tails meet the speaker bounds in every placement and paint pass", "[Scene]")
{
	const int Placement = GENERATE(0, 1, 2, 3);
	constexpr std::array<FBalloonPoint, 16> Targets{{{0, -140},
	                                                 {100, -100},
	                                                 {150, 0},
	                                                 {110, 100},
	                                                 {0, 155},
	                                                 {-110, 100},
	                                                 {-150, 0},
	                                                 {-100, -100},
	                                                 {0, 0},
	                                                 {3, 25},
	                                                 {55, 20},
	                                                 {0, -320},
	                                                 {340, 4},
	                                                 {-420, 4},
	                                                 {-10, 300},
	                                                 {50, -275}}};
	FSceneBalloonStyle Style{};
	Style.FontSize = 20;
	Style.Shapes = {0.2f, 0.6f, 0.9f, 0.8f, false, {}, EBalloonCopyOpacity::SharedFinal};
	Tests::FOutcome Out;
	for (int I = 0; I < 16; ++I)
	{
		FSceneBalloon B;
		B.Flags =
		    (std::array{1, 6, 5, 3}[I % 4] << 8) | (Placement << 16) | 1 | (I % 3 ? 4 : 0) | (I % 5 == 3 ? 0x80 : 0);
		B.Text.Width = 118.5f;
		B.Text.Height = 34.75f;
		B.Position = {-61.25f, -17.5f};
		B.Seed = I * 1327 + 91;
		B.Opacity = static_cast<uint8>(43 + I * 7);
		const auto [X, Y] = Targets[I];
		const auto [RX, RY] = std::array<FBalloonPoint, 4>{{{0, 0}, {15, 27}, {-22, 13}, {14.25f, 0}}}[I % 4];
		FBalloonActorSample Actor{{0, 0}, {{X + 4, Y - 1}, {}}};
		if (I % 5 != 2)
		{
			Actor.Speaker.Corners = std::array{FBalloonPoint{X - RX, Y - RY}, FBalloonPoint{X + RX, Y + RY}};
		}
		const auto Frame = B.PrepareFrame(&Actor, Style, Simulation::EMultiplyAdd::Rounded);
		FDisplayList List;
		MarkLayers(List);
		B.QueueGeometry(List, Frame, I + 5, static_cast<uint8>(I % 6), Style);
		Out.U32(B.RandomState);
		RecordShapes(Out, List.FinishFrame());
	}
	constexpr std::array Expected{"e7c82a32f94cab40", "28742f9b07c4c766", "5be6ef23f3fafe19", "ea3b7021a278d076"};
	CAPTURE(Placement);
	CHECK(Out.Digest() == Expected[Placement]);
}

TEST_CASE("Straight speech tails preserve their clipping near the view origin", "[Scene]")
{
	Tests::FOutcome Out;
	FSceneBalloonStyle Style{};
	Style.FontSize = 20;
	Style.Shapes = {0.2f, 0.6f, 0.9f, 0.8f, false, {}, EBalloonCopyOpacity::SharedFinal};
	constexpr std::array<FBalloonPoint, 4> Moves{{{0, 0}, {14.1875f, -12.625f}, {13.875f, 5.25f}, {-10.375f, 4.6875f}}};
	constexpr std::array<FBalloonPoint, 4> Targets{{{0, -140}, {0, -140}, {100, -100}, {-100, -100}}};
	for (std::size_t I = 0; I < Moves.size(); ++I)
	{
		const float X = Moves[I][0] + Targets[I][0], Y = Moves[I][1] + Targets[I][1];
		FSceneBalloon B;
		B.Flags = 0x10101;
		B.Seed = 91;
		B.Text.Width = 118.5f;
		B.Text.Height = 34.75f;
		B.Position = {-61.25f + Moves[I][0], -17.5f + Moves[I][1]};
		FBalloonActorSample Actor{
		    {0, 0},
		    {{X, Y},
		     std::array{FBalloonPoint{static_cast<float>(X - 8 / 1.7), static_cast<float>(Y - 6 / 1.7)},
		                FBalloonPoint{static_cast<float>(X + 8 / 1.7), static_cast<float>(Y + 6 / 1.7)}}}};
		const auto Placement = B.PrepareFrame(&Actor, Style, Simulation::EMultiplyAdd::Rounded);
		FDisplayList List;
		MarkLayers(List);
		B.QueueGeometry(List, Placement, 19, 1, Style);
		RecordShapes(Out, List.FinishFrame());
	}
	CHECK(Out.Digest() == "867164dbbc5b73ff");
}

TEST_CASE("A split balloon paint can reuse the last speaker corners", "[Scene]")
{
	Tests::FOutcome Out;
	FSceneBalloonStyle Style{};
	Style.FontSize = 20;
	Style.Shapes = {0.2f, 0.6f, 0.9f, 0.8f, false, {}, EBalloonCopyOpacity::SharedFinal};
	for (const int Kind : {1, 7})
	{
		for (const int Split : {0, 4})
		{
			FSceneBalloon B;
			B.Flags = (Kind << 8) | Split | 1;
			B.Seed = 1793;
			B.Text.Width = 70;
			B.Text.Height = 34;
			B.Position = {-40, -96};
			for (int Tick = 0; Tick < 4; ++Tick)
			{
				FBalloonActorSample Actor{{0, 0}, {{37, -21}, {}}};
				if (Tick == 1)
				{
					Actor.Speaker.Corners = std::array{FBalloonPoint{29, -32}, FBalloonPoint{45, -10}};
				}
				const auto Placement =
				    B.PrepareFrame(Tick % 2 ? &Actor : nullptr, Style, Simulation::EMultiplyAdd::Rounded);
				FDisplayList List;
				MarkLayers(List);
				B.QueueGeometry(List, Placement, Tick, 1, Style);
				Out.U32(B.RandomState);
				RecordShapes(Out, List.FinishFrame());
			}
		}
	}
	CHECK(Out.Digest() == "6dbd7663dc8bf6b7");
}

TEST_CASE("Balloon contours queue their filled and bordered primitives with shared offset copies",
          "[Presentation][Scene]")
{
	const auto Kind =
	    GENERATE(EBalloonPolygon::Triangle, EBalloonPolygon::Quad, EBalloonPolygon::Fan, EBalloonPolygon::Strip);
	const auto K = static_cast<std::size_t>(Kind);
	const FBalloonShapeStyle Style{0.2f, 0.6f, 0.9f, 0.8f, false, {}, EBalloonCopyOpacity::SharedFinal};
	Tests::FOutcome Out;
	for (uint32 I = 0; I < 24; ++I)
	{
		CAPTURE(K, I);
		std::array<FBalloonPoint, 8> Points{
		    {{-18, 31}, {-23, -18}, {0, 41}, {6, -24}, {30, 25}, {25, -15}, {48, 30}, {53, -9}}};
		if (I % 8 == 2)
		{
			Points[1] = Points[0];
		}
		const auto Count = std::array<uint32, 4>{3, 4, 7, 3 + I % 6}[K];
		FBalloonPaint Paint;
		Paint.Theme = static_cast<uint8>(I % 6);
		Paint.Progress = (I % 5) * 0.25f;
		Paint.Alternate = I % 8 >= 4;
		Paint.Fallback = I % 7 == 3;
		if (I & 4)
		{
			Paint.Opacity = static_cast<uint8>(29 + I * 7);
		}
		Paint.SplitLayers = (I & 2) == 0;
		const auto Surface = I % 2 ? EBalloonSurface::Fill : EBalloonSurface::Border;
		const int32 Layer = Paint.SplitLayers ? 3 : I % 2;
		FDisplayList List;
		List.Settings[46].Order = static_cast<uint32>(ELayerOrder::Ascending);
		List.Queue(46, Layer, 0, ERenderTarget::Stage);
		QueueBalloonPolygon(List, 46, Kind, std::span(Points).first(Count), Surface, Paint, Style);
		List.Queue(46, Layer, 0, ERenderTarget::Frame);
		const auto Frame = List.FinishFrame();
		const auto& Items = Frame.Views()[46].Items;
		REQUIRE(std::holds_alternative<ERenderTarget>(Items.front()));
		REQUIRE(std::holds_alternative<ERenderTarget>(Items.back()));
		Out.U32(static_cast<uint32>(Items.size() - 2));
		for (std::size_t J = 1; J + 1 < Items.size(); ++J)
		{
			const auto& Item = std::get<FShapeDrawItem>(Items[J]);
			CHECK(Item.Vertices.data() == std::get<FShapeDrawItem>(Items[1]).Vertices.data());
			Tests::RecordBalloonShape(Out, Item, Layer);
		}
	}
	constexpr std::array Expected{"7713629d23fb5634", "85f420a7d5fb483b", "01b0406c19287056", "013195822cbb3725"};
	CHECK(Out.Digest() == Expected[K]);
}

TEST_CASE("Refined speech body styles reproduce the original frame meshes", "[Presentation][Scene][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Bytes = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Bytes);
	const auto Params = ReadRefinedParameters(*Bytes, EPlatform::PlayStation4);
	REQUIRE(Params);
	auto Style = FSceneBalloonStyle::Read(*Params);
	Style.Shapes.CopyOpacity = EBalloonCopyOpacity::SharedFinal;
	const int Kind = GENERATE(1, 2, 3, 5, 6);
	Tests::FOutcome Out;
	for (unsigned I = 0; I < 12; ++I)
	{
		FSceneBalloon B;
		B.Flags = (Kind << 8) | 0xf0000 | (I & 1 ? 4 : 0) | (I & 2 ? 0x80 : 0);
		B.Text.Width = std::array{12.f, 175.f, 340.f, 58.25f, 235.5f}[I % 5];
		B.Text.Height = std::array{34.f, 68.25f, 102.5f}[I % 3];
		B.Position = {(static_cast<int>(I) - 9) * 12.75f, -60.375f + I};
		B.Seed = 0x9e3779b9u * I + 731;
		B.Opacity = static_cast<uint8>(23 + I * 6);
		const auto Placement = B.PrepareFrame(nullptr, Style, Simulation::EMultiplyAdd::Rounded);
		FDisplayList List;
		MarkLayers(List);
		B.QueueGeometry(List, Placement, std::array{0, 3, 13, 18, 41}[I % 5],
		                std::array<uint8, 6>{1, 3, 2, 4, 5, 0}[I % 6], Style);
		Out.U32(B.RandomState);
		RecordShapes(Out, List.FinishFrame());
	}
	CAPTURE(Kind);
	constexpr std::array Expected{"", "eb92c84df26d7265", "c35c0f92590c47d0", "53f0389b15ab75f6",
	                              "", "eb12add2ec2d2380", "8bc839db46761725"};
	CHECK(Out.Digest() == Expected[Kind]);
}

TEST_CASE("Enhanced balloon fills and borders retain each round's vertex opacity", "[Presentation][Scene]")
{
	const auto Surface = GENERATE(EBalloonSurface::Fill, EBalloonSurface::Border);
	const auto Source = GENERATE(255, 128, 0);
	const FBalloonShapeStyle Style{0.2f, 0.6f, 0.9f, 0.8f, false, {}};
	REQUIRE(Style.CopyOpacity == EBalloonCopyOpacity::PerRound);
	FBalloonPaint Paint;
	Paint.Opacity = static_cast<uint8>(Source);
	constexpr std::array<FBalloonPoint, 3> Triangle{{{0, 0}, {20, 0}, {0, 20}}};
	FDisplayList List;
	QueueBalloonPolygon(List, 46, EBalloonPolygon::Triangle, Triangle, Surface, Paint, Style);
	const auto Frame = List.FinishFrame();
	const auto& Items = Frame.Views()[46].Items;
	const std::size_t FirstOffset = Surface == EBalloonSurface::Fill ? 1 : 0;
	REQUIRE(Items.size() == FirstOffset + 17);
	const auto CheckAlpha = [&](std::size_t Index, int Alpha) {
		const auto& Shape = std::get<FShapeDrawItem>(Items[Index]);
		REQUIRE_FALSE(Shape.Vertices.empty());
		for (const auto& Vertex : Shape.Vertices) { REQUIRE(Vertex.Colour[3] == Alpha); }
	};
	if (FirstOffset) { CheckAlpha(0, Source); }
	const auto Expected = Source == 255 ? std::array{229, 183, 146, 117} :
		(Source == 128 ? std::array{115, 92, 73, 58} : std::array{0, 0, 0, 0});
	for (std::size_t Round = 0; Round < Expected.size(); ++Round)
	{
		const auto First = FirstOffset + Round * 4;
		for (std::size_t Copy = First; Copy < First + 4; ++Copy)
		{
			CheckAlpha(Copy, Expected[Round]);
			CHECK(std::get<FShapeDrawItem>(Items[Copy]).Vertices.data() ==
				std::get<FShapeDrawItem>(Items[First]).Vertices.data());
		}
	}
	CheckAlpha(Items.size() - 1, Source);
}

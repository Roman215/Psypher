#include "Games/GameFiles.h"
#include "Presentation/CircularShadow.h"
#include "Presentation/DisplayList.h"
#include "Presentation/StageShadow.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageGeometry.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/StageCameraDrive.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	FFloorFields Floor()
	{
		FFloorFields F;
		F.ShadowType = 1;
		F.Point0 = {-80, 24};
		F.Point1 = {112, 48};
		F.ShadowL = {32, 18, 220, 140, 29, 50, 0.5f};
		F.ShadowR = {48, 11, 198, 110, 7, -30, 0.75f};
		F.LinkXL = F.LinkXR = 100000;
		return F;
	}

	void Float(Tests::FOutcome& Out, float Value) { Out.U32(Simulation::FloatBits(Value)); }

	void Record(Tests::FOutcome& Out, const FStageShadowFloor& Floor)
	{
		Out.U32(Floor.Type);
		Out.U32(Floor.Group);
		for (const auto& End : {Floor.Left, Floor.Right})
		{
			Float(Out, End.Position[0]);
			Float(Out, End.Position[1]);
		}
		const auto& L = Floor.Left.Shape;
		const auto& R = Floor.Right.Shape;
		for (float V : {L.H0, R.H0, L.H1, R.H1}) { Float(Out, V); }
		for (uint8 V : {L.A0, R.A0, L.A1, R.A1, L.A2, R.A2}) { Out.U8(V); }
		Out.U16(0);
		for (float V : {L.Angle, R.Angle, L.Scale, R.Scale, Floor.Left.LinkX, Floor.Right.LinkX}) { Float(Out, V); }
		Out.U32(static_cast<uint32>(Floor.Fade) | (Floor.Left.Open << 1) | (Floor.Right.Open << 2));
	}

	void Record(Tests::FOutcome& Out, const FDisplayFrame& Frame, uint32 View = 41)
	{
		for (const auto& Item : Frame.Views()[View].Items)
		{
			const auto& Shape = std::get<FShapeDrawItem>(Item);
			REQUIRE(Shape.Texture == FTextureReference{17, 1});
			REQUIRE(Shape.Kind == static_cast<uint32>(EShapeKind::TriangleFan));
			REQUIRE(Shape.Flags == ShapeDrawFlags::Bilinear);
			REQUIRE(Shape.Blend == 2);
			REQUIRE(Shape.Vertices.size() == 6);
			for (const auto& Vertex : Shape.Vertices)
			{
				for (float V : Vertex.Position) { Float(Out, V); }
				for (uint8 V : Vertex.Colour) { Out.U8(V); }
				for (float V : Vertex.Texel) { Float(Out, V); }
			}
		}
	}

	void SetCamera(FDisplayList& List)
	{
		List.Settings[41].Clip.Rows = {{{0.625f, 0.125f, 0.25f, 0}, {-0.375f, 0.875f, 0.5f, 0},
			{0, 0, 1, 0}, {3.25f, -4.5f, 0, 1}}};
		List.Settings[41].Viewport.Rows = {{{3, 0, 0, 0}, {0, -2, 0, 0}, {0, 0, 1, 0}, {15, 42, 0, 1}}};
	}

	void CheckObjectPass(const FDisplayFrame& Frame)
	{
		const auto& Items = Frame.Views()[0].Items;
		REQUIRE(Items.size() == 6);
		REQUIRE(std::get<ERenderTarget>(Items.front()) == ERenderTarget::Stage);
		REQUIRE(std::get<ERenderTarget>(Items.back()) == ERenderTarget::Frame);
		const auto& Black = std::get<FShapeDrawItem>(Items[1]);
		REQUIRE(Black.Kind == static_cast<uint32>(EShapeKind::Rectangles));
		REQUIRE(Black.Vertices.size() == 2);
		CHECK(Black.Vertices[0].Position == std::array<float, 3>{-400, -224, 0});
		CHECK(Black.Vertices[1].Position == std::array<float, 3>{400, 224, 0});
		for (const auto& V : Black.Vertices) { CHECK(V.Colour == std::array<uint8, 4>{0, 0, 0, 255}); }
		Tests::FOutcome Out;
		for (std::size_t I = 2; I + 1 < Items.size(); ++I)
		{
			const auto& Shape = std::get<FShapeDrawItem>(Items[I]);
			REQUIRE(Shape.Texture == FTextureReference{20, 1});
			for (uint32 V : {0u, 3u, 0u, Shape.Kind, static_cast<uint32>(Shape.Blend), static_cast<uint32>(Shape.AddressU),
				static_cast<uint32>(Shape.AddressV), Shape.Flags, 1u, static_cast<uint32>(Shape.Vertices.size())})
			{
				Out.U32(V);
			}
			for (const auto& Row : Shape.World.Rows)
			{
				for (float V : Row) { Float(Out, V); }
			}
			for (const auto& Vertex : Shape.Vertices)
			{
				for (float V : Vertex.Position) { Float(Out, V); }
				for (auto V : Vertex.Colour) { Out.U8(V); }
				for (float V : Vertex.Texel) { Float(Out, V); }
			}
		}
		CHECK(Out.Digest() == "cbba5f681d32f177");
	}

	void CheckWinterhornCamera(const FStageCameraLayout& Layout, std::span<const FStageShadowFloor> Floors)
	{
		REQUIRE(Layout.CharacterView == 15u);
		const uint32 View = *Layout.CharacterView;
		FDisplayList List;
		ApplyStageCamera(List, Layout, {{660,-1120,1}, {7.25f,-33.125f}, {}});
		auto& Settings = List.Settings[View];
		auto Projection = Simulation::FMatrix44::Identity();
		Projection.Rows[0][0] = 1.f/512;
		Projection.Rows[1][1] = -1.f/256;
		SetProjection(Settings, Projection);
		SetViewport(Settings, 0, 0, 1024, 512);
		// At unit zoom this fixture's pixel matrix is a pure translation.
		REQUIRE(Settings.Pixels.Rows[0][0] == 1.f);
		REQUIRE(Settings.Pixels.Rows[1][1] == 1.f);
		auto Inverse = Simulation::FMatrix44::Identity();
		Inverse.Rows[3][0] = -Settings.Pixels.Rows[3][0];
		Inverse.Rows[3][1] = -Settings.Pixels.Rows[3][1];
		const auto Visible = VisibleStageShadowFloors(Floors, StageShadowViewOf(Layout, StageLaneBounds(Inverse, 1024, 512)));
		REQUIRE(Visible.size() == 10);
		Tests::FOutcome Records, Packets;
		for (const auto& F : Visible)
		{
			Record(Records, F);
			QueueStageShadow(List, F, {View, {17, 1}, 0.5f, 64, 0, 36, {}}, {20, 32, 64, 0.3f, -1, 0.6f});
		}
		CHECK(Records.Digest() == "a25ee8ee0f36e177");
		const auto Frame = List.FinishFrame();
		REQUIRE(Frame.Views()[View].Items.size() == 48);
		Record(Packets, Frame, View);
		CHECK(Packets.Digest() == "c5ec506e300ad6ff");
	}
}

TEST_CASE("Visible stage shadow floors match the original selection and lap order", "[Presentation]")
{
	constexpr std::array<std::string_view, 13> Expected = {"c0ef387742154fd5", "ef0d0df90be4ddac",
		"96b6f36e236aaee0", "88f52fc981595d52", "13dfee7e8a8e2ea6", "57586c417d6ad842", "86a69a78103f82b5",
		"bb761f17b343f1d4", "2620b91ebc550fe5", "7f4815039e9509a8", "1ad61d1673322465", "d25d5015b11d5841",
		"d2fe334397e66ff3"};
	constexpr std::array<std::array<float, 3>, 11> Extents{{{-340, 0, 90}, {-120, -201, 60}, {-98, -25, 73},
		{-28, 190, 88}, {4, 0, 0}, {33, 130, 47}, {99, -110, 1}, {145, 40, 80}, {180, 0, 30}, {310, -20, 45},
		{70, -24, -50}}};
	for (int N = 0; N < 13; ++N)
	{
		INFO("case " << N);
		const bool Loop = N >= 3 && N != 12;
		const float L = static_cast<float>((N - 4) * 61);
		FStageShadowView View{L, L + 90, -12, 32, Loop, 320, N % 2 ? 320.f : 200.f, 85};
		if (N == 0 || N == 12) { View = {}; }
		std::vector<FStageShadowFloor> Floors;
		for (int I = 0; I < (N == 12 ? 78 : 11); ++I)
		{
			const auto [X, Y, Width] = Extents[N == 12 ? 2 : I];
			auto F = Floor();
			F.ShadowGroup = static_cast<uint8>(I);
			F.ShadowType = static_cast<uint8>((N == 12 ? 2 : I) % 4);
			F.Point0 = {X, Y};
			F.Point1 = {X + Width, Y + 8};
			if (N == 12)
			{
				F.Point0 = {static_cast<float>(I - 32), 0};
				F.Point1 = {static_cast<float>(I - 31), 0};
			}
			Floors.push_back(PrepareStageShadowFloor(F, N == 12 || I % 2 == 0 ? std::optional{0u} : std::nullopt,
				N != 12 && I % 3 == 0 ? std::optional{0u} : std::nullopt, -200, 200, Loop));
		}
		Tests::FOutcome Out;
		for (const auto& F : VisibleStageShadowFloors(Floors, View)) { Record(Out, F); }
		CHECK(Out.Digest() == Expected[N]);
	}
}

TEST_CASE("Vertical stage shadows match the composite fans at exposed and cut ends", "[Presentation]")
{
	constexpr std::array<std::string_view, 24> Expected = {"3093ccca96835867", "7ad1a1eba40f19c2", "162874e421778d41",
		"99fc4680356e4044", "2d2dbc26aacb96d2", "935c568ebd0630af", "a2f51e3ea13d5d8b", "e3cf04c3dc888787",
		"0681ebcf61749644", "41752304803ff6c6", "ea3ada39e37eb4c5", "94aeacb01a0dc552", "1efed4372488a4c4",
		"9e0e04770d42a530", "58c3aeff7930f8d8", "e73ae81f9dbb185c", "11ca720420bf327e", "c698c2ced03ab418",
		"9271484c5ae76be3", "d36343ee655fe617", "da39a3ee5e6b4b0d", "da39a3ee5e6b4b0d", "da39a3ee5e6b4b0d",
		"da39a3ee5e6b4b0d"};
	constexpr std::array Widths{192.f, 64.f, 20.f, 128.f, 400.f, 119.75f};
	constexpr std::array Cuts{0.f, 5.5f, 18.f, 64.f};
	constexpr std::array<std::array<float, 2>, 6> Links{{{100000,100000}, {0,0}, {7.5f,72}, {16,16}, {28,100000}, {-600,-500}}};
	for (int N = 0; N < 24; ++N)
	{
		INFO("case " << N);
		auto F = Floor();
		F.Point0 = {-80.f + static_cast<float>(N) * 0.375f, 24.75f};
		F.Point1 = {F.Point0[0] + Widths[N % 6], 48.125f};
		F.LinkXL = Links[N / 4][0];
		F.LinkXR = Links[N / 4][1];
		const auto Segment = PrepareStageShadowFloor(F, !(N & 1) ? std::optional{0u} : std::nullopt,
			!(N & 2) ? std::optional{0u} : std::nullopt, -900, 900, false);
		FDisplayList List;
		if (N % 3) { SetCamera(List); }
		QueueVerticalStageShadow(List, Segment, {41, {17, 1}, 0.5f, 64, Cuts[N % 4], 36, {}});
		Tests::FOutcome Out;
		Record(Out, List.FinishFrame());
		CHECK(Out.Digest() == Expected[N]);
	}
}

TEST_CASE("Stage shadow profiles match normal, reversed and fading composite fans", "[Presentation]")
{
	// Digests of the original's complete vertex packets, made by the oracle.
	constexpr std::string_view Empty = "da39a3ee5e6b4b0d";
	constexpr std::array<std::string_view, 54> Expected{
		"7b29e0440399f0d7", "f7b4948b12bfe642", "bebc00196674f8e6", "9fcc4fce488f869b", "da39a3ee5e6b4b0d",
		"d0fe85c1c48a826e", "f9fe85ce62ec3f9b", "77ee9e666fd9def5", "1c92574e3edddd30", "bb838da43190ecfa",
		"8f7468d238c442f3", "da39a3ee5e6b4b0d", "af6ec663087a0747", "10c3a3523a44d735", "d32eb7e0245cb4ac",
		"9acccf6564cbe1ba", "d32eb7e0245cb4ac", "6e3bbf3356508c0f", "d32eb7e0245cb4ac", "9acccf6564cbe1ba",
		"d32eb7e0245cb4ac", "a1af7b39bfcd8b0d", "892375392fb7ddb9", "cda969dfc17dba5a", "8f7468d238c442f3",
		"da39a3ee5e6b4b0d", "514117f6fabfeb39", "33ef66280fd3e503", "90b1d060f738dad8", "4f186183da3238d9",
		"bebc00196674f8e6", "122ad4f740984fcf", Empty, "46ade47dcfabb09f", "ca3961d8702b9be1",
		Empty, Empty, Empty, Empty, Empty, Empty, Empty,
		"ca8947ab1a0bc791", "d0a9238daa0e0f6f", "1102b97b41e4f57c", "86e45ea70aae012b", "9f1d743664022b3e",
		"2e5a0d8d24db97f6", "aa4aa2054b6dacd3", "91b291c2a53d6928", "d51b8fb72c8cc2ae", "227695128f7fdb6f",
		"c5dc579af609fc13", Empty};
	constexpr std::array<std::array<float, 2>, 7> Angles{{{50,-30}, {130,-150}, {50,-150}, {130,-30},
		{90,0}, {-89.99f,0}, {-180,180}}};
	constexpr std::array<uint8, 6> Types{0, 2, 1, 0, 2, 3};
	for (int N = 0; N < 54; ++N)
	{
		CAPTURE(N);
		auto F = Floor();
		F.ShadowType = N < 42 ? Types[N / 7] : static_cast<uint8>(N % 3);
		F.ShadowFade = N >= 14 && N < 35;
		if (N >= 42)
		{
			F.Point0 = {-87.8125f, -17.3f};
			F.Point1 = {104.125f, 38.7f};
			F.ShadowL = {9.9f, 7.25f, 17, 0, 253, 0, 0.231f};
			F.ShadowR = {54.625f, 22.93f, 241, 255, 63, 0, 0.807f};
			F.ShadowFade = N >= 48;
		}
		F.ShadowL.Angle = Angles[N % 7][0];
		F.ShadowR.Angle = Angles[N % 7][1];
		if (N % 4 == 3) { F.LinkXL = 7.5f; F.LinkXR = 72; }
		const auto Segment = PrepareStageShadowFloor(F, !(N & 1) ? std::optional{0u} : std::nullopt,
			!(N & 2) ? std::optional{0u} : std::nullopt, -200, 200, false);
		FDisplayList List;
		if (N % 2) { SetCamera(List); }
		QueueStageShadow(List, Segment, {41, {17, 1}, 0.5f, 64, N % 4 == 3 ? 18.f : 0.f, 36, {}},
			{20, 32, 64, N % 5 == 1 ? 0.f : 0.3f, -1, 0.6f});
		auto Frame = List.FinishFrame();
		Tests::FOutcome Out;
		Record(Out, Frame);
		CHECK(Out.Digest() == Expected[N]);
	}
}

TEST_CASE("Stage floor shadows match the original Winterhorn and Valentine composites", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const bool Valentine = GENERATE(false, true);
	const auto Bytes = Files->Read(Valentine ? "Stage/Valentine/Area54_19.osb" : "Stage/Winterhorn/Area52_b_20.osb");
	REQUIRE(Bytes);
	const auto Tree = ReadItemTree(*Bytes, ReleasePlatform(Release));
	REQUIRE(Tree);
	std::vector<FFloorFields> Source;
	const auto Visit = [&](auto&& Self, const FItem& Item) -> void {
		if (const auto* Floor = std::get_if<FFloorFields>(&Item.Fields))
		{
			Source.push_back(*Floor);
		}
		for (const FItem& Child : Item.Children) { Self(Self, Child); }
	};
	Visit(Visit, Tree->Root);
	if (Valentine)
	{
		REQUIRE(Source.size() == 2);
		const auto Linked = BuildStageShadowFloors(Source, {964, 2156, false, 1000, 1000});
		const auto Visible = VisibleStageShadowFloors(Linked, {964, 2156, -471, 323, false, 1000, 1000, 500});
		REQUIRE(Visible.size() == 2);
		FDisplayList List;
		SetCamera(List);
		for (const auto& F : Visible)
		{
			QueueStageShadow(List, F, {41, {17, 1}, 0.5f, 64, 0, 36, {}}, {20, 32, 64, 0.3f, -1, 0.6f});
		}
		auto Frame = List.FinishFrame();
		REQUIRE(Frame.Views()[41].Items.size() == 12);
		Tests::FOutcome Out;
		Record(Out, Frame);
		CHECK(Out.Digest() == "b4e42b263d17b9e6");
		return;
	}
	REQUIRE(Source.size() == 35);
	const auto Geometry = BuildStageGeometry(*Tree, {});
	REQUIRE(Geometry);
	const auto& Layout = *Geometry;
	REQUIRE(Layout.Floors);
	const auto Linked = StageShadowFloorsOf(Layout.Floors->LinkedFloors(), Layout.Bounds.Left, Layout.Bounds.Right, Layout.Loop);
	CheckWinterhornCamera(Layout, Linked);
	const auto Visible = VisibleStageShadowFloors(Linked, {0, 1350, -1600, 950, false, 1000, 1000, 500});
	REQUIRE(Visible.size() == 34);
	Tests::FOutcome Records;
	FDisplayList List;
	SetCamera(List);
	BeginStageShadowTarget(List);
	FCircularShadow Shadow;
	Shadow.StageX = 370;
	Shadow.SpriteY = -1160;
	FStageFloorContact Contact;
	Shadow.GroundY = Layout.Floors->HeightAt(Shadow.StageX, Shadow.SpriteY, {}, &Contact);
	REQUIRE(Shadow.GroundY == -1120);
	Shadow.RadiusX = 220;
	Shadow.RadiusY = 24;
	Shadow.Alpha = 189;
	FCircularShadowView View;
	View.Picture = 20;
	View.TextureSize = {128, 64};
	View.Placement.X = 400;
	View.CameraZoom = 1.0f;
	REQUIRE(Contact.LinkedFloor);
	QueueCircularStageShadow(List, Shadow, {0.301f, 400, 400, 20, 32, 0.5f}, View, Linked, *Contact.LinkedFloor);
	EndStageShadowTarget(List);
	for (const auto& F : Visible)
	{
		REQUIRE(F.Type == 1);
		REQUIRE_FALSE(F.Fade);
		Record(Records, F);
		QueueStageShadow(List, F, {41, {17, 1}, 0.5f, 64, 0, 36, {}}, {20, 32, 64, 0.3f, -1, 0.6f});
	}
	CHECK(Records.Digest() == "b7a57137989c7159");
	const auto Frame = List.FinishFrame();
	CheckObjectPass(Frame);
	REQUIRE(Frame.Views()[41].Items.size() == 153);
	Tests::FOutcome Out;
	Record(Out, Frame);
	CHECK(Out.Digest() == "a7eea13e8e8d9a6d");
}

TEST_CASE("Stage floor links use the first free opposite endpoint and snap loop seams", "[Presentation]")
{
	constexpr std::array<std::array<int, 5>, 12> Input{{
		{2,5,50,8,0}, {52,9,105,5,0}, {108,6,199,7,0}, {8,5,50,8,1}, {52,9,106,5,1}, {50,12,109,3,0},
		{2,9,195,10,2}, {0,20,200,20,1}, {230,0,260,0,0}, {276,0,320,0,0}, {400,0,420,0,0}, {420,0,400,0,0}}};
	std::vector<FFloorFields> Floors;
	for (const auto& Row : Input)
	{
		auto F = Floor();
		F.Point0 = {static_cast<float>(Row[0]), static_cast<float>(Row[1])};
		F.Point1 = {static_cast<float>(Row[2]), static_cast<float>(Row[3])};
		F.Flags = Row[4];
		F.ShadowGroup = static_cast<uint8>(Floors.size());
		Floors.push_back(F);
	}
	Floors.back().Point1 = {400.5f, 0.5f};
	constexpr std::array Periods{0.f, 200.f, 210.f};
	constexpr std::array<std::string_view, 3> Records{"525dd9177c1994e5", "645760555543a754", "0a7fa3e1562b5cc5"};
	for (int N = 0; N < 3; ++N)
	{
		const bool Loop = N != 0;
		const float Period = Loop ? Periods[N] : 200;
		const auto Stage = BuildStageShadowFloors(Floors, {0, 200, Loop, 200, Period});
		Tests::FOutcome Links;
		for (const auto& Floor : Stage)
		{
			for (auto Index : {Floor.Left.Neighbour, Floor.Right.Neighbour})
			{
				Links.U32(Index ? static_cast<uint32>(*Index) : UINT32_MAX);
			}
		}
		CHECK(Links.Digest() == (Loop ? "ea7ce8fe18e04e7d" : "860fb20ba25cf4b4"));
		const auto Visible = VisibleStageShadowFloors(Stage, {-500, 500, -100, 100, Loop, 200, Period, 100});
		Tests::FOutcome Out;
		for (const auto& F : Visible) { Record(Out, F); }
		CHECK(Out.Digest() == Records[N]);
	}
}

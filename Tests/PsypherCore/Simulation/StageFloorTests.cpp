#include "Simulation/StageFloors.h"
#include "Presentation/DisplayList.h"
#include "Presentation/StageShadow.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/StageCamera.h"
#include "Support/StageCameraDrive.h"

#include <bit>
#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	std::vector<FFloorFields> Platforms()
	{
		struct FLine { float X, Y, EndX, EndY; uint32 Flags; };
		constexpr FLine Lines[] = {
			{0,32,82,67,0}, {83,68,191,36,0}, {192,36,256,60,0}, {33,-16,117,-24,1},
			{110,-20,180,3,3}, {18,34,18,76,1}, {8,78,20,90,2}, {128,95,216,88,0x100},
			{116,-10,70,-29,0xc01}, {0,111,256,112,0}, {42,-16,70,-16,1}
		};
		std::vector<FFloorFields> Result;
		for (const auto& L : Lines)
		{
			const auto I = Result.size();
			auto& F = Result.emplace_back();
			F.Point0 = {L.X, L.Y};
			F.Point1 = {L.EndX, L.EndY};
			F.Flags = L.Flags;
			F.Material = static_cast<int32>(I + 2);
			F.ShadowGroup = static_cast<uint8>(I);
			F.ShadowType = static_cast<uint8>(I % 4);
			F.LinkXL = I % 2 ? 100000.f : 18.f;
			F.LinkXR = I % 3 ? 100000.f : 11.f;
		}
		return Result;
	}

	void AddMovingFloors(FStageFloorCollision& Collision)
	{
		const FMovingFloor Moving[] = {
			{{-23,3},{15,9},true,true,true,25,2,3,8}, {{480,22},{560,34},false,true,true,26,3,3,9},
			{{95,-55},{70,-47},true,false,false,27,4,3,10}, {{30,-96},{30,-50},false,true,true,28,5,3,11},
			{{-40,74},{-4,61},false,false,false,29,6,3,12}, {{550,54},{561,67},false,false,false,30,7,3,13}
		};
		for (auto& F : Moving) { Collision.AddMovingFloor(F); }
	}

	void RecordContact(Tests::FOutcome& Out, const FStageFloorCollision& Floors, float X, float Y, FStageFloorProbe Probe = {})
	{
		FStageFloorContact C;
		const float Height = Floors.HeightAt(X, Y, Probe, &C);
		REQUIRE(Height == C.Position[1]);
		auto Float = [&](float N) { Out.U32(std::bit_cast<uint32>(N)); };
		Float(C.Position[0]);
		Float(C.Position[1]);
		Out.U32(C.Material);
		Float(C.LeftDistance);
		Float(C.RightDistance);
		Out.U8(C.ShadowGroup);
		Out.U8(C.ShadowType);
		Out.U16(C.FloorView);
		Out.U16(C.RideThrough);
		Out.U32(C.LinkedFloor ? static_cast<uint32>(Floors.LinkedFloors()[*C.LinkedFloor].SourceIndex) : ~0u);
		Out.U16(C.Owner);
		Out.U8(C.Box);
		Out.U8(C.Edge);
		Float(C.EdgeFraction);
	}
}

TEST_CASE("Stage floor contacts follow stacked surfaces and moving platforms across the seam", "[Simulation]")
{
	const auto Active = Platforms();
	for (bool Loop : {false, true})
	{
		CAPTURE(Loop);
		FStageCameraLayout Layout;
		Layout.Loop = Loop;
		Layout.StageWidth = 512;
		Layout.Bounds = {0,-200,256,300};
		Layout.CharacterView = 1;
		Layout.Lanes.emplace_back().LoopX = 256;
		std::vector<FStageFloorItem> Items;
		for (const auto& F : Active) { Items.push_back({F, static_cast<int16>(Items.size() + 100)}); }
		auto Linked = LinkStageFloors(Items, Loop, 256.f, 256);
		auto Collision = FStageFloorCollision::Build(Layout, std::move(Linked));
		REQUIRE(Collision);
		AddMovingFloors(*Collision);
		Tests::FOutcome Out;
		constexpr int X[] = {-512,-300,-18,0,18,30,33,42,70,82,95,116,129,191,242,256,277,490,512,822};
		constexpr int Y[] = {-100,-52,-16,0,36,60,111,145};
		constexpr uint32 Masks[] = {0,1,2,4,128,256};
		for (int N = 0; N < 384; ++N)
		{
			FStageFloorProbe Probe{Masks[N/9%6], std::array{0.f,12.f,30.f}[N%3]};
			if (N%7 == 0)
			{
				Probe.Accept = [](const FStageFloorSegment& F, const void*) { return !(F.Flags & 2); };
			}
			RecordContact(Out, *Collision, static_cast<float>(X[N%20]), static_cast<float>(Y[(N/20+N)%8]), Probe);
		}
		CHECK(Out.Digest() == (Loop ? "c2d58a4564ea47f8" : "df2bfdc1785f9c81"));
	}
}

TEST_CASE("A moving floor pass reuses slots and observes the stage collision capacity", "[Simulation]")
{
	FStageCameraLayout Layout;
	Layout.Loop = true;
	Layout.StageWidth = 512;
	auto Floors = FStageFloorCollision::Build(Layout, {});
	REQUIRE(Floors);
	for (int I = 0; I < 2; ++I)
	{
		Floors->AddMovingFloor({{10,60},{30,60},true,false,false,static_cast<int16>(8+I),0,2,41+I});
	}
	Floors->BeginMovingFloors();
	Floors->AddMovingFloor({{-10,24},{16,24},true,false,false,25,6,2,99});
	Tests::FOutcome Out;
	for (float X : {3.f,507.f}) { RecordContact(Out, *Floors, X, 0); }
	for (int I = 0; I < 189; ++I) { Floors->AddMovingFloor({{15,200},{30,200},false,false,false,3,1,0,8}); }
	Floors->AddMovingFloor({{495,11},{525,11},true,false,false,4,2,3,16});
	Floors->AddMovingFloor({{44,9},{66,9},true,false,false,5,2,0,15});
	CHECK(Floors->Segments().size() == FStageFloorCollision::Capacity);
	for (float X : {501.f,7.f,56.f}) { RecordContact(Out, *Floors, X, 0); }
	CHECK(Out.Digest() == "7db6cb6b5e4b8771");
}

TEST_CASE("Rebuilding stage geometry respects active items and preserves the previous floor list on failure", "[Simulation]")
{
	FItemTree Tree;
	Tree.Root.Kind = EItemKind::StageTree;
	FStageFields Definition;
	Definition.CamLimitMax = {100, 100};
	auto& Stage = Tree.Root.Children.emplace_back(FItem{EItemKind::Stage, {}, 0, Definition, {}});
	FLaneFields Lane;
	Lane.CharaLane = true;
	auto& Plane = Stage.Children.emplace_back(FItem{EItemKind::Lane, {}, 0, Lane, {}});
	FFloorFields Floor;
	Floor.Point0 = {10, 45};
	Floor.Point1 = {90, 45};
	Plane.Children.push_back({EItemKind::Floor, "bottom", 0, Floor, {}});
	Floor.Point0[1] = Floor.Point1[1] = 12;
	Plane.Children.push_back({EItemKind::Floor, "top", 0, Floor, {}});
	Plane.Children.push_back({EItemKind::CameraLimit, "limit", 0, FCameraLimitFields{{0,30},{100,40}}, {}});
	auto Layout = BuildStageGeometry(Tree, [](const FItem& I) { return I.Label == "bottom"; });
	REQUIRE(Layout);
	CHECK(Layout->Ground.empty());
	CHECK(Layout->Bounds.Bottom == 100);
	FStageFloorContact C;
	CHECK(Layout->Floors->HeightAt(50, 0, {}, &C) == 45);
	CHECK(C.FloorView == 1);
	std::vector<FStageFloorItem> Overflow(FStageFloorCollision::Capacity + 1, {Floor});
	REQUIRE(Layout->BindFloors(Overflow));
	CHECK(Layout->Floors->HeightAt(50, 0) == 45);
}

TEST_CASE("Retail floor geometry supplies player camera landings and stage shadow contacts", "[Simulation][GameData]")
{
	using namespace Psypher::Presentation;
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Platform = ReleasePlatform(Release);
	struct FArea { const char* Path; float X, Y; const char* Contacts; const char* Ticks; };
	const FArea Areas[] = {
		{"Stage/Winterhorn/Area52_b_20.osb",370,-1160,"cb11bae1f1e95df4","9362cdfc9ce16019"},
		{"Stage/Valentine/Area54_19.osb",1200,-300,"96bd3287a1426c89","28e6f6b3f45226ff"}
	};
	for (const auto& Area : Areas)
	{
		CAPTURE(Area.Path);
		const auto Bytes = Files->Read(Area.Path);
		REQUIRE(Bytes);
		const auto Tree = ReadItemTree(*Bytes, Platform);
		REQUIRE(Tree);
		const auto Built = BuildStageGeometry(*Tree, {});
		REQUIRE(Built);
		const auto& Layout = *Built;
		REQUIRE(Layout.Floors);
		std::vector<FFloorFields> Source;
		const auto Visit = [&](auto&& Self, const FItem& Item) -> void {
			if (const auto* F = std::get_if<FFloorFields>(&Item.Fields)) { Source.push_back(*F); }
			for (const auto& Child : Item.Children) { Self(Self, Child); }
		};
		Visit(Visit, Tree->Root);
		const auto& Floors = *Layout.Floors;
		const auto Shadows = StageShadowFloorsOf(Floors.LinkedFloors(), Layout.Bounds.Left, Layout.Bounds.Right, Layout.Loop);
		Tests::FOutcome Contacts, Ticks;
		for (const auto& F : Source)
		{
			for (float T : {0.f,0.375f,1.f})
			{
				const float X = F.Point0[0] + (F.Point1[0]-F.Point0[0])*T;
				const float Y = F.Point0[1] + (F.Point1[1]-F.Point0[1])*T;
				for (float DY : {-35.f,0.f,7.f}) { RecordContact(Contacts, Floors, X, Y+DY); }
				FStageFloorContact Contact;
				Floors.HeightAt(X, Y, {}, &Contact);
				if (Contact.LinkedFloor) { CHECK(Shadows.at(*Contact.LinkedFloor).Type == Contact.ShadowType); }
			}
		}
		CHECK(Contacts.Digest() == Area.Contacts);
		FDisplayList List;
		FPlayerCameraStyle Style{4,{88,200,2,196},{220,300,2,250},2000};
		FStageCameraSequence Camera;
		Simulation::FMersenneTwister Random;
		FStageCameraPlayer Player{{Area.X, Area.Y}, {}, {}};
		EnterStageCamera(List, Layout, Camera, &Player);
		FPlayerCameraTracking Tracking;
		Tracking.Reset(Player);
		for (int N = 0; N < 48; ++N)
		{
			FPlayerCameraFrame Frame{};
			Frame.Motion.Position = {Area.X + N*8, Area.Y - (N%8)*14};
			Frame.Motion.PreviousX = Frame.Motion.Position[0];
			Frame.Motion.Velocity = {std::array{0.f,-5.5f,8.f}[N%3],std::array{0.f,2.f,8.f,14.f}[N%4]};
			Tracking.LandingDelay = 180;
			AdvanceTrackedStageCamera(List, Layout, Camera, Random, Tracking, Style, Frame);
			Ticks.U32(Tracking.LandingTicks);
		}
		CHECK(Ticks.Digest() == Area.Ticks);
	}
}

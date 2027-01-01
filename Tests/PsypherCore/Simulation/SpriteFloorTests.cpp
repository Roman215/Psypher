#include "Simulation/Sprites/SpriteFloors.h"
#include "Presentation/StageScenery.h"
#include "Presentation/StageActorPass.h"
#include "Simulation/MovingPlatformRide.h"
#include "Presentation/SceneryLane.h"
#include "Simulation/Sprites/Sprite.h"
#include "Simulation/StageCamera.h"
#include "Simulation/StageLayers.h"
#include "Formats/Fmbs.h"
#include "Formats/RefinedParameters.h"
#include "Games/GameFiles.h"
#include "Games/SceneryResources.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <bit>
#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	void Record(Tests::FOutcome& Out, const FStageFloorCollision& Collision)
	{
		const auto Segments = Collision.Segments();
		Out.U32(static_cast<uint32>(Segments.size()));
		for (const auto& S : Segments)
		{
			for (float V : {S.Start[0], S.Start[1], S.End[0], S.End[1]}) { Out.U32(std::bit_cast<uint32>(V)); }
			Out.U32(S.Flags);
			Out.U32(S.Material);
			Out.U16(S.Owner);
			Out.U8(S.Box);
			Out.U8(S.Edge);
		}
	}

	void PoseBoxes(FSprite& Sprite, int N)
	{
		Sprite.BoxesUsed = N < 34 ? 5 : 32;
		Sprite.Boxes.resize(Sprite.BoxesUsed);
		Sprite.Tracks.resize(Sprite.BoxesUsed);
		for (uint16 I = 0; I < Sprite.BoxesUsed; ++I)
		{
			auto& B = Sprite.Boxes[I];
			B.Track = I;
			B.Box.Kind = N < 34 ? std::array<uint32,5>{128,128,129,128,4}[I%5] : 128;
			const float X = std::array{0.f,8.f,-9.f,11.f,40.f}[I%5];
			const float Y = std::array{0.f,-2.f,3.f,1.f,0.f}[I%5];
			B.Corners = {{{X,Y},{X+30,Y+(I%2 ? 10 : 0)},{X+28,Y+20},{X-2,Y+18}}};
			B.Edges = {{{0,1,0},{-1,0.7f,0},{0,-1,0},{1,0.26f,0}}};
			auto& M = Sprite.Tracks[I].World;
			M = FMatrix44::Identity();
			M.Rows[0][0] = N%3 == 0 ? -1.f : 1.f;
			M.Rows[0][1] = N%3 == 1 ? 0.25f : 0.f;
			M.Rows[1][1] = N%3 == 2 ? 0.25f : 1.f;
		}
	}
}

TEST_CASE("Posed platform edges join before box masking and open-end selection", "[Simulation]")
{
	auto Collision = FStageFloorCollision::Build({}, {});
	REQUIRE(Collision);
	Tests::FOutcome Out;
	FSprite Sprite;
	for (int N = 0; N < 35; ++N)
	{
		PoseBoxes(Sprite, N);
		Collision->BeginMovingFloors();
		AddSpriteFloors(*Collision, Sprite, 38, 7, N%2 != 0, std::array{0u,1u,2u,8u}[N%4], N/3%2 != 0);
		Record(Out, *Collision);
	}
	CHECK(Out.Digest() == "a5db0c3bd45ee4ac");
}

TEST_CASE("Ragnarok scenery poses supply the Leavanthan platforms", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Bytes = Files->Read("Stage/Ragnarok/Area20_00.osb");
	REQUIRE(Bytes);
	const auto Tree = ReadItemTree(*Bytes, ReleasePlatform(Release));
	REQUIRE(Tree);
	auto Scenery = Presentation::StageSceneryItems(*Tree);
	std::erase_if(Scenery, [](const auto& Item) { return !Item.Fields.ColFloor && !Item.Fields.ColRideFloor; });
	REQUIRE(Scenery.size() == 9);
	const auto Assets = SceneryResources(*Tree, Scenery.front().Fields.Sprite);
	const auto Art = Files->Read(Assets.Animation);
	REQUIRE(Art);
	REQUIRE(Files->Find(Assets.Picture));
	const auto Animations = ReadFmbs(*Art);
	REQUIRE(Animations);
	auto Collision = FStageFloorCollision::Build({}, {});
	REQUIRE(Collision);
	std::vector<Presentation::FStageScenerySprite> Sprites(Scenery.size());
	for (std::size_t I = 0; I < Scenery.size(); ++I)
	{
		REQUIRE(SceneryResources(*Tree, Scenery[I].Fields.Sprite).Animation == Assets.Animation);
		REQUIRE(Sprites[I].Bind(Scenery[I], *Animations));
	}
	constexpr std::array Expected{"b3ca14bc0bd02433","2e330626a51a934a","d8c95a0cf42aeea8"};
	for (int Sample = 0; Sample < 3; ++Sample)
	{
		Collision->BeginMovingFloors();
		for (std::size_t I = 0; I < Scenery.size(); ++I)
		{
			auto& Sprite = Sprites[I].Sprite;
			REQUIRE(Sprite.SetAnimation(Scenery[I].Fields.Sprite.Anime, std::array{0.f,3.5f,17.f}[Sample], &Sprites[I].Events));
			Sprites[I].SubmitFloors(*Collision);
		}
		Tests::FOutcome Out;
		Record(Out, *Collision);
		CHECK(Out.Digest() == Expected[Sample]);
	}
	FStageLayers Layers(*Tree);
	struct FSwitch { const char* Layer; int16 State; int32 Count; const char* Digest; };
	constexpr FSwitch Changes[] = {
		{"",0,41,"8079de93ecd72f56"}, {"LY_BODY3",0,49,"c76e7bacae4589c1"}, {"LY_BODY2",0,57,"da1c41d555b90493"},
		{"LY_BODY1",0,65,"d8c95a0cf42aeea8"}, {"LY_BODY0",1,57,"34e62dea9598d887"},
		{"LY_BODY1",-1,57,"34e62dea9598d887"}, {"LY_BODY3",1,49,"876aef9417ebe0b2"},
		{"LY_BODY2",7,41,"0ed6c7ab9c53ae1e"}, {"LY_BODY0",0,49,"3ada6f180397aa2d"}
	};
	for (const auto& C : Changes)
	{
		if (*C.Layer) { Layers.Select(Layers.Find(C.Layer), C.State); }
		Collision->BeginMovingFloors();
		for (auto& Sprite : Sprites) { Sprite.SubmitFloors(*Collision, &Layers); }
		CHECK(Collision->Segments().size() == static_cast<size_t>(C.Count));
		Tests::FOutcome Out;
		Record(Out, *Collision);
		CHECK(Out.Digest() == C.Digest);
	}

	FStageLayers Live(*Tree);
	FStageCameraLayout Stage;
	Stage.Floors = std::move(*Collision);
	const auto Db = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Db);
	const auto Parameters = ReadRefinedParameters(*Db, ReleasePlatform(Release));
	REQUIRE(Parameters);
	std::array<Presentation::FStageActorBody,4> Riders;
	Tests::FOutcome RiderTrace;
	for (size_t I = 0; I < Scenery.size(); ++I) { REQUIRE(Sprites[I].Bind(Scenery[I], *Animations, Live)); }
	const Presentation::FSceneryLane Lane;
	Tests::FOutcome Trace;
	struct FRequest { int Tick; const char* Layer; int16 State; };
	constexpr FRequest Requests[] = {
		{3,"LY_BODY3",0},{7,"LY_BODY2",0},{11,"LY_BODY1",0},{14,"LY_BODY0",1},
		{18,"LY_BODY3",1},{21,"LY_BODY0",0},{25,"LY_BODY3",0},{28,"LY_BODY3",0}
	};
	for (int Tick = 0; Tick < 32; ++Tick)
	{
		for (const auto& R : Requests)
		{
			if (R.Tick != Tick) { continue; }
			Live.Select(Live.Find(R.Layer), R.State, false, [&](FStageLayerEvent Event) {
				for (auto& Sprite : Sprites) { REQUIRE(Sprite.OnLayerEvent(Event)); }
			});
		}
		for (auto& Sprite : Sprites)
		{
			REQUIRE(Sprite.UpdateLayerItem(Live));
			const auto Copies = Lane.Select({}, {}, Sprite, {}, &Live);
			if (Copies.Step) { Sprite.Sprite.Step(&Sprite.Events); }
		}
		Presentation::BuildStageActorCollision(Stage,{},Sprites,&Live,{});
		for (auto& Sprite : Sprites)
		{
			const auto& S = *Live.Item(Sprite.Item.ItemIndex);
			Trace.U8((S.LayerHidden ? 8 : 0) | (S.GroupHidden ? 16 : 0));
			Trace.U32(std::bit_cast<uint32>(Sprite.Sprite.Time));
			Trace.U32(std::bit_cast<uint32>(Sprite.Sprite.TimeSinceSet));
		}
		Record(Trace, *Stage.Floors);
		const auto Edges = Stage.Floors->Segments();
		REQUIRE_FALSE(Edges.empty());
		for (std::size_t I = 0; I < Riders.size(); ++I)
		{
			auto& Body = Riders[I];
			auto& Actor = Body.Motion;
			auto& Ground = Body.Ground;
			const auto& Ride = Body.Platform;
			if (Tick == 0 || Tick == 16)
			{
				const auto& E = Edges[I*(Edges.size()-1)/3];
				Actor.Position = {(E.Start[0]+E.End[0])*0.5f,(E.Start[1]+E.End[1])*0.5f-2};
				Actor.ContactFlags = 0;
			}
			Body.ApplyPlatformMotion(*Stage.Floors,Parameters->Float(247),EMultiplyAdd::Rounded);
			Ground.VerticalVelocity = Tick == 8+static_cast<int>(I) ? -7.f : Ground.VerticalVelocity+0.75f;
			Actor.Position[1] += Ground.VerticalVelocity;
			Body.MotionRules.Player = true;
			Body.GroundRules.ProbeOffsetY = Parameters->Float(207);
			UpdateActorGround(*Stage.Floors,Actor,Ground,Body.MotionRules,Body.GroundRules);
			for (float F : {Actor.Position[0],Actor.Position[1],Ground.VerticalVelocity}) { RiderTrace.U32(FloatBits(F)); }
			RiderTrace.U32(Actor.ContactFlags);
			RiderTrace.U16(Ground.Contact.Owner);
			RiderTrace.U8(Ground.Contact.Box);
			RiderTrace.U8(Ground.Contact.Edge);
			for (float F : {Ground.Contact.EdgeFraction,Ride.Drift[0],Ride.Drift[1]}) { RiderTrace.U32(FloatBits(F)); }
			RiderTrace.U32(Ride.DriftTicks);
		}
	}
	CHECK(Trace.Digest() == "21d5e9df344d1617");
	CHECK(RiderTrace.Digest() == "3416e0aed78cb71d");
}

#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Simulation/Sprites/ActorStageCollision.h"
#include "Simulation/Sprites/Sprite.h"
#include "Support/ActorStageRoom.h"
#include "Simulation/ActorStageMotion.h"
#include "Presentation/StageActorPass.h"
#include "Support/GameFiles.h"
#include "Support/StageWalls.h"

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	void RecordActorGeometry(Tests::FOutcome& Out, const FStageCameraLayout& Layout)
	{
		Tests::RecordWalls(Out, Layout.Walls);
		Out.U32(static_cast<uint32>(Layout.Floors->Segments().size()));
		Out.U8(Layout.Walls.ChecksStationaryMotion());
		for (const auto& F : Layout.Floors->Segments())
		{
			for (const auto P : {F.Start,F.End,F.Normal}) { for (float V : P) { Out.U32(std::bit_cast<uint32>(V)); } }
			Out.U32(F.Flags);
			Out.U32(F.Material);
			Out.U16(F.Owner);
			Out.U8(F.Box);
			Out.U8(F.Edge);
		}
	}

	void RecordActorStage(Tests::FOutcome& Out, const FStageCameraLayout& Layout)
	{
		RecordActorGeometry(Out, Layout);
		Tests::ProbeStageWalls(Out, Layout);
		for (const auto& W : Layout.Walls.Segments())
		{
			const float X = static_cast<float>(std::trunc((static_cast<double>(W.Start[0])+W.End[0])*0.5));
			const float Y = static_cast<float>(std::trunc((static_cast<double>(W.Start[1])+W.End[1])*0.5))+10;
			struct FCase { float DX, DY; uint32 Mask; bool Support; };
			for (const auto C : {FCase{0,0,0,false},{0,9,0,false},{6,0,4,false},{0,9,0x100,false},{9,0,0,true}})
			{
				FStageMotionProbe Probe{{X,Y},{X+C.DX,Y+C.DY},10,C.Mask,false,~0u,{}};
				if (C.Support) { Probe.Support = FStageSupportPlane{{X,Y},{0,-1}}; }
				Tests::RecordMotion(Out, Layout, Probe);
			}
		}
	}
}

TEST_CASE("Actor boxes distinguish wall, floor and ceiling edges at the authored cutoffs", "[Simulation]")
{
	Tests::FOutcome Out;
	for (int N = 0; N < 48; ++N)
	{
		auto Layout = Tests::ActorStageRoom(N%2 != 0);
		FSprite Sprite;
		Sprite.BoxesUsed = 4;
		Sprite.Boxes.resize(4);
		Sprite.Tracks.resize(1);
		auto& Matrix = Sprite.Tracks.front().World;
		Matrix = FMatrix44::Identity();
		Matrix.Rows[0][0] = N%3 == 2 ? -1.f : 1.f;
		Matrix.Rows[3][0] = N%4 < 2 ? 400.f : 0.f;
		for (int J = 0; J < 4; ++J)
		{
			auto& B = Sprite.Boxes[J];
			B.Box.Kind = std::array{7u,4u,30u,31u}[J];
			const float V = std::array{0.1f,-0.1f,0.10001f,-0.10001f,0.706f,-0.706f,0.70601f,-0.70601f}[(N+J)%8];
			const float W = std::array{49.5f,50.f,75.f}[N/2%3], H = std::array{49.5f,50.f,100.f}[N/4%3];
			B.Corners = {{{0,0},{W,0},{W,H},{0,H}}};
			B.Edges = {{{0,V,0},{-1,-V,0},{0,-V,0},{1,V,0}}};
		}
		FActorStageCollider Actor;
		Actor.Side = N%3;
		Actor.Owner = 19;
		SubmitActorStageCollision(Layout, Sprite, Actor);
		RecordActorGeometry(Out, Layout);
	}
	CHECK(Out.Digest() == "cb34b1158f83dd63");
}

TEST_CASE("Actor wall probes apply side masks, radius, support and camera limits in order", "[Simulation]")
{
	auto Stage = Tests::ActorStageRoom(false);
	for (const auto& [X,Flags] : {std::pair{70.f,4u},std::pair{-90.f,8u}})
	{
		REQUIRE(Stage.Walls.AddMovingWall({X,220},{X,-280},{-1,0},Flags|1u));
	}
	Tests::FOutcome Out;
	for (int N = 0; N < 288; ++N)
	{
		FActorStageMotionRules R;
		R.Player = N%4 == 1;
		R.SmallCollider = N%5 == 2;
		R.IgnoreSolidFloors = N%4 == 3 && N%3 != 0;
		R.Side = N%3;
		R.ObjectType = N%7 == 2 ? 5 : 17;
		R.LimitPlayerBottom = N%5 == 0;
		if (N%3) { R.PlayerView = FStageCameraBounds{-140,-90,160,115}; }
		if (N%2) { R.ColliderRadius = 18.5f; }
		if (N%4 && N%6 == 0) { R.Support = FStageSupportPlane{{80,40},{0,-1}}; }
		const uint32 Flags = std::array{0u,4u,16u,32u,64u,128u,256u,384u}[(N/3)%8];
		R.SkipFloors = (Flags & 4) != 0;
		R.IgnoreCeilings = (Flags & 16) != 0;
		R.SkipMotion = (Flags & 32) != 0;
		R.IgnorePushingWalls = (Flags & 64) != 0;
		R.IgnoreRideThrough = (Flags & 128) != 0;
		R.IgnoreMovingFloors = (Flags & 256) != 0;
		R.IgnoreCameraWalls = N%7 == 0;
		const float X = std::array{-380.f,0.f,260.f}[(N/2)%3], Y = std::array{-260.f,40.f,80.f,500.f}[N/3%4];
		FActorStageMotion Actor{{X+std::array{-150.f,120.f,330.f}[N%3],Y+std::array{-100.f,0.f,230.f,500.f}[N%4]},{X,Y},0x1000};
		Out.U8(ActorPathBlocked(Stage,Actor.Position,Actor.Previous,R.Side));
		ResolveActorStageMotion(Stage,Actor,R);
		for (auto P : {Actor.Position,Actor.Previous}) { for (float V : P) { Out.U32(std::bit_cast<uint32>(V)); } }
		Out.U32(Actor.ContactFlags);
	}
	CHECK(Out.Digest() == "9c22697564ed5c0c");
}

TEST_CASE("Posed Odette and Leavanthan actors submit walls and platforms before movement", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	constexpr std::array Odette{109,110,111,112,116,117,119,123,125,133,141,145};
	constexpr std::array Leavanthan{21,24,25,26};
	struct FCase { const char* Path; std::span<const int> Animations; const char* Expected; };
	for (const auto C : {FCase{"Character/REHD_Odet.mbs",Odette,"48850fa9d359d744"},
		{"Character/REHD_Leavanthan.mbs",Leavanthan,"30e4774d3facba0d"}})
	{
		const auto Bytes = Files->Read(C.Path);
		REQUIRE(Bytes);
		const auto Art = ReadFmbs(*Bytes);
		REQUIRE(Art);
		Tests::FOutcome Out;
		for (size_t N = 0; N < C.Animations.size(); ++N)
		{
			auto Stage = Tests::ActorStageRoom(N%3 != 0);
			FSprite Sprite;
			Sprite.Set = &*Art;
			Sprite.Flags = SpriteFlags::Playing;
			Sprite.Matrix.Rows[0][0] = N%2 ? -1.f : 1.f;
			Sprite.Matrix.Rows[1][1] = N%3 == 1 ? 0.5f : 1.f;
			Sprite.Matrix.Rows[3][0] = N%4 < 2 ? 400.f : 35.f;
			Sprite.Matrix.Rows[3][1] = N%4 < 2 ? 15.f : -80.f;
			REQUIRE(Sprite.SetAnimation(C.Animations[N],std::array{0.f,3.5f,7.f,12.25f}[N%4],nullptr));
			FActorStageCollider Actor;
			Actor.ObjectType = N%2 ? 53 : 1;
			Actor.Side = static_cast<int32>(N%3);
			Actor.Owner = -123;
			Actor.Action = N == 5 ? 20 : 7;
			Actor.InhibitCollision = N == 8;
			Actor.InhibitPose = N == 9;
			Actor.SolidPlatforms = N%2 != 0;
			Actor.PlatformMask = static_cast<uint32>(N%3);
			Presentation::FStageActorBody Body;
			Body.Sprite = &Sprite;
			Body.Collider = Actor;
			Body.Participates = Body.SuppliesCollision = true;
			Presentation::BuildStageActorCollision(Stage,{&Body,1},{},nullptr,{});
			RecordActorStage(Out, Stage);
		}
		CAPTURE(C.Path);
		CHECK(Out.Digest() == C.Expected);
	}
}

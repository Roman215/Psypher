#include "Presentation/StageActorPass.h"
#include "Support/ActorStageRoom.h"
#include "Support/Outcome.h"

using namespace Psypher;
using namespace Psypher::Simulation;

TEST_CASE("Ground selection carries actor landing state and counts fixed floor occupants", "[Simulation]")
{
	auto Stage = Tests::ActorStageRoom(false);
	auto& Floors = *Stage.Floors;
	Floors.AddMovingFloor({{-50,50},{50,50},false,false,false,12,2,1,8});
	Tests::FOutcome Out;
	const auto Float = [&](float V) { Out.U32(std::bit_cast<uint32>(V)); };
	for (int N = 0; N < 576; ++N)
	{
		Floors.ClearOccupancy();
		FActorStageMotion Actor;
		Actor.Position = {std::array{0.f,65.f,300.f,380.f}[N/12%4],
			std::array{16.f,17.f,18.f,47.f,48.f,49.f,50.f,51.f,79.f,80.f,81.f,112.f}[N%12]};
		Actor.ContactFlags = 0x1000 + N%2;
		FActorGroundState Ground;
		Ground.VerticalVelocity = std::array{-1.5f,0.f,4.75f}[N/4%3];
		Ground.AirTicks = 23;
		Ground.SampledPosition = {99,98};
		Ground.FallStartY = 21;
		Ground.LandingSpeed = 22;
		FActorStageMotionRules Motion;
		Motion.Player = N%4 == 0;
		Motion.SmallCollider = N%4 == 1;
		Motion.ObjectType = N%5 == 1 ? 5 : 3;
		const int Flags = std::array{0,2,4,8,128,256,384,10}[N/48%8];
		Motion.SkipFloors = (Flags & 4) != 0;
		Motion.IgnoreRideThrough = (Flags & 128) != 0;
		Motion.IgnoreMovingFloors = (Flags & 256) != 0;
		Motion.IgnoreSolidFloors = N%3 == 1 && N%2 != 0;
		FActorGroundRules Rules;
		Rules.PointProbe = N%7 == 0;
		Rules.DisableStepDown = (Flags & 2) != 0;
		Rules.SnapToContact = (Flags & 8) != 0;
		Rules.GroundedOverride = N%5 == 0;
		UpdateActorGround(Floors, Actor, Ground, Motion, Rules);
		Float(Actor.Position[0]);
		Float(Actor.Position[1]);
		Float(Ground.VerticalVelocity);
		Float(Ground.Contact.Position[1]);
		Out.U32(Actor.ContactFlags);
		Out.U32(0x8000 + Ground.PreviouslyGrounded);
		Out.U32(3 + Floors.LinkedFloors()[0].Occupants);
		Out.U32(Ground.AirTicks);
		Float(Ground.SampledPosition[0]);
		Float(Ground.SampledPosition[1]);
		Float(Ground.FallStartY);
		Float(Ground.LandingSpeed);
	}
	CHECK(Out.Digest() == "105c46b433940b0a");
}

TEST_CASE("The stage actor list rebuilds contact and occupancy under independent manager and object holds", "[Simulation]")
{
	auto Stage = Tests::ActorStageRoom(true);
	auto& Floors = *Stage.Floors;
	const int32 FloorItem = Floors.LinkedFloors().front().ItemIndex;
	Tests::FOutcome Out;
	for (int N = 0; N < 32; ++N)
	{
		std::array<Presentation::FStageActorBody,12> Actors;
		std::array<float,12> Speeds{};
		const Presentation::FStageObjectHold Hold{(N & 1)!=0,(N & 2)!=0};
		unsigned ExpectedOccupants = 0;
		for (int J = 0; J < 12; ++J)
		{
			const int Slot = (5*J+N)%12;
			auto& A = Actors[J];
			A.Participates = ((Slot+N)%4 & 1) != 0;
			A.IgnoresObjectPause = Slot%3==0;
			A.PreserveVerticalSpeed = Slot%4==1;
			A.MotionRules.SkipMotion = true;
			A.Motion.Position = {820,79};
			A.Motion.Previous = {817,78};
			A.Motion.ContactFlags = 0x1e;
			A.Ground.VerticalVelocity = static_cast<float>(Slot+2);
			if ((!Hold.Manager || Hold.Objects) && A.Participates && (!Hold.Objects || A.IgnoresObjectPause)) { ++ExpectedOccupants; }
		}
		const unsigned Before = Floors.LinkedFloors()[0].Occupants;
		int Last = -1;
		Presentation::ResolveStageActorGround(Stage,Actors,Hold,[&](size_t Slot,float DX) {
			CHECK(static_cast<int>(Slot)>Last);
			Last = static_cast<int>(Slot);
			CHECK(DX == -800);
		});
		const auto Occupants = Hold.Manager && !Hold.Objects ? Before : ExpectedOccupants;
		CHECK(Floors.LinkedFloors()[0].Occupants == Occupants);
		CHECK(Floors.IsOccupied(FloorItem) == (Occupants != 0));
		for (int J = 0; J < 12; ++J)
		{
			const auto& A = Actors[J];
			const int Slot = (5*J+N)%12;
			Speeds[Slot] = A.Ground.VerticalVelocity;
			if (A.Motion.ContactFlags == 1)
			{
				CHECK(A.Motion.Position == FStagePoint{20,80});
				CHECK(A.Motion.Previous == FStagePoint{17,78});
			}
		}
		for (float Speed : Speeds) { Out.U32(FloatBits(Speed)); }
	}
	CHECK(Out.Digest() == "de27af0bf31aecc6");
}

TEST_CASE("A rider follows the same moving edge through landing, takeoff and pose changes", "[Simulation]")
{
	const auto Arithmetic = GENERATE(EMultiplyAdd::Rounded, EMultiplyAdd::Fused);
	auto FloorBank = FStageFloorCollision::Build(Tests::ActorStageRoom(false), {});
	REQUIRE(FloorBank);
	auto& Floors = *FloorBank;
	const auto Add = [&](float X, float Y, float EndY) {
		Floors.AddMovingFloor({{X,Y},{X+100,EndY},false,false,false,12,2,1,8});
	};
	Add(-50,50,50);
	FActorGroundState Ground;
	FActorStageMotion Actor;
	Actor.Position = {7,48};
	FActorStageMotionRules Motion;
	Motion.Player = true;
	const auto Land = [&] {
		Ground.VerticalVelocity = 3;
		UpdateActorGround(Floors,Actor,Ground,Motion,{});
	};
	Land();
	FMovingPlatformRide Ride;
	Tests::FOutcome Out;
	for (int Tick = 0; Tick < 96; ++Tick)
	{
		Floors.BeginMovingFloors();
		const float DX = std::array{0.25f,2.f,-4.f,35.f,36.f,-11.f}[Tick/6%6];
		const float DY = static_cast<float>(Tick%3);
		if (Tick%12 != 4) { Add(-50+DX,50+DY,50-DY); }
		Add(75,130,130);
		const bool Grounded = Tick%12 < 6;
		if (Tick%11 != 8) { Ride.Advance(Floors,Actor.Position,Ground,Grounded,0.05f,Arithmetic); }
		for (auto P : {Actor.Position,Ride.Drift}) { for (float V : P) { Out.U32(FloatBits(V)); } }
		Out.U32(Ride.DriftTicks);
		if (Grounded || Tick%12 == 11)
		{
			if (Tick%12 == 11) { Actor.Position = {7,48}; }
			Land();
		}
	}
	CHECK(Out.Digest() == (Arithmetic == EMultiplyAdd::Fused ? "2bce82c3b8d493a7" : "69c78614e9b014b9"));
}

#include "Simulation/Classic/ClassicZoneWalk.h"

#include "Foundation/SaveArchive.h"
#include "Simulation/Classic/ClassicPad.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	constexpr float Width = 6000.0f;
	constexpr int32 NearSound = 0x14B, GateSound = 0x14C;

	FZoneDoor Door(int32 Number, float X, EZoneDoorSide Side, std::optional<FZoneDoor::FWay> To)
	{
		FZoneDoor Made;
		Made.X = X;
		Made.To = To;
		Made.Number = Number;
		Made.Side = Side;
		return Made;
	}

	/** Two stages: the first with one door in its ring to the other, one at its left end, one in a gate and one that leads nowhere. */
	FClassicZone Zone()
	{
		FClassicZone Made;
		FZoneStage First, Second;
		First.Number = 3;
		First.Flags = ZoneStageFlags::GoesRound | ZoneStageFlags::Beginning;
		First.Doors = {Door(0, 1000.0f, EZoneDoorSide::Ring, FZoneDoor::FWay{5, 1}), Door(1, 3000.0f, EZoneDoorSide::Left, FZoneDoor::FWay{5, 0}),
			Door(2, 4000.0f, EZoneDoorSide::Gate, FZoneDoor::FWay{5, 1}), Door(3, 5000.0f, EZoneDoorSide::Ring, std::nullopt)};
		Second.Number = 5;
		Second.Flags = ZoneStageFlags::GoesRound;
		Second.Doors = {Door(0, 500.0f, EZoneDoorSide::Ring, FZoneDoor::FWay{3, 1}), Door(1, 2500.0f, EZoneDoorSide::Ring, FZoneDoor::FWay{3, 0})};
		Made.Stages = {First, Second};
		return Made;
	}

	struct FWalk
	{
		FClassicZoneWalk Walk{Zone(), {}};
		FClassicZoneWalk::FWalker She;
		FClassicZoneWalk::FAround Around{.Width = Width};
		FPadState Held;
		FClassicPad Pad;

		FClassicZoneWalk::FTold Step()
		{
			Pad.Advance(Held, true);
			Around.View = She.X;
			return Walk.Step(She, Pad, Around);
		}
	};
}

TEST_CASE("A zone is come to at its beginning, or where she was", "[Classic][ClassicZone]")
{
	const FClassicZoneWalk New(Zone(), {});
	CHECK(New.Now().Number == 3);
	CHECK(New.IsBeginning());
	CHECK_FALSE(New.ComesTo());

	FClassicZonePlace Kept;
	Kept.File = "A1_3S.ZLD";
	Kept.Place = {120.0f, 80.0f};
	Kept.Stage = 5;
	Kept.Won = 1u << 3;
	FSaveArchive Out;
	Kept.Exchange(Out);
	const std::vector<uint8> Bytes = Out.TakeWritten();
	FSaveArchive In(Bytes);
	FClassicZonePlace Again;
	Again.Exchange(In);
	REQUIRE(In.IsThrough());
	CHECK(Again.File == Kept.File);
	CHECK(Again.Place == Kept.Place);
	CHECK(Again.Stage == 5);

	FClassicZoneWalk Back(Zone(), Again);
	CHECK(Back.Now().Number == 5);
	CHECK_FALSE(Back.ComesTo());
	CHECK(Back.IsWon(*Back.Zone().Find(3)));
	CHECK_FALSE(Back.IsWon(Back.Now()));
	CHECK_FALSE(Back.HasBeen(Back.Now()));
	Back.Arrive();
	Back.Win();
	CHECK(Back.HasBeen(Back.Now()));
	Back.Keep(Again);
	CHECK(Again.Won == (1u << 3 | 1u << 5));
	CHECK(Again.Been == 1u << 5);
}

TEST_CASE("A zone is mastered once each of its battles that is ranked was won with the best rank", "[Classic][ClassicZone][Trophies]")
{
	FClassicZone Own = Zone();
	// A leader's battle is ranked but does not count, nor does what is no battle.
	for (const int32 Kind : {ZoneStageKinds::Boss, ZoneStageKinds::Shop})
	{
		FZoneStage Other = Own.Stages.back();
		Other.Number = 10 + Kind;
		Other.Kind = Kind;
		Own.Stages.push_back(Other);
	}
	Own.Stages[1].Kind = ZoneStageKinds::MiddleBoss;
	FClassicZoneWalk Walk(Own, {});
	CHECK_FALSE(Walk.IsMastered());
	Walk.Win(true);
	CHECK(Walk.IsWon(Walk.Now()));
	CHECK_FALSE(Walk.IsMastered());
	Walk.Go({5, 0});
	Walk.Win();
	CHECK(Walk.IsWon(Walk.Now()));
	CHECK_FALSE(Walk.IsMastered());

	// Begun again from before it, and kept in between.
	FClassicZonePlace Kept;
	Walk.Keep(Kept);
	FSaveArchive Out;
	Kept.Exchange(Out);
	const std::vector<uint8> Bytes = Out.TakeWritten();
	FSaveArchive In(Bytes);
	FClassicZonePlace Again;
	Again.Exchange(In);
	REQUIRE(In.IsThrough());
	CHECK(Again.Best == 1u << 3);
	FClassicZoneWalk Back(Own, Again);
	Back.Win(true);
	CHECK(Back.IsMastered());

	for (FZoneStage& Each : Own.Stages) { Each.Kind = ZoneStageKinds::Boss; }
	CHECK_FALSE(FClassicZoneWalk(Own, Again).IsMastered());
}

TEST_CASE("No door opens before the battle is won", "[Classic][ClassicZone]")
{
	FWalk Test;
	Test.She.X = 1000.0f;
	Test.Held.Hold(EPadButton::Up);
	CHECK_FALSE(Test.Step().bAtDoor);
	Test.Around.bOpen = true;
	CHECK(Test.Step().bAtDoor);
	Test.Walk.Win();
	Test.Around.bOpen = false;
	CHECK(Test.Step().bAtDoor);
}

TEST_CASE("A door in the ring is taken with the way up held", "[Classic][ClassicZone]")
{
	FWalk Test;
	Test.Walk.Win();
	Test.She.X = 1100.0f;
	CHECK_FALSE(Test.Step().Sound);
	Test.She.X = 1063.0f;
	CHECK(Test.Step().Sound == NearSound);
	CHECK_FALSE(Test.Step().Sound);
	CHECK_FALSE(Test.Walk.ShowsMap());

	Test.Held.Hold(EPadButton::Up);
	CHECK(Test.Step().bAtDoor);
	CHECK(Test.Walk.ShowsMap());
	/** What else she is asked does not matter while she stands there. */
	Test.Around.bPadFree = false;
	CHECK(Test.Step().bAtDoor);
	Test.Held.Hold(EPadButton::Up, false);
	CHECK_FALSE(Test.Step().bAtDoor);
	Test.Around.bPadFree = true;
	CHECK_FALSE(Test.Step().bAtDoor);
	CHECK_FALSE(Test.Walk.ShowsMap());

	Test.Held.Hold(EPadButton::Up);
	Test.Step();
	Test.Held.Hold(EPadButton::Cross);
	const FClassicZoneWalk::FTold Told = Test.Step();
	REQUIRE(Told.Taken);
	CHECK(Told.Taken->Stage == 5);
	CHECK_FALSE(Told.Sound);
	CHECK_FALSE(Test.Walk.ShowsMap());
	Test.Walk.Go(*Told.Taken);
	CHECK(Test.Walk.Now().Number == 5);
	CHECK(Test.Walk.ComesTo() == 2500.0f);
	CHECK_FALSE(Test.Walk.IsWon(Test.Walk.Now()));

	/** The way back, and the sound she has heard is heard again only once she has been off. */
	Test.Walk.Win();
	Test.Held = {};
	Test.She.X = 2500.0f;
	CHECK_FALSE(Test.Step().Sound);
	Test.She.X = 2700.0f;
	Test.Step();
	Test.She.X = 2500.0f;
	CHECK(Test.Step().Sound == NearSound);
}

TEST_CASE("A gate has a sound of its own, and one that leads nowhere is none", "[Classic][ClassicZone]")
{
	FWalk Test;
	Test.Walk.Win();
	Test.She.X = 4000.0f;
	Test.Held.Hold(EPadButton::Up);
	Test.Step();
	Test.Held.Hold(EPadButton::Cross);
	CHECK(Test.Step().Sound == GateSound);

	FWalk Nowhere;
	Nowhere.Walk.Win();
	Nowhere.She.X = 5000.0f;
	Nowhere.Held.Hold(EPadButton::Up);
	CHECK_FALSE(Nowhere.Step().bAtDoor);
}

TEST_CASE("A door at an end is taken on the way out", "[Classic][ClassicZone]")
{
	FWalk Test;
	Test.Walk.Win();
	Test.She.X = 3020.0f;
	Test.Held.Hold(EPadButton::Left);
	Test.Step();
	CHECK_FALSE(Test.Walk.ShowsMap());
	Test.She.Side = -1.0f;
	Test.Step();
	CHECK(Test.Walk.ShowsMap());
	Test.She.Speed = -3.0f;
	Test.Step();
	CHECK_FALSE(Test.Walk.ShowsMap());
	Test.She.bStands = false;
	Test.Held.Hold(EPadButton::Cross);
	CHECK_FALSE(Test.Step().Taken);
	Test.She.bStands = true;
	Test.Held.Hold(EPadButton::Cross, false);
	Test.Step();
	Test.Held.Hold(EPadButton::Cross);
	const FClassicZoneWalk::FTold Told = Test.Step();
	REQUIRE(Told.Taken);
	CHECK(Told.Taken->Door == 0);
}

TEST_CASE("The zone's map is shown large as it is asked for, but not in a town", "[Classic][ClassicZone]")
{
	FWalk Test;
	Test.Walk.Win();
	Test.Held.Hold(EPadButton::TouchPad);
	Test.Step();
	CHECK(Test.Walk.ShowsMap());
	Test.Held.Hold(EPadButton::TouchPad, false);
	Test.Step();
	CHECK(Test.Walk.ShowsMap());
	Test.Around.bHome = true;
	Test.Step();
	Test.Step();
	CHECK_FALSE(Test.Walk.ShowsMap());
	Test.Held.Hold(EPadButton::TouchPad);
	Test.Step();
	CHECK_FALSE(Test.Walk.ShowsMap());
}

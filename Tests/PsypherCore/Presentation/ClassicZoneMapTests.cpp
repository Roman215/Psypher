#include "Presentation/Classic/ClassicZoneMap.h"

#include "Formats/ClassicZone.h"
#include "Presentation/Classic/ClassicStage.h"
#include "Presentation/DisplayList.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/ClassicZoneWalk.h"
#include "Support/ClassicFixture.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

namespace
{
	constexpr std::size_t This = 1;

	const std::vector<std::string>& Names()
	{
		static const std::vector<std::string> All = []
		{
			std::vector<std::string> Made;
			for (const char* Name : {"M_CIRCLE_1_A", "M_CIRCLE_1_B", "M_CIRCLE_2_A", "M_CIRCLE_2_B", "M_CIRCLE_3_A", "M_CIRCLE_3_B", "M_LINE_1", "M_LINE_2",
				"M_LINE_3", "M_LINE_4", "M_LINE_5", "M_LINE_6", "M_POINT_A", "M_POINT_B", "M_MAP_04", "M_MAP_SHOP", "M_MAP_B01", "M_MAP_B02", "M_LEVEL_1",
				"M_LEVEL_4", "M_MARKER", "EXIT_UP", "EXIT_LEFT", "EXIT_RIGHT"})
			{
				Made.push_back(std::string(Name) + "_00");
			}
			Made.emplace_back("GATE");
			return Made;
		}();
		return All;
	}

	/** An art with every name the map asks for, each with a drawing of its own. */
	FSpriteAnimationSet Art()
	{
		FSpriteAnimationSet Set;
		Set.Parts.resize(1);
		Set.Transforms.push_back(FSpriteTransform{{0, 0, 0}, {0, 0, 0}, {1, 1}, {255, 255, 255, 255}});
		for (std::size_t Index = 0; Index < Names().size(); ++Index)
		{
			Set.Frames.push_back(FSpriteFrame{{-8, -8, 8, 8}, 0, 0, 1, 0, 0});
			FSpriteKey Key;
			Key.Duration = 30;
			Key.Frame = static_cast<uint16>(Index);
			Set.Keys.push_back(Key);
			Set.Sequences.push_back(FSpriteSequence{static_cast<uint16>(Index), 1, 30, 0, 0});
			Set.Animations.push_back(FSpriteAnimation{Names()[Index], {-8, -8, 8, 8}, static_cast<uint16>(Index), 1, 0, 0, 0, 0});
		}
		return Set;
	}

	FZoneStage Stage(int32 Number, std::array<int16, 2> OnMap, int32 Size, int32 Kind, std::string Area = "area04_b1.ARD")
	{
		FZoneStage Made;
		Made.Number = Number;
		Made.OnMap = OnMap;
		Made.Size = Size;
		Made.Kind = Kind;
		Made.Area = std::move(Area);
		Made.Flags = ZoneStageFlags::GoesRound;
		return Made;
	}

	FZoneDoor Door(int32 Number, float X, std::array<int16, 2> OnMap, std::optional<FZoneDoor::FWay> To, EZoneDoorSide Side = EZoneDoorSide::Ring)
	{
		FZoneDoor Made;
		Made.X = X;
		Made.To = To;
		Made.Number = Number;
		Made.OnMap = OnMap;
		Made.Side = Side;
		return Made;
	}

	/** Three stages in a row, and a way out to the world's map from the first. */
	FClassicZone Zone()
	{
		FClassicZone Made;
		FZoneStage First = Stage(1, {100, 50}, 10, 0), Second = Stage(2, {300, 50}, 20, 3), Third = Stage(3, {500, 50}, 22, ZoneStageKinds::Boss),
			Out = Stage(4, {0, 0}, 10, 0, "");
		First.Flags |= ZoneStageFlags::Beginning;
		Out.Way = FZoneStage::EWay::WorldMap;
		First.Doors = {Door(0, 500.0f, {135, 50}, FZoneDoor::FWay{2, 0}), Door(1, 900.0f, {70, 50}, FZoneDoor::FWay{4, 0}, EZoneDoorSide::Left),
			Door(2, 1500.0f, {0, 0}, std::nullopt)};
		Second.Doors = {Door(0, 100.0f, {235, 50}, FZoneDoor::FWay{1, 0}), Door(1, 700.0f, {340, 50}, FZoneDoor::FWay{3, 0}, EZoneDoorSide::Gate)};
		Third.Doors = {Door(0, 100.0f, {340, 150}, FZoneDoor::FWay{2, 1})};
		Out.Doors = {Door(0, 0.0f, {0, 0}, FZoneDoor::FWay{1, 1})};
		Made.Stages = {First, Second, Third, Out};
		return Made;
	}

	struct FSeen
	{
		std::string Name;
		std::array<float, 4> At{};
		FSpriteDrawItem Item;
	};

	struct FFixture
	{
		FSpriteAnimationSet Set = Art();
		std::vector<std::string> Messages;
		FClassicPen Pen{EReleaseId::PlayStation4Europe, {&Set, 3}, 0, Messages};
		FClassicZoneWalk Walk{Zone(), {}};
		FClassicPad Pad;
		FDisplayList List;

		FFixture()
		{
			Walk.Arrive();
			Walk.Win();
		}

		void OpenMap()
		{
			FPadState Held;
			Held.Hold(EPadButton::TouchPad);
			Pad.Advance({}, true);
			Pad.Advance(Held, true);
			Walk.Step({.X = 3000.0f}, Pad, {});
		}

		std::vector<FSeen> Seen(uint32 View) const
		{
			std::vector<FSeen> Made;
			for (const FDisplayItem& Item : Frame.Views()[View].Items)
			{
				if (const FSpriteDrawItem* Drawn = std::get_if<FSpriteDrawItem>(&Item))
				{
					Made.push_back({Names()[static_cast<std::size_t>(Drawn->Frames[This] - Set.Frames.data())], Drawn->World.Rows[3], *Drawn});
				}
			}
			return Made;
		}

		void Draw(FClassicZoneMap& Map, const FClassicZoneMap::FShown& Shown)
		{
			Map.Step(Shown);
			Map.Draw(List);
			Frame = List.FinishFrame();
		}

		FDisplayFrame Frame;
	};

	bool Has(const std::vector<FSeen>& Seen, std::string_view Name, float X, float Y)
	{
		return std::ranges::any_of(Seen, [&](const FSeen& Of) { return Of.Name == Name && Of.At[0] == X && Of.At[1] == Y; });
	}
}

TEST_CASE("The stage she is in stands small in a corner of the screen", "[Presentation][ClassicZoneMap]")
{
	FFixture Given;
	FClassicZoneMap Map(Given.Pen, Given.Walk);
	FClassicZoneMap::FShown Shown;
	Shown.Area = 4;
	Given.Draw(Map, Shown);
	std::vector<FSeen> Ground = Given.Seen(ClassicViews::Map);
	REQUIRE(Ground.size() == 1);
	CHECK(Has(Ground, "M_CIRCLE_1_A_00", 330.0f, 160.0f));
	CHECK(Ground[0].Item.Colour[3] == 127);
	CHECK(Ground[0].Item.FogSwitch == 0);

	/** The door to another stage has its point there, the way out of the zone has none. */
	const std::vector<FSeen> Marks = Given.Seen(ClassicViews::MapMarks);
	CHECK(Marks.size() == 2);
	CHECK(Has(Marks, "M_POINT_A_00", 365.0f, 160.0f));
	CHECK(Has(Marks, "M_MAP_04_00", 330.0f, 160.0f));

	/** Her mark goes round the circle's rim. */
	CHECK(Has(Given.Seen(ClassicViews::MapPlace), "M_MARKER_00", 365.0f, 160.0f));
	Shown.Round = 0.5f;
	Given.Draw(Map, Shown);
	CHECK(Given.Seen(ClassicViews::MapPlace)[0].At[0] == Catch::Approx(295.0f));

	Shown.bFree = false;
	Given.Draw(Map, Shown);
	CHECK(Given.Seen(ClassicViews::Map).empty());
	CHECK(Given.Seen(ClassicViews::MapPlace).empty());
}

TEST_CASE("The large map shows what she has been to, and the ways on from there", "[Presentation][ClassicZoneMap]")
{
	FFixture Given;
	FClassicZoneMap Map(Given.Pen, Given.Walk);
	FClassicZoneMap::FShown Shown;
	Shown.Area = 4;
	Given.Draw(Map, Shown);
	Given.OpenMap();
	REQUIRE(Given.Walk.ShowsMap());
	Given.Draw(Map, Shown);
	CHECK(Map.IsLarge());
	std::vector<FSeen> Ground = Given.Seen(ClassicViews::Map);
	CHECK(Ground.size() == 2);
	CHECK(Has(Ground, "M_CIRCLE_1_A_00", 0.0f, 0.0f));
	CHECK(Ground[0].Item.FogSwitch == 1);
	CHECK(Ground[0].Item.FogAmount < 255);
	/** The way on to one she has not seen, as long as it is there. */
	CHECK(Has(Ground, "M_LINE_3_00", 35.0f, 0.0f));
	CHECK(Ground[1].Item.World.Rows[1][0] == Catch::Approx(-1.0f));
	CHECK(Has(Given.Seen(ClassicViews::MapMarks), "M_LEVEL_1_00", 0.0f, 0.0f));

	SECTION("The stick moves it")
	{
		Shown.Stick = {1.0f, -0.5f};
		Given.Draw(Map, Shown);
		CHECK(Has(Given.Seen(ClassicViews::Map), "M_CIRCLE_1_A_00", -8.0f, 4.0f));
	}
	SECTION("All of it, once it is known")
	{
		Shown.bKnown = true;
		Given.Draw(Map, Shown);
		Ground = Given.Seen(ClassicViews::Map);
		CHECK(Has(Ground, "M_CIRCLE_1_A_00", 0.0f, 0.0f));
		CHECK(Has(Ground, "M_LINE_2_00", 35.0f, 0.0f));
		CHECK(Has(Ground, "M_CIRCLE_2_B_00", 200.0f, 0.0f));
		CHECK(Has(Ground, "M_LINE_6_00", 240.0f, 0.0f));
		CHECK(Has(Ground, "M_CIRCLE_3_B_00", 400.0f, 0.0f));
		const std::vector<FSeen> Marks = Given.Seen(ClassicViews::MapMarks);
		CHECK(Has(Marks, "M_POINT_B_00", 135.0f, 0.0f));
		CHECK(Has(Marks, "M_LEVEL_4_00", 205.0f, 0.0f));
		CHECK(Has(Marks, "M_MAP_B02_00", 400.0f, 0.0f));
	}
	SECTION("Between two she has been to")
	{
		Given.Walk.Go({2, 0});
		Given.Walk.Arrive();
		Given.Walk.Win();
		Given.OpenMap();
		Given.Draw(Map, Shown);
		Ground = Given.Seen(ClassicViews::Map);
		CHECK(Has(Ground, "M_LINE_1_00", 35.0f, 0.0f));
		CHECK(Has(Ground, "M_CIRCLE_2_A_00", 200.0f, 0.0f));
		CHECK(Has(Ground, "M_LINE_3_00", 240.0f, 0.0f));
	}
	SECTION("Put away, it is there for one more step")
	{
		Given.Pad.Advance({}, true);
		Given.Walk.Step({.X = 3000.0f}, Given.Pad, {.bHome = true});
		Given.Walk.Step({.X = 3000.0f}, Given.Pad, {.bHome = true});
		Given.Draw(Map, Shown);
		CHECK_FALSE(Map.IsLarge());
		CHECK(Given.Seen(ClassicViews::Map).size() == 2);
		Given.Draw(Map, Shown);
		CHECK(Has(Given.Seen(ClassicViews::Map), "M_CIRCLE_1_A_00", 330.0f, 160.0f));
	}
}

TEST_CASE("Each door that leads somewhere has a sign over the ground, and tells where to", "[Presentation][ClassicZoneMap]")
{
	FFixture Given;
	FClassicWorld World;
	World.Floors = FClassicFloors(Tests::TwoFloors());
	World.Width = 4000.0f;
	World.bGoesRound = true;
	World.GroundLayer = 2;
	World.View = {500.0f, 0.0f};
	FClassicDoorSigns Signs(Given.Pen, {&Given.Set, 5}, Given.Walk, 4);
	REQUIRE(Signs.Signs().size() == 2);
	Signs.Draw(Given.List, World, true);
	Given.Frame = Given.List.FinishFrame();
	const std::vector<FSeen> Seen = Given.Seen(FClassicStage::CopiedViews[1]);
	REQUIRE(Seen.size() == 2);
	CHECK(Has(Seen, "EXIT_UP_00", 500.0f, 0.0f));
	CHECK(Has(Seen, "EXIT_LEFT_00", 900.0f, 0.0f));
	REQUIRE(Signs.At(560.0f) != nullptr);
	CHECK(Signs.At(560.0f)->Line == 0x761);
	CHECK(Signs.At(560.0f)->Hint == 0x768);
	CHECK(Signs.At(564.0f) == nullptr);
	CHECK(Signs.At(900.0f)->Line == 0x762);
	CHECK(Signs.At(900.0f)->Hint == 0x769);

	/** A gate has its light in the ground's layers, whatever else is up. */
	Given.Walk.Go({2, 0});
	FClassicDoorSigns Gate(Given.Pen, {&Given.Set, 5}, Given.Walk, 4);
	Gate.Draw(Given.List, World, false);
	Given.Frame = Given.List.FinishFrame();
	CHECK(Given.Seen(FClassicStage::CopiedViews[1]).empty());
	CHECK(Has(Given.Seen(World.GroundLayer + 7), "GATE", 700.0f, 0.0f));
}

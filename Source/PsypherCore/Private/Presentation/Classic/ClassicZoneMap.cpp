#include "Presentation/Classic/ClassicZoneMap.h"

#include "Formats/ClassicZone.h"
#include "Presentation/Classic/ClassicStage.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/ClassicZoneWalk.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/Matrix44.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		/** The circles by their size, each for a stage she has been to and for another. */
		constexpr std::array<std::array<std::string_view, 2>, 3> Circles{{{"M_CIRCLE_1_A_00", "M_CIRCLE_1_B_00"}, {"M_CIRCLE_2_A_00", "M_CIRCLE_2_B_00"},
			{"M_CIRCLE_3_A_00", "M_CIRCLE_3_B_00"}}};
		constexpr int32 SmallerThan = 11, MiddleThan = 21;
		/** The ways: between two she has been to; from such a one to another, and back, the map known or not; between two others. */
		constexpr std::string_view Way = "M_LINE_1_00", WayOnKnown = "M_LINE_2_00", WayOn = "M_LINE_3_00", WayBackKnown = "M_LINE_4_00",
			WayBack = "M_LINE_5_00", WayUnseen = "M_LINE_6_00";
		constexpr std::string_view PointSeen = "M_POINT_A_00", PointUnseen = "M_POINT_B_00";
		constexpr std::string_view ShopSign = "M_MAP_SHOP_00", MiddleBossSign = "M_MAP_B01_00", BossSign = "M_MAP_B02_00";
		constexpr int32 AreaSigns = 8, Levels = 5;
		/** The length a way is drawn with, a circle's rim and how much farther out that of the next size is. */
		constexpr float WayLength = 100.0f, Rim = 35.0f, Larger = 5.0f;
		constexpr std::array<float, 2> SmallAt{330.0f, 160.0f};
		constexpr float StickPace = 8.0f;
		constexpr std::array<uint8, 4> Ground{0, 0, 0, 127};
		constexpr uint8 SmallOpacity = 127;
		/** The circle she is in is white but for so much of its own colour, that swells and shrinks. */
		constexpr uint32 GlowTurn = 0x80;
		constexpr float GlowLeast = 0.1f, GlowMost = 0.5f;

		/** How near to a door she is told of it, and the ground's layer its glow lies in. */
		constexpr float SignReach = 64.0f;
		constexpr uint32 GlowLayer = 7;
		constexpr int32 ChangesStage = 0x761, ToWorldMap = 0x762, ToVillage = 0x765, ToRestaurant = 0x763, ToCafe = 0x764, LeavesVillage = 0x766;
		constexpr int32 CafeArea = 36, RestaurantArea = 37, VillageArea = 40;

		/** What is told of a door, by where it leads; a village's own places are told by their names. */
		int32 LineOf(const FZoneStage& To, int32 Area)
		{
			if (To.Way == FZoneStage::EWay::WorldMap) { return ToWorldMap; }
			if (To.Way == FZoneStage::EWay::Village) { return ToVillage; }
			switch (FClassicAreaName::Of(To.Area).Number)
			{
			case CafeArea: return ToCafe;
			case RestaurantArea: return ToRestaurant;
			case VillageArea: return ToVillage;
			default: return Area == VillageArea ? LeavesVillage : ChangesStage;
			}
		}

		std::array<float, 2> PlaceOf(const std::array<int16, 2>& At) { return {static_cast<float>(At[0]), static_cast<float>(At[1])}; }

		void Put(FSprite& Sprite, float X, float Y, float Turn = 0.0f, float Length = 1.0f)
		{
			Sprite.Matrix = ScaleRotateZXY({1.0f, Length}, {0.0f, 0.0f, Turn});
			Sprite.Matrix.Rows[3] = {X, Y, 0.0f, 1.0f};
		}
	}

	FClassicZoneMap::FClassicZoneMap(const FClassicPen& InPen, const FClassicZoneWalk& InWalk)
		: Pen(InPen.PlacedBy(Placing)), Walk(InWalk), Marker(InPen.Sprite("M_MARKER_00", ClassicViews::MapPlace))
	{
		const FClassicZone& Zone = Walk.Zone();
		for (const FZoneStage& Stage : Zone.Stages)
		{
			if (!FClassicZoneWalk::IsOnMap(Stage)) { continue; }
			FPlace& Made = Places.emplace_back();
			Made.Stage = &Stage;
			Made.Larger = Stage.Size < SmallerThan ? 0.0f : Stage.Size < MiddleThan ? 1.0f : 2.0f;
			Made.Circle = Pen.Sprite("", ClassicViews::Map);
			const std::array<float, 2> At = PlaceOf(Stage.OnMap);
			Made.Sign = {Pen.Sprite("", ClassicViews::MapMarks), At};
			Made.Level = {Pen.Sprite("", ClassicViews::MapMarks), At};
			for (const FZoneDoor& Door : Stage.Doors)
			{
				if (!Door.To) { continue; }
				const FZoneStage& To = *Zone.Find(Door.To->Stage);
				const std::array<float, 2> From = PlaceOf(Door.OnMap);
				const bool bOnMap = FClassicZoneWalk::IsOnMap(To);
				/** One line for the two doors it joins; and the door to one that is not on the map has neither. */
				const bool bOwn = Stage.Number < To.Number;
				Made.Points.push_back({Pen.Sprite(PointSeen, ClassicViews::MapMarks), From, bOnMap || !bOwn});
				if (!bOwn || !bOnMap) { continue; }
				const std::array<float, 2> End = PlaceOf(std::ranges::find(To.Doors, Door.To->Door, &FZoneDoor::Number)->OnMap);
				const float X = End[0] - From[0], Y = End[1] - From[1];
				FMark& Line = Made.Lines.emplace_back(Pen.Sprite("", ClassicViews::Map), From);
				Put(Line.Sprite, 0.0f, 0.0f, Atan2f(Y, X) + std::numbers::pi_v<float> * 0.5f, std::sqrt(Y * Y + X * X) / WayLength);
			}
		}
	}

	void FClassicZoneMap::Dress()
	{
		const FClassicZone& Zone = Walk.Zone();
		for (FPlace& Of : Places)
		{
			const FZoneStage& Stage = *Of.Stage;
			const bool bBeen = Walk.HasBeen(Stage);
			FClassicPen::Change(Of.Circle, Circles[static_cast<std::size_t>(Of.Larger)][bBeen ? 0 : 1]);

			Of.Level.bShown = Stage.Kind < ZoneStageKinds::MiddleBoss;
			FClassicPen::Change(Of.Level.Sprite, "M_LEVEL_" + std::to_string(std::clamp(Stage.Kind, 0, Levels - 1) + 1) + "_00");
			Of.Sign.bShown = !Of.Level.bShown || (0 < Shown.Area && Shown.Area <= AreaSigns);
			FClassicPen::Change(Of.Sign.Sprite, Stage.Kind == ZoneStageKinds::MiddleBoss ? std::string(MiddleBossSign)
				: Stage.Kind == ZoneStageKinds::Boss ? std::string(BossSign) : Stage.Kind == ZoneStageKinds::Shop ? std::string(ShopSign)
				: "M_MAP_0" + std::to_string(std::clamp(Shown.Area, 1, AreaSigns)) + "_00");

			std::size_t Line = 0;
			for (const FZoneDoor& Door : Stage.Doors)
			{
				if (!Door.To || Door.To->Stage <= Stage.Number) { continue; }
				const FZoneStage& To = *Zone.Find(Door.To->Stage);
				if (!FClassicZoneWalk::IsOnMap(To)) { continue; }
				const bool bOther = Walk.HasBeen(To);
				FMark& Drawn = Of.Lines[Line++];
				Drawn.bShown = bBeen || bOther || Shown.bKnown;
				FClassicPen::Change(Drawn.Sprite, bBeen && bOther ? Way : bBeen ? (Shown.bKnown ? WayOnKnown : WayOn)
					: bOther ? (Shown.bKnown ? WayBackKnown : WayBack) : WayUnseen);
			}
			for (FMark& Point : Of.Points) { FClassicPen::Change(Point.Sprite, bBeen ? PointSeen : PointUnseen); }
		}
	}

	void FClassicZoneMap::Step(const FShown& Now)
	{
		Shown = Now;
		++Steps;
		Dress();
		const std::array<float, 2> Here = PlaceOf(Walk.Now().OnMap);
		const bool bBegins = std::exchange(bNew, false);
		if (!bLarge)
		{
			bDrawn = Now.bPlays && Now.bFree;
			if (!Now.bPlays) { return; }
			Middle = {Here[0] - SmallAt[0], Here[1] - SmallAt[1]};
			if (bBegins || !Walk.ShowsMap()) { return; }
			bLarge = true;
			Middle = Here;
		}
		bDrawn = Now.bPlays && Now.bFree;
		for (std::size_t Axis = 0; bDrawn && Axis < 2; ++Axis) { Middle[Axis] = std::trunc(Middle[Axis] + Now.Stick[Axis] * StickPace); }
		/** It is put away only once it has been shown in this step. */
		bPutAway = !Walk.ShowsMap();
	}

	void FClassicZoneMap::DrawMark(FDisplayList& List, FMark& Mark, float Aside)
	{
		if (!Mark.bShown) { return; }
		Mark.Sprite.Matrix.Rows[3] = {Aside + Mark.At[0] - Middle[0], Mark.At[1] - Middle[1], 0.0f, 1.0f};
		Pen.Draw(List, Mark.Sprite);
	}

	void FClassicZoneMap::DrawLines(FDisplayList& List, FPlace& Of)
	{
		for (FMark& Line : Of.Lines) { DrawMark(List, Line); }
	}

	void FClassicZoneMap::DrawPlace(FDisplayList& List, FPlace& Of)
	{
		FSpriteLook Look;
		if (bLarge && Of.Stage == &Walk.Now())
		{
			const uint32 Turn = Steps % GlowTurn;
			const float Share = static_cast<float>(std::min(Turn, GlowTurn - Turn)) * GlowMost * (1.0f / 64.0f) + GlowLeast;
			Look.FogSwitch = 1;
			Look.FogAmount = static_cast<uint8>(255.0f - Share * 255.0f);
		}
		const std::array<float, 2> At = PlaceOf(Of.Stage->OnMap);
		Put(Of.Circle, At[0] - Middle[0], At[1] - Middle[1]);
		Of.Circle.Colours[0].A = bLarge ? 255 : SmallOpacity;
		Pen.Draw(List, Of.Circle, Look);
		if (bLarge) { DrawLines(List, Of); }
		for (FMark& Point : Of.Points) { DrawMark(List, Point); }
		DrawMark(List, Of.Sign);
		if (bLarge) { DrawMark(List, Of.Level, Of.Larger * Larger); }
	}

	void FClassicZoneMap::DrawHer(FDisplayList& List)
	{
		const auto Here = std::ranges::find(Places, &Walk.Now(), &FPlace::Stage);
		if (Here == Places.end()) { return; }
		const float Radius = Here->Larger * Larger + Rim;
		const float Angle = Shown.Round * (2.0f * std::numbers::pi_v<float>) + Here->Stage->Angle;
		const float X = Cosf(Angle) * Radius, Y = Sinf(Angle) * Radius;
		const float Turned = Atan2f(Y, X) + (0.0f < Shown.Side ? std::numbers::pi_v<float> : 0.0f);
		const std::array<float, 2> At = PlaceOf(Here->Stage->OnMap);
		Put(Marker, At[0] - Middle[0] + X, At[1] - Middle[1] + Y, Turned);
		Pen.Draw(List, Marker);
	}

	void FClassicZoneMap::Raise(uint32 By)
	{
		if (By == Raised) { return; }
		const auto Lift = [this, By](FSprite& Sprite) { Sprite.DisplayList = static_cast<uint16>(Sprite.DisplayList - Raised + By); };
		Lift(Marker);
		for (FPlace& Of : Places)
		{
			Lift(Of.Circle);
			Lift(Of.Sign.Sprite);
			Lift(Of.Level.Sprite);
			for (FMark& Line : Of.Lines) { Lift(Line.Sprite); }
			for (FMark& Point : Of.Points) { Lift(Point.Sprite); }
		}
		Raised = By;
	}

	void FClassicZoneMap::Draw(FDisplayList& List)
	{
		if (!bDrawn) { return; }
		Placing.Off[0] = bLarge ? 0.0f : Shown.Beside;
		if (bLarge)
		{
			DrawClassicFade(List, ClassicViews::Map + Raised, Ground);
			for (FPlace& Of : Places)
			{
				if (Walk.HasBeen(*Of.Stage) || Shown.bKnown) { DrawPlace(List, Of); }
				else { DrawLines(List, Of); }
			}
		}
		else if (const auto Here = std::ranges::find(Places, &Walk.Now(), &FPlace::Stage); Here != Places.end()) { DrawPlace(List, *Here); }
		DrawHer(List);
		if (bLarge && bPutAway) { bLarge = false; }
	}

	FClassicDoorSigns::FClassicDoorSigns(const FClassicPen& InPen, const FSpriteSheet& InEffects, const FClassicZoneWalk& Walk, int32 Area)
		: Pen(InPen), Effects(InEffects)
	{
		constexpr uint32 View = FClassicStage::CopiedViews[1];
		constexpr std::array<std::string_view, 4> Signs{"EXIT_UP_00", "EXIT_LEFT_00", "EXIT_RIGHT_00", "EXIT_UP_00"};
		constexpr std::array<int32, 4> Hints{0x768, 0x769, 0x76A, 0x768};
		for (const FZoneDoor& Door : Walk.Now().Doors)
		{
			if (!Door.To) { continue; }
			FSign& Made = All.emplace_back();
			const std::size_t Side = static_cast<std::size_t>(Door.Side);
			Made.X = Door.X;
			Made.Line = LineOf(*Walk.Zone().Find(Door.To->Stage), Area);
			Made.Hint = Hints[Side];
			Made.bGate = Door.Side == EZoneDoorSide::Gate;
			Made.Sprite = Pen.Sprite(Signs[Side], View);
			if (!Made.bGate) { continue; }
			Made.Glow.Set = Effects.Sprites;
			Made.Glow.Flags |= SpriteFlags::Playing;
			Made.Glow.SetAnimation(Made.Glow.FindAnimation(GlowAnimation), 0.0f, nullptr);
		}
	}

	const FClassicDoorSigns::FSign* FClassicDoorSigns::At(float X) const
	{
		/** The last of those it is near to: each says what it is, one after another. */
		const auto Found = std::ranges::find_if(All.rbegin(), All.rend(), [X](const FSign& Sign) { return std::abs(Sign.X - X) < SignReach; });
		return Found == All.rend() ? nullptr : &*Found;
	}

	void FClassicDoorSigns::Draw(FDisplayList& List, const FClassicWorld& World, bool bShown)
	{
		for (FSign& Sign : All)
		{
			const float X = World.Around(Sign.X), Y = World.Floors.At(World.Within(Sign.X)).value_or(0.0f);
			if (Sign.bGate)
			{
				Sign.Glow.DisplayList = static_cast<uint16>(World.GroundLayer + GlowLayer);
				Put(Sign.Glow, X, Y);
				Sign.Glow.Pose();
				QueueSpriteDraws(List, Sign.Glow, {}, Effects.Picture);
				Sign.Glow.Step(nullptr);
			}
			if (!bShown) { continue; }
			Put(Sign.Sprite, X, Y);
			Pen.Draw(List, Sign.Sprite);
		}
	}
}

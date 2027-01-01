#include "Simulation/StageFloors.h"
#include "Simulation/RefinedView.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher
{
	void FStageFloorCollision::ClearOccupancy()
	{
		for (auto& Floor : Floors) { Floor.Occupants = 0; }
	}

	void FStageFloorCollision::RecordOccupant(const FStageFloorContact& Contact)
	{
		if (const auto Index = FindContactFloor(Contact)) { ++Floors[*Index].Occupants; }
	}

	bool FStageFloorCollision::IsOccupied(int32 ItemIndex) const
	{
		return std::any_of(Floors.begin(), Floors.end(), [ItemIndex](const auto& F) {
			return F.ItemIndex == ItemIndex && F.Occupants != 0;
		});
	}

	float FStageFloorCollision::HeightAt(float X, float Y, FStageFloorProbe Probe, FStageFloorContact* Contact) const
	{
		if (Contact) { *Contact = {}; }
		const float FixedX = Loop ? (LaneWidth ? StageLapX(X, *LaneWidth) : 0.f) :
			(X < ClampLeft ? ClampLeft : std::min(ClampRight, X));
		const float MovingX = Loop ? StageLapX(X, StageWidth) : X;
		float BelowY = 100000, SolidY = -100000, UnfilteredY = 100000;
		int16 FloorView = -1;
		const FStageFloorSegment* Below = nullptr;
		const FStageFloorSegment* Solid = nullptr;
		for (const auto& S : Segments())
		{
			const bool Moving = (S.Flags & StageFloorFlags::Moving) != 0;
			const float At = Moving ? MovingX : FixedX;
			const float LeftMargin = Moving && (S.Flags & StageFloorFlags::OpenLeft) ? Probe.EdgeMargin : 0.f;
			const float RightMargin = Moving && (S.Flags & StageFloorFlags::OpenRight) ? Probe.EdgeMargin : 0.f;
			if (S.MinX > At + LeftMargin || At - RightMargin > S.MaxX || (!(S.Flags & StageFloorFlags::Solid) && Y > S.MaxY)) { continue; }
			const float DX = At - S.Start[0];
			const float Width = DX - (At - S.End[0]);
			float Height = S.Start[1];
			if (Width != 0) { Height += (DX / Width) * (S.End[1] - S.Start[1]); }
			if (Height >= Y && Height < UnfilteredY)
			{
				UnfilteredY = Height;
				FloorView = S.FloorView;
			}
			if ((S.Flags & Probe.ExcludeFlags) || (Probe.Accept && !Probe.Accept(S, Probe.Context))) { continue; }
			if (Height >= Y && Height < BelowY) { Below = &S; BelowY = Height; }
			else if ((S.Flags & StageFloorFlags::Solid) && Height > SolidY) { Solid = &S; SolidY = Height; }
		}
		const auto* Hit = Below ? Below : Solid;
		if (!Hit) { return 100000; }
		const float Height = Below ? BelowY : SolidY;
		if (!Contact) { return Height; }
		Contact->Position = {X, Height};
		Contact->Material = Hit->Material;
		Contact->RideThrough = (Hit->Flags & StageFloorFlags::RideThrough) != 0;
		Contact->FloorView = Below ? FloorView : Hit->FloorView;
		Contact->LinkedFloor = Hit->LinkedFloor;
		if (Hit->LinkedFloor)
		{
			const auto& Linked = Floors[*Hit->LinkedFloor];
			Contact->ItemIndex = Linked.ItemIndex;
			const auto& F = Linked.Fields;
			Contact->ShadowGroup = F.ShadowGroup;
			Contact->ShadowType = F.ShadowType;
			if (F.LinkXL != 100000) { Contact->LeftDistance = F.LinkXL + (FixedX - F.Point0[0]); }
			if (F.LinkXR != 100000) { Contact->RightDistance = F.LinkXR + (F.Point1[0] - FixedX); }
		}
		if (Hit->Owner != -1)
		{
			Contact->Owner = Hit->Owner;
			Contact->Box = Hit->Box;
			Contact->Edge = Hit->Edge;
			const float Width = Hit->End[0] - Hit->Start[0];
			const float At = (Hit->Flags & StageFloorFlags::Moving) ? MovingX : FixedX;
			Contact->EdgeFraction = std::abs(Width) < std::numeric_limits<float>::epsilon() ? 0.5f : (At - Hit->Start[0]) / Width;
		}
		return Height;
	}

	std::array<float, 2> FStageFloorCollision::NearestFloorPlace(float X, float Y, float Bottom) const
	{
		FStageFloorProbe Probe;
		Probe.ExcludeFlags = StageFloorFlags::Boundary;
		const float Height = HeightAt(X, Y, Probe);
		if (Height != 100000.0f && Height != 10000.0f)
		{
			return {X, Height};
		}
		std::array<float, 2> Place{X, 10000.0f <= Y ? Bottom : Y};
		if (Loop)
		{
			return Place;
		}
		const std::array<float, 2> From = Place;
		float Nearest = 1e11f;
		for (const auto& S : Segments())
		{
			if ((S.Flags & StageFloorFlags::Boundary) != 0 || S.Start[1] == 10000.0f)
			{
				continue;
			}
			const bool bLeft = (S.Flags & (StageFloorFlags::OpenLeft | StageFloorFlags::MarkedLeft)) != 0;
			const bool bRight = (S.Flags & (StageFloorFlags::OpenRight | StageFloorFlags::MarkedRight)) != 0;
			if (!bLeft && !bRight)
			{
				continue;
			}
			// Both ends usable, the nearer across (the right on a tie).
			const bool bRightEnd = bLeft && bRight
				? std::fabs(S.End[0] - From[0]) <= std::fabs(S.Start[0] - From[0])
				: bRight;
			const std::array<float, 2> End = bRightEnd ? std::array<float, 2>{S.End[0] - 10.0f, S.End[1]}
				: std::array<float, 2>{S.Start[0] + 10.0f, S.Start[1]};
			const float Down = From[1] - End[1];
			float Distance = (From[0] - End[0]) * (From[0] - End[0]) + Down * Down;
			if (S.MaxY < From[1] && (S.Flags & StageFloorFlags::RideThrough) != 0)
			{
				Distance += 1e8f;
			}
			if (Distance < Nearest)
			{
				Place = End;
				Nearest = Distance;
			}
		}
		return Place;
	}
}

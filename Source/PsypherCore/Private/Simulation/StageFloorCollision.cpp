#include "Simulation/StageFloors.h"

#include "Simulation/StageCamera.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		void Bounds(FStageFloorSegment& S)
		{
			S.MinX = std::min(S.Start[0], S.End[0]);
			S.MaxX = std::max(S.Start[0], S.End[0]);
			S.MinY = std::min(S.Start[1], S.End[1]);
			S.MaxY = std::max(S.Start[1], S.End[1]);
		}

		FStageFloorSegment StaticSegment(const FLinkedStageFloor& Linked, std::size_t Index)
		{
			const auto& F = Linked.Fields;
			FStageFloorSegment S;
			S.Start = F.Point0;
			S.End = F.Point1;
			S.Normal = Linked.Normal;
			Bounds(S);
			if (F.Flags & 0x100) { S.Start[1] = S.End[1] = 10000; }
			S.LinkedFloor = Index;
			S.Material = F.Material;
			S.FloorView = Linked.FloorView;
			S.Flags = F.Flags & 1 ? StageFloorFlags::RideThrough : StageFloorFlags::Solid;
			if (F.Flags & 0x400) { S.Flags |= 32; }
			else if (!Linked.Previous) { S.Flags |= StageFloorFlags::OpenLeft; }
			if (F.Flags & 0x800) { S.Flags |= 64; }
			else if (!Linked.Next) { S.Flags |= StageFloorFlags::OpenRight; }
			if (F.LinkXL == 100000 && F.LinkXR == 100000) { S.Flags |= StageFloorFlags::NoLinkDistances; }
			return S;
		}

		FStageFloorSegment Boundary(FStageFloorSegment S, float From, float To, float Y)
		{
			S.Start = {From, Y};
			S.End = {To, Y};
			S.Normal = {0,-1};
			Bounds(S);
			S.Flags = (S.Flags & (StageFloorFlags::RideThrough | StageFloorFlags::Solid)) | StageFloorFlags::Boundary;
			S.LinkedFloor.reset();
			return S;
		}
	}

	TResult<FStageFloorCollision> FStageFloorCollision::Build(const FStageCameraLayout& Layout,
		std::vector<FLinkedStageFloor> Linked)
	{
		FStageFloorCollision Result;
		Result.Floors = std::move(Linked);
		Result.Slots.resize(Capacity);
		Result.Loop = Layout.Loop;
		Result.StageWidth = Layout.StageWidth;
		Result.LaneWidth = Layout.CharacterLaneWidth();
		const float Left = Layout.Bounds.Left, Right = Layout.Bounds.Right;
		for (std::size_t I = 0; I < Result.Floors.size(); ++I)
		{
			const auto& LinkedFloor = Result.Floors[I];
			const auto& F = LinkedFloor.Fields;
			const bool Extend = !Layout.Loop && !(F.Flags & 0x100);
			const bool AtLeft = Extend && F.Point0[0] < Left + 0.5f && Left < F.Point1[0];
			const bool AtRight = Extend && F.Point0[0] < Right && Right - 0.5f < F.Point1[0];
			if (Result.Count + 1 + AtLeft + AtRight > Capacity) { return MakeError("Stage floor collision list exceeds its capacity"); }
			const auto S = StaticSegment(LinkedFloor, I);
			Result.Slots[Result.Count++] = S;
			if (AtLeft)
			{
				Result.ClampLeft = Left - 300;
				Result.Slots[Result.Count++] = Boundary(S, Result.ClampLeft, Left, S.Start[1]);
			}
			if (AtRight)
			{
				Result.ClampRight = Right + 300;
				Result.Slots[Result.Count++] = Boundary(S, Right, Result.ClampRight, S.End[1]);
			}
		}
		Result.StaticCount = Result.Count;
		return Result;
	}

	void FStageFloorCollision::AddMovingFloor(const FMovingFloor& Floor)
	{
		if (Count >= Slots.size()) { return; }
		auto& S = Slots[Count++];
		const bool Forward = Floor.Start[0] < Floor.End[0];
		S.Start = Forward ? Floor.Start : Floor.End;
		S.End = Forward ? Floor.End : Floor.Start;
		S.Normal = Floor.Normal;
		S.LinkedFloor.reset();
		S.Material = Floor.Material;
		S.Owner = Floor.Owner;
		S.Box = Floor.Box;
		S.Edge = Floor.Edge;
		S.Flags = StageFloorFlags::Moving;
		if (Floor.RideThrough) { S.Flags |= StageFloorFlags::RideThrough; }
		else if (Floor.Solid) { S.Flags |= StageFloorFlags::Solid; }
		if (Floor.ExtendLeft) { S.Flags |= StageFloorFlags::OpenLeft; }
		if (Floor.ExtendRight) { S.Flags |= StageFloorFlags::OpenRight; }
		Bounds(S);
		if (!Loop) { return; }
		const bool CrossLeft = S.MinX < 0 && S.MaxX > 0;
		const bool CrossRight = S.MinX < StageWidth && StageWidth < S.MaxX;
		const bool Duplicate = CrossLeft || CrossRight;
		const float Shift = CrossLeft || (!Duplicate && S.MaxX < 0) ? StageWidth : -StageWidth;
		if (!Duplicate && !(S.MinX > StageWidth || S.MaxX < 0)) { return; }
		FStageFloorSegment* Moved = &S;
		if (Duplicate)
		{
			if (Count >= Slots.size()) { return; }
			Moved = &Slots[Count++];
			// A seam copy retains the material and view already in its slot.
			const auto Material = Moved->Material;
			const auto View = Moved->FloorView;
			*Moved = S;
			Moved->Material = Material;
			Moved->FloorView = View;
		}
		Moved->Start[0] += Shift;
		Moved->End[0] += Shift;
		Bounds(*Moved);
	}
}

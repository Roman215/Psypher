#include "Simulation/StageWalls.h"

#include "Simulation/StageCamera.h"
#include "Simulation/StageLines.h"
#include "Simulation/Math/SingleFloat.h"

namespace Psypher
{
	namespace
	{
		FStageWall Wall(FStagePoint A, FStagePoint B, FStagePoint Normal, uint32 Flags, int32 Item = 0)
		{
			return {A,B,Normal,{-Normal[1],Normal[0]},
				{Simulation::MinimumOf(A[0],B[0]),Simulation::MinimumOf(A[1],B[1])},
				{Simulation::MaximumOf(A[0],B[0]),Simulation::MaximumOf(A[1],B[1])},Flags,Item};
		}
	}

	bool FStageWallCollision::AddMovingWall(FStagePoint A, FStagePoint B, FStagePoint Normal, uint32 Flags)
	{
		if (Count >= Slots.size()) { return false; }
		Slots[Count++] = Wall(A,B,Normal,Flags);
		return true;
	}

	TResult<FStageWallCollision> FStageWallCollision::Build(const FStageCameraLayout& Layout, const FStageFields& Stage,
		std::span<const FStageFloorItem> Items, bool HorizontalWall)
	{
		const auto& B = Layout.Bounds;
		FStageWallCollision Result;
		auto& Walls = Result.Slots;
		Walls.clear();
		if (Layout.Ceiling.empty() && Layout.Ground.empty())
		{
			const float Left = Layout.Loop ? B.Left + Layout.StageWidth * -0.5f : B.Left;
			const float Right = Layout.Loop ? Layout.StageWidth * 1.5f : B.Right;
			Walls.push_back(Wall({Right,B.Top-100},{Left,B.Top-100},{0,1},0x82));
		}
		else
		{
			for (const auto& L : Layout.Ceiling)
			{
				Walls.push_back(Wall({L.Point0[0],L.Point0[1]-100},{L.Point1[0],L.Point1[1]-100},
					StageLineNormal(L.Point0,L.Point1),0x82));
			}
		}
		for (const auto& Linked : LinkStageWallItems(Items, Layout.Loop, Layout.CharacterLaneWidth(), Layout.FloorPeriod))
		{
			const auto& F = Linked.Fields;
			const auto N = Linked.Normal;
			const uint32 Flags = (N[1] > 0.706f ? 2u : 1u) | ((F.Flags >> 1) & 4u);
			const auto S = Wall(F.Point0,F.Point1,N,Flags,Items[Linked.SourceIndex].ItemIndex);
			Walls.push_back(S);
			if (!Layout.Loop && (F.Flags & 0xc00) && N[1] > 0)
			{
				const bool First = (F.Flags & 0x400) != 0;
				const auto P = First ? F.Point0 : F.Point1;
				auto Extension = Wall({P[0]+(First ? 300.f : 0.f),P[1]}, {P[0]-(First ? 0.f : 300.f),P[1]}, {0,1}, Flags);
				Extension.Tangent = S.Tangent;
				Walls.push_back(Extension);
			}
		}
		if (!Layout.Loop || HorizontalWall)
		{
			float Left = B.Left, Right = B.Right;
			uint32 LeftFlags = 0x21, RightFlags = 0x21;
			if (!Layout.Loop)
			{
				float GroundLeft = 100000, GroundRight = -100000;
				for (const auto& Item : Items)
				{
					const auto& F = Item.Fields;
					if ((F.Flags & 3) == 2 && !(StageLineNormal(F.Point0,F.Point1)[1] < 0)) { continue; }
					if (F.Point0[0] < GroundLeft) { GroundLeft = F.Point0[0]; }
					if (GroundRight < F.Point1[0]) { GroundRight = F.Point1[0]; }
				}
				if (GroundLeft != 100000 && (Stage.CameraWallOff || Left < GroundLeft)) { Left = GroundLeft; LeftFlags = 0x11; }
				if (GroundRight != -100000 && (Stage.CameraWallOff || GroundRight < Right)) { Right = GroundRight; RightFlags = 0x11; }
			}
			Walls.push_back(Wall({Left,B.Top-100},{Left,B.Bottom},{1,0},LeftFlags));
			Walls.push_back(Wall({Right,B.Bottom},{Right,B.Top-100},{-1,0},RightFlags));
		}
		if (Walls.size() > Capacity) { return MakeError("Stage wall list exceeds its capacity"); }
		Result.Count = Result.StaticCount = Walls.size();
		Walls.resize(Capacity);
		return Result;
	}
}

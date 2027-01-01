#include "Simulation/Sprites/ActorStageCollision.h"

#include "Simulation/Sprites/PosedBox.h"
#include "Simulation/Sprites/SpriteFloors.h"
#include "Simulation/StageCamera.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		void SubmitBox(FStageCameraLayout& Layout, const FPosedBox& Pose, const FActorStageCollider& Actor, uint8 BoxNumber, int32 Material)
		{
			const uint32 Kind = Pose.Box.Box.Kind;
			const bool Pushing = Kind == 30 || Kind == 31;
			if (Pushing) { Layout.Walls.EnableStationaryContacts(); }
			const auto& M = Pose.Matrix.Rows;
			const float Shift = Pose.Corner(0, EMultiplyAdd::Rounded)[0] < Layout.StageReach ? Layout.StageWidth : -Layout.StageWidth;
			const uint32 Flags = (Actor.Side == 0 ? 8u : 4u) | (Pushing ? 0x100u : 0u);
			for (size_t I = 0; I < 4; ++I)
			{
				const size_t J = (I+1)%4;
				const auto& Edge = Pose.Box.Edges[I];
				const float InwardY = Edge[0]*M[0][1] + Edge[1]*M[1][1];
				const FStagePoint Normal{-(Edge[0]*M[0][0] + Edge[1]*M[1][0]),-InwardY};
				auto A = Pose.Corner(I, EMultiplyAdd::Rounded), B = Pose.Corner(J, EMultiplyAdd::Rounded);
				const float Cut = Kind == 31 ? 0.1f : 0.706f;
				if (Kind != 30 && InwardY > Cut)
				{
					Layout.Floors->AddMovingFloor({A,B,false,false,false,Actor.Owner,BoxNumber,static_cast<uint8>(I),Material,Normal,false});
					continue;
				}
				const bool Ceiling = InwardY < -Cut;
				if ((Kind == 30 && (Ceiling || InwardY > Cut)) || (Kind == 31 && !Ceiling)) { continue; }
				const auto& P = Pose.Box.Corners[I];
				const auto& Q = Pose.Box.Corners[J];
				if (std::abs(P.X-Q.X) < 50 && std::abs(P.Y-Q.Y) < 50) { continue; }
				if (InwardY > 0 ? B[0] < A[0] : A[0] < B[0]) { std::swap(A,B); }
				Layout.Walls.AddMovingWall(A,B,Normal,Flags | (Ceiling ? 2u : 1u));
				if (Layout.Loop)
				{
					A[0] += Shift;
					B[0] += Shift;
					Layout.Walls.AddMovingWall(A,B,Normal,Flags | (InwardY < -0.706f ? 2u : 1u));
				}
			}
		}
	}

	void SubmitActorStageCollision(FStageCameraLayout& Layout, FSprite& Sprite, const FActorStageCollider& Actor)
	{
		if (!Layout.Floors || Actor.InhibitCollision || Actor.InhibitPose || Actor.Action == 20) { return; }
		Sprite.Pose();
		uint8 BoxNumber = 0;
		const int32 Material = Actor.ObjectType == 53 ? 6 : 1;
		for (const auto& B : std::span(Sprite.Boxes).first(std::min<size_t>(Sprite.BoxesUsed,Sprite.Boxes.size())))
		{
			if (B.Box.Kind != 4 && B.Box.Kind != 30 && B.Box.Kind != 31) { continue; }
			if (B.Track < Sprite.Tracks.size()) { SubmitBox(Layout,{B,Sprite.Tracks[B.Track].World},Actor,BoxNumber,Material); }
			++BoxNumber;
		}
		AddSpriteFloors(*Layout.Floors,Sprite,Actor.Owner,Material,!Actor.SolidPlatforms,Actor.PlatformMask,false);
	}
}

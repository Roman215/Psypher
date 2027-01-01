#include "Simulation/Sprites/SpriteFloors.h"

#include "Simulation/Sprites/PosedBox.h"
#include "Simulation/StageFloors.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		using FPoint = std::array<float, 2>;

		struct FPlatformBox
		{
			std::array<FPoint, 4> Points{}, Normals{};
			std::array<bool, 4> Active{}, Linked{};
			FPoint Min{100000,100000}, Max{-100000,-100000};
		};

		float Area(const FPoint& A, const FPoint& B, const FPoint& Origin)
		{
			return (A[0]-Origin[0]) * (B[1]-Origin[1]) - (A[1]-Origin[1]) * (B[0]-Origin[0]);
		}

		float Length(const FPoint& A, const FPoint& B)
		{
			const float X = B[0]-A[0], Y = B[1]-A[1];
			return std::sqrt(X*X + Y*Y);
		}

		int Side(float Distance)
		{
			return std::abs(Distance) < 0.0001f ? 0 : (Distance > 0 ? 1 : -1);
		}

		float CrossingFraction(int From, int To, float AreaFrom, float Difference)
		{
			if (!From) { return 0; }
			if (!To) { return 1; }
			return AreaFrom / Difference;
		}

		bool Intersect(const FPoint& A, const FPoint& B, const FPoint& C, const FPoint& D, float& First, float& Second)
		{
			const float AB = Length(A,B), CD = Length(C,D);
			if (AB < 0.0001f || CD < 0.0001f) { return false; }
			const float AtC = Area(A,B,C), AtD = Area(A,B,D);
			const float InvAB = 1.f / AB;
			const int SC = Side(InvAB * AtC), SD = Side(InvAB * AtD);
			if (SC * SD > 0) { return false; }
			const float Difference = AtC - AtD;
			const float AtA = Area(C,D,A), AtB = Difference + AtA;
			const float InvCD = 1.f / CD;
			const int SA = Side(InvCD * AtA), SB = Side(InvCD * AtB);
			if (SA * SB > 0) { return false; }
			First = CrossingFraction(SA, SB, AtA, AtA - AtB);
			Second = CrossingFraction(SC, SD, AtC, Difference);
			return true;
		}

		FPlatformBox Transform(const FPosedBox& Pose, bool UseLocalNormals)
		{
			FPlatformBox Box;
			const auto& M = Pose.Matrix.Rows;
			for (std::size_t I = 0; I < 4; ++I)
			{
				const auto P = Pose.Corner(I, EMultiplyAdd::Rounded);
				Box.Points[I] = P;
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					Box.Min[Axis] = std::min(P[Axis], Box.Min[Axis]);
					Box.Max[Axis] = std::max(P[Axis], Box.Max[Axis]);
				}
				const auto& N = Pose.Box.Edges[I];
				const float OutwardY = -(M[0][1] * N[0] + M[1][1] * N[1]);
				Box.Normals[I] = {-(M[0][0] * N[0] + M[1][0] * N[1]), OutwardY};
				Box.Active[I] = UseLocalNormals ? N[1] > 0 : static_cast<double>(OutwardY) < -0.258;
			}
			for (std::size_t I = 0; I < 4; ++I) { Box.Linked[I] = Box.Active[I] && Box.Active[(I+3)%4]; }
			return Box;
		}

		bool Join(FPlatformBox& A, FPlatformBox& B)
		{
			if (A.Min[0] > B.Max[0] || B.Min[0] > A.Max[0] || A.Min[1] > B.Max[1] || B.Min[1] > A.Max[1]) { return false; }
			for (std::size_t I = 0; I < 4; ++I)
			{
				if (!A.Active[I]) { continue; }
				for (std::size_t J = 0; J < 4; ++J)
				{
					if (!B.Active[J]) { continue; }
					float First, Second;
					if (!Intersect(A.Points[I], A.Points[(I+1)%4], B.Points[J], B.Points[(J+1)%4], First, Second)) { continue; }
					const auto EndA = (I + (First >= 0.5f)) % 4, EndB = (J + (Second >= 0.5f)) % 4;
					auto& P = A.Points[EndA];
					auto& Q = B.Points[EndB];
					P = Q = {(P[0]+Q[0])*0.5f, (P[1]+Q[1])*0.5f};
					A.Active[(EndA+3)%4] = B.Active[EndB] = false;
					A.Linked[EndA] = B.Linked[EndB] = true;
					return true;
				}
			}
			return false;
		}
	}

	void AddSpriteFloors(FStageFloorCollision& Stage, const FSprite& Sprite, int16 Owner, int32 Material,
		bool RideThrough, uint32 BoxMask, bool UseLocalNormals)
	{
		std::array<FPlatformBox, 32> Boxes{};
		std::size_t Count = 0;
		for (const auto& B : std::span(Sprite.Boxes).first(std::min<std::size_t>(Sprite.BoxesUsed, Sprite.Boxes.size())))
		{
			if (B.Box.Kind != 0x80 && B.Box.Kind != 0x81) { continue; }
			if (Count == Boxes.size()) { return; }
			if (B.Box.Kind == 0x80 && B.Track < Sprite.Tracks.size())
			{
				Boxes[Count] = Transform({B, Sprite.Tracks[B.Track].World}, UseLocalNormals);
			}
			++Count;
		}
		for (std::size_t I = 0; I < Count; ++I)
		{
			for (std::size_t J = I+1; J < Count; ++J)
			{
				if (Join(Boxes[I], Boxes[J])) { break; }
			}
		}
		for (std::size_t I = 0; I < Count; ++I)
		{
			if (BoxMask & (1u << I)) { continue; }
			const auto& B = Boxes[I];
			for (std::size_t J = 0; J < 4; ++J)
			{
				if (!B.Active[J]) { continue; }
				const auto Next = (J+1)%4;
				const auto& Start = B.Points[J];
				const auto& End = B.Points[Next];
				const bool Forward = Start[0] < End[0];
				Stage.AddMovingFloor({Start, End, RideThrough, !B.Linked[Forward ? J : Next],
					!B.Linked[Forward ? Next : J], Owner, static_cast<uint8>(I), static_cast<uint8>(J), Material, B.Normals[J]});
			}
		}
	}

	void AddSceneryFloors(FStageFloorCollision& Stage, FSprite& Sprite, const FSpriteFields& Scenery, int32 ItemIndex)
	{
		if (!Scenery.ColFloor && !Scenery.ColRideFloor) { return; }
		Sprite.Pose();
		const auto Owner = std::bit_cast<int16>(static_cast<uint16>(SceneryFloorOwner(ItemIndex)));
		AddSpriteFloors(Stage, Sprite, Owner, 1, Scenery.ColRideFloor, 0, true);
	}
}

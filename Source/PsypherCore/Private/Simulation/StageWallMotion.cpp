#include "Simulation/StageWalls.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher
{
	namespace
	{
		constexpr float Epsilon = std::numeric_limits<float>::epsilon();
		float Project(FStagePoint Point, FStagePoint Origin, FStagePoint Axis)
		{
			return (Point[0]-Origin[0])*Axis[0] + (Point[1]-Origin[1])*Axis[1];
		}

		struct FSweep
		{
			FStagePoint From, To, Perpendicular{};
			bool StillX, StillY;
			float Radius;

			void Direction(bool Corrected)
			{
				const float X = To[0]-From[0], Y = To[1]-From[1];
				const float Square = X*X+Y*Y;
				const float Length = std::sqrt(Square);
				const float Inv = Length >= Epsilon && (!Corrected || Square >= Epsilon) ? 1.f/Length : 0.f;
				Perpendicular = {Y*Inv,-(X*Inv)};
				StillX = std::abs(Corrected ? Perpendicular[1] : X) < Epsilon;
				StillY = std::abs(Corrected ? Perpendicular[0] : Y) < Epsilon;
			}

			bool Intersects(const FStageWall& W, uint32 Mask) const
			{
				if (W.Flags & Mask) { return false; }
				if ((W.Flags & 0x100) && ((W.Flags & 2) ? StillY : StillX) &&
					Project(From,W.Start,W.Normal) >= 0 && Project(To,W.Start,W.Normal) <= Radius &&
					Project(To,W.Start,W.Tangent) >= -0.001f && Project(To,W.End,W.Tangent) <= 0.001f) { return true; }
				if (StillX && StillY) { return false; }
				for (size_t I = 0; I < 2; ++I)
				{
					if (W.Max[I] < std::min(From[I],To[I])-Radius || std::max(From[I],To[I])+Radius < W.Min[I]) { return false; }
				}
				if (Radius < Project(To,W.Start,W.Normal) || Project(From,W.Start,W.Normal) < 0) { return false; }
				if (Project(From,W.Start,W.Tangent) < -Radius && Project(To,W.Start,W.Tangent) < -Radius) { return false; }
				if (Radius < Project(To,W.End,W.Tangent) && Radius < Project(From,W.End,W.Tangent)) { return false; }
				return Project(From,W.Start,Perpendicular) >= -0.001f-Radius &&
					Project(From,W.End,Perpendicular) <= Radius+0.001f;
			}
		};

		float Coordinate(FStagePoint A, FStagePoint B, size_t Axis, float At)
		{
			const float D = At-A[1-Axis], Width = D-(At-B[1-Axis]);
			return Width == 0 ? A[Axis] : A[Axis] + (D/Width)*(B[Axis]-A[Axis]);
		}

		void Correct(FSweep& Sweep, const FStageWall& W, uint32& Flags)
		{
			const bool Ceiling = (W.Flags & 2) != 0, Pushing = (W.Flags & 0x100) != 0;
			const size_t Axis = Ceiling ? 1 : 0;
			FStagePoint A{Sweep.From[0]-Sweep.Radius*W.Normal[0],Sweep.From[1]-Sweep.Radius*W.Normal[1]};
			A[Axis] = Coordinate(W.Start,W.End,Axis,A[1-Axis]);
			A[0] += Sweep.Radius*W.Normal[0];
			A[1] += Sweep.Radius*W.Normal[1];
			const FStagePoint B{A[0]+(W.Start[0]-W.End[0]),A[1]+(W.Start[1]-W.End[1])};
			float At = Coordinate(A,B,Axis,Sweep.To[1-Axis]);
			const bool Positive = Ceiling ? W.Normal[1] >= 0 : W.Normal[0] > 0;
			if (!Pushing)
			{
				if (Positive) { At = std::min(At, W.Max[Axis]+Sweep.Radius); }
				else { At = std::max(At, Ceiling ? W.Min[1] : W.Min[0]-Sweep.Radius); }
			}
			const float Margin = Pushing ? 0.3f : 0.01f;
			Sweep.To[Axis] = Positive ? At+Margin : At-Margin;
			Flags |= Ceiling ? 4u : Positive ? 1u : 2u;
		}
	}

	std::optional<FStageMotionContact> FStageWallCollision::Resolve(const FStageMotionProbe& Probe, const FStageFloorCollision* Floors) const
	{
		FSweep Sweep{{Probe.From[0],Probe.From[1]-Probe.Radius},{Probe.To[0],Probe.To[1]-Probe.Radius},{},false,false,Probe.Radius};
		Sweep.Direction(false);
		if (Sweep.StillX && Sweep.StillY && !HasPushingBoxes) { return {}; }
		uint32 Flags = 0;
		for (int Pass = 0; Pass < 3; ++Pass)
		{
			const FStageWall* Hit = nullptr;
			for (const auto& W : Segments())
			{
				if ((Probe.IgnoreCeilings && (W.Flags & 2)) || !Sweep.Intersects(W, Probe.ExcludeWalls)) { continue; }
				if (!(W.Flags & 2) && Probe.Support &&
					Project(Probe.Support->Start,W.Normal[0] < 0 ? W.End : W.Start,Probe.Support->Normal) >= -0.001f) { continue; }
				Hit = &W;
				break;
			}
			if (!Hit) { break; }
			Correct(Sweep,*Hit,Flags);
			Sweep.Direction(true);
		}
		FStagePoint At{Sweep.To[0],Sweep.To[1]+Probe.Radius};
		if (Floors && Probe.ExcludeFloors != ~0u)
		{
			if (auto Y = Floors->CrossedFloor(Probe.From,At,Probe.ExcludeFloors))
			{
				At[1] = (*Y-Probe.Radius)+Probe.Radius;
				Flags |= 8;
			}
		}
		if (!Flags) { return {}; }
		return FStageMotionContact{At,Flags};
	}
}

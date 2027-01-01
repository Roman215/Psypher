#include "Simulation/PlayerCameraEnemies.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher
{
	FCameraEnemySurvey SurveyCameraEnemies(const FPlayerCameraMotion& Motion, std::span<const FPlayerCameraEnemy> Enemies,
		const FRefinedView& Lap, float Range)
	{
		FCameraEnemySurvey Survey;
		const auto Distance = [&](const FPlayerCameraEnemy& E) {
			const float X = Lap.X - Lap.NearerX(E.Position[0]), Y = Motion.Position[1] - E.Position[1];
			return std::sqrt(X * X + Y * Y);
		};
		for (const auto& E : Enemies)
		{
			if (!E.Eligible || E.Excluded || E.ObjectType == 7 || E.ObjectType == 10 || E.ObjectType == 11 || E.ObjectType == 15) { continue; }
			if (E.Priority)
			{
				if (Survey.PriorityCount < 2) { Survey.Priority[Survey.PriorityCount++] = &E; }
				else
				{
					const float First = Distance(*Survey.Priority[0]), Second = Distance(*Survey.Priority[1]);
					if (Distance(E) < std::max(First, Second)) { Survey.Priority[First < Second ? 1 : 0] = &E; }
				}
			}
			const float X = Lap.NearerX(E.Position[0]);
			const float Gap = std::abs(X - Lap.X);
			if (Gap <= Range)
			{
				auto& Counts = Survey.Counts;
				if (Gap <= Range * 0.5f) { ++(X > Lap.X ? Counts.NearRight : Counts.NearLeft); }
				else { ++(X > Lap.X ? Counts.FarRight : Counts.FarLeft); }
			}
		}
		return Survey;
	}

	EPlayerCameraSide FCameraEnemySurvey::Side(const FRefinedView& Lap, float Range) const
	{
		if (PriorityCount)
		{
			const float X = Lap.NearerX(Priority[0]->Position[0]) - Lap.X;
			const bool Close = std::abs(X) < Range * 0.5f;
			if (PriorityCount == 2)
			{
				const float Other = Lap.NearerX(Priority[1]->Position[0]) - Lap.X;
				if (!Close || std::abs(Other) >= Range * 0.5f || (X > 0) != (Other > 0)) { return EPlayerCameraSide::Centre; }
			}
			if (Close) { return X > 0 ? EPlayerCameraSide::Right : EPlayerCameraSide::Left; }
		}
		const bool Left = Counts.NearLeft || Counts.FarLeft, Right = Counts.NearRight || Counts.FarRight;
		if ((Left && !Right) || (Counts.NearLeft && !Counts.NearRight)) { return EPlayerCameraSide::Left; }
		if ((Right && !Left) || (Counts.NearRight && !Counts.NearLeft)) { return EPlayerCameraSide::Right; }
		return EPlayerCameraSide::Centre;
	}

	void UpdateEnemyZoom(FPlayerCameraTracking& T, const FCameraEnemySurvey& Survey,
		const FPlayerCameraMotion& Motion, const FRefinedView& Lap, float Base, uint8 Setting)
	{
		const float Limit = Setting == 0 ? Base : Setting == 1 ? 0.92f : 1.f;
		bool Fast = false;
		T.TargetZoom = Base;
		if (Survey.PriorityCount == 1)
		{
			const auto& E = *Survey.Priority[0];
			Fast = E.ForceBaseZoom;
			if (!Fast && (E.ZoomClass == 1 || E.ZoomClass == 2) &&
				std::abs(Lap.NearerX(E.Anchor[0]) - Lap.X) < 600.f && std::abs(E.Anchor[1] - Motion.Position[1]) < 800.f)
			{
				T.TargetZoom = std::max(Base, Limit);
			}
		}
		if (std::abs(T.TargetZoom - T.Pose.Zoom) < std::numeric_limits<float>::epsilon())
		{
			T.Pose.Zoom = T.TargetZoom;
			T.ZoomVelocity = 0;
		}
		else if (T.Pose.Zoom < T.TargetZoom) { T.ZoomVelocity = std::min(T.ZoomVelocity + 0.0005f, 0.008f); }
		else
		{
			T.ZoomVelocity -= 0.0001f;
			if (Fast) { T.ZoomVelocity -= 0.0002f; }
			T.ZoomVelocity = std::max(T.ZoomVelocity, -0.005f);
		}
		const float Next = T.Pose.Zoom + T.ZoomVelocity;
		T.Pose.Zoom = Next < Base ? Base : std::min(Limit, Next);
	}
}

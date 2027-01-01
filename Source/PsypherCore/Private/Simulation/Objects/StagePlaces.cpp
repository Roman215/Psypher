#include "Simulation/Objects/StagePlaces.h"

#include "Simulation/RefinedView.h"
#include "Simulation/StageCamera.h"

#include <cmath>

namespace Psypher::StagePlaces
{
	float NearerX(const FStageCameraLayout* Stage, float From, float X)
	{
		if (Stage == nullptr)
		{
			return X;
		}
		return FRefinedView{From, Stage->Loop, Stage->StageWidth, Stage->StageReach}.NearerX(X);
	}

	float WrapX(const FStageCameraLayout* Stage, float X)
	{
		if (Stage == nullptr || !Stage->Loop)
		{
			return X;
		}
		const float Width = Stage->StageWidth;
		while (X < 0.0f)
		{
			X = Width + X;
		}
		while (Width <= X)
		{
			X = X - Width;
		}
		return X;
	}

	float SideOf(const FStageCameraLayout* Stage, float X, float OtherX)
	{
		return X >= NearerX(Stage, X, OtherX) ? -1.0f : 1.0f;
	}

	float Distance(const std::array<float, 2>& A, const std::array<float, 2>& B, EMeasure Measure)
	{
		switch (Measure)
		{
		case EMeasure::Across:
			return std::fabs(A[0] - B[0]);
		case EMeasure::Down:
			return std::fabs(A[1] - B[1]);
		default:
		{
			const float Across = A[0] - B[0], Down = A[1] - B[1];
			return std::sqrt(Across * Across + Down * Down);
		}
		}
	}

	float DistanceSquared(const std::array<float, 2>& A, const std::array<float, 2>& B, EMeasure Measure)
	{
		switch (Measure)
		{
		case EMeasure::Across:
		{
			const float Across = std::fabs(A[0] - B[0]);
			return Across * Across;
		}
		case EMeasure::Down:
		{
			const float Down = std::fabs(A[1] - B[1]);
			return Down * Down;
		}
		default:
		{
			const float Across = A[0] - B[0], Down = A[1] - B[1];
			return Across * Across + Down * Down;
		}
		}
	}
}

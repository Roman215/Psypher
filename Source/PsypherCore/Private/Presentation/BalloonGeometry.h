#pragma once

#include "Presentation/BalloonShape.h"
#include "Simulation/Math/SineCosine.h"

#include <cmath>
#include <limits>

namespace Psypher::Presentation::BalloonGeometry
{
	using Point = FBalloonPoint;
	inline Point Add(Point A, Point B)
	{
		return {A[0] + B[0], A[1] + B[1]};
	}
	inline Point Subtract(Point A, Point B)
	{
		return {A[0] - B[0], A[1] - B[1]};
	}
	inline Point Scale(Point P, float S)
	{
		return {P[0] * S, P[1] * S};
	}
	inline float Length(Point P)
	{
		return std::sqrt(P[0] * P[0] + P[1] * P[1]);
	}
	inline Point WithLength(Point P, float Distance)
	{
		const float L = Length(P);
		return L >= std::numeric_limits<float>::epsilon() ? Scale(P, Distance / L) : Point{};
	}
	inline Point Rotate(Point P, float Angle)
	{
		const auto R = Simulation::SineCosine(Angle);
		return {P[0] * R.Cosine - P[1] * R.Sine, P[0] * R.Sine + P[1] * R.Cosine};
	}
	inline uint32 Next(uint32& State)
	{
		State = ((State * 214013u + 2531011u) >> 16) & 32767u;
		return State;
	}
	inline Point Hermite(Point A, Point Start, Point B, Point End, float T)
	{
		const float T2 = T * T, T3 = T2 * T;
		Point P;
		for (std::size_t K = 0; K < 2; ++K)
		{
			const float Begin = (((T3 + T3) - 3 * T2) + 1) * A[K] + ((T3 - (T2 + T2)) + T) * Start[K];
			P[K] = (T3 - T2) * End[K] + ((3 * T2 - (T3 + T3)) * B[K] + Begin);
		}
		return P;
	}
}

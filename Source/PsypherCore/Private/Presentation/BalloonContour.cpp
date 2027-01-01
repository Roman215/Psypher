#include "Presentation/BalloonContour.h"
#include "Presentation/BalloonGeometry.h"
#include "Simulation/Math/LibraryMath.h"

#include <cmath>
#include <limits>
#include <numbers>

namespace Psypher::Presentation
{
	namespace
	{
		using namespace BalloonGeometry;
		Point Edge(Point A, Point B)
		{
			const auto D = Subtract(B, A);
			return WithLength({D[1], -D[0]}, 2);
		}
		Point Join(Point A, Point B, Point C)
		{
			const auto Chord = Subtract(C, A);
			const float Span = Length(Chord);
			const auto BA = Subtract(A, B), BC = Subtract(C, B);
			const float L = Length(BA), R = Length(BC);
			Point Along{};
			if (Span >= std::numeric_limits<float>::epsilon())
			{
				Along = Scale(Chord, (Span * (L / (L + R))) / Span);
			}
			const auto ADir = WithLength(BA, 1), CDir = WithLength(BC, 1);
			constexpr float Pi = std::numbers::pi_v<float>;
			const float Turn =
			    Simulation::Fmodf(Simulation::Atan2f(ADir[0], ADir[1]) - Simulation::Atan2f(CDir[0], CDir[1]), 2 * Pi);
			const float Distance = Turn > Pi || (Turn > -Pi && Turn < 0) ? -2.f : 2.f;
			return Add(B, WithLength(Subtract(B, Add(A, Along)), Distance));
		}

		std::vector<Point> StripBorder(std::span<const Point> P)
		{
			std::vector<Point> Out;
			const auto N = P.size();
			Out.reserve(3 * N);
			for (std::size_t I = 0; I + 1 < N; I += 2)
			{
				const auto L = P[I], R = P[I + 1];
				const auto PrevL = I ? P[I - 2] : R, PrevR = I ? P[I - 1] : L;
				const auto NextL = I + 2 < N ? P[I + 2] : R;
				const auto NextR = I + 3 < N ? P[I + 3] : (I + 2 < N ? NextL : L);
				Out.push_back(Add(L, Edge(L, PrevL)));
				Out.push_back(Add(R, Edge(PrevR, R)));
				Out.push_back(Join(PrevL, L, NextL));
				Out.push_back(Join(NextR, R, PrevR));
				Out.push_back(Add(L, Edge(NextL, L)));
				Out.push_back(Add(R, Edge(R, NextR)));
			}
			if (N % 2)
			{
				const auto Tip = P.back();
				Out.push_back(Add(Tip, Edge(Tip, P[N - 3])));
				Out.push_back(Add(Tip, Edge(P[N - 2], Tip)));
				Out.push_back(Join(P[N - 3], Tip, P[N - 2]));
			}
			return Out;
		}
	}

	std::vector<FBalloonPoint> BalloonBorder(EBalloonPolygon Polygon, std::span<const FBalloonPoint> Points)
	{
		if (Polygon == EBalloonPolygon::Strip)
		{
			return StripBorder(Points);
		}
		std::vector<Point> Out;
		const bool Fan = Polygon == EBalloonPolygon::Fan;
		const auto Rim = Fan ? Points.subspan(1) : Points;
		Out.reserve(3 * Points.size());
		if (Fan)
		{
			Out.push_back(Points.front());
		}
		for (std::size_t I = 0; I < Rim.size(); ++I)
		{
			const auto A = Rim[I], B = Rim[(I + 1) % Rim.size()];
			const auto Normal = Edge(A, B);
			Out.push_back(Add(A, Normal));
			Out.push_back(Add(B, Normal));
			if (Polygon == EBalloonPolygon::Triangle)
			{
				const auto Mid = Scale(Add(Rim[(I + 2) % Rim.size()], A), 0.5f);
				Out.push_back(Add(B, WithLength(Subtract(B, Mid), 2)));
			}
		}
		if (Fan)
		{
			Out.push_back(Out[1]);
		}
		return Out;
	}
}

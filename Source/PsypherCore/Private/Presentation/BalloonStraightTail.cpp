#include "Presentation/BalloonTail.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace BalloonGeometry;

	namespace
	{
		float Dot(Point A, Point B)
		{
			return A[0] * B[0] + A[1] * B[1];
		}

		Point ClipBase(Point Tip, Point Base)
		{
			// This tail's second four-point setup replaces its rectangle edges with a unit diamond.
			constexpr std::array<Point, 4> Diamond{{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};
			const auto Delta = Subtract(Base, Tip);
			const auto End = Add(Tip, WithLength(Delta, Length(Delta) * 3));
			const auto Line = Subtract(End, Tip);
			for (std::size_t I = 0; I < 4; ++I)
			{
				const auto A = Diamond[I], Edge = Subtract(Diamond[(I + 1) % 4], A);
				const auto Normal = WithLength({Edge[1], -Edge[0]}, 1);
				const float Before = Dot(Subtract(A, Tip), Normal), After = Dot(Subtract(A, End), Normal);
				if (!(Before > 0 && After < 0))
				{
					continue;
				}
				const auto Hit = Add(Tip, Scale(Line, Before / Dot(Line, Normal)));
				const float Along = (Hit[0] - A[0]) / Edge[0];
				if (Along >= 0 && Along <= 1)
				{
					return Hit;
				}
			}
			return Base;
		}
	}

	void DrawStraightBalloonTail(const FBalloonBodyPainter& Draw, const std::array<float, 4>& Body, Point Speaker,
	                             Point Radius)
	{
		const auto [X, Y, W, H] = Body;
		const Point Centre{W * 0.5f + X, H * 0.5f + Y};
		const Point End{X + W, Y + H};
		const Point BodyRadius{End[0] - (End[0] + X) * 0.5f, End[1] - (End[1] + Y) * 0.5f};
		const auto Root = Subtract(Centre, EllipseOffset(Subtract(Centre, Speaker), BodyRadius));
		const auto Direction = Subtract(Speaker, Root);
		auto Offset = EllipseOffset(Direction, Radius);
		const bool Inside = Length(Direction) <= Length(Offset) + 1;
		if (Inside)
		{
			Offset = {};
		}
		auto Vector = Subtract(Subtract(Speaker, Offset), Root);
		const float Distance = Length(Vector);
		if (Distance < 1)
		{
			return;
		}
		const float Diagonal = Length(Subtract({X, Y}, End));
		const float Size = Diagonal > 300 ? 1.f : Diagonal < 50 ? 0.7f : (Diagonal - 50) / 250 * 0.3f + 0.7f;
		const float Reach = Inside || Distance < Size * 38 ? Size * 38 : std::min(Distance, Size * 90);
		if (Inside || Distance < Size * 38 || Distance > Size * 90)
		{
			Vector = WithLength(Vector, Reach);
		}
		const auto Width = WithLength({Vector[1], -Vector[0]}, 8);
		std::array<Point, 3> Triangle{{Subtract(Root, Width), Add(Root, Width), Add(Root, Vector)}};
		for (int I = 0; I < 2; ++I)
		{
			const auto P = Triangle[I];
			if (P[0] < X || P[0] > End[0] || P[1] < Y || P[1] > End[1])
			{
				Triangle[I] = ClipBase(Triangle[2], P);
			}
		}
		Draw.Polygon(EBalloonPolygon::Triangle, Triangle);
	}
}

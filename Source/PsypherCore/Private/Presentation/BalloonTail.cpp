#include "Presentation/BalloonTail.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <numbers>
#include <vector>

namespace Psypher::Presentation
{
	using namespace BalloonGeometry;

	Point EllipseOffset(Point D, Point Radius)
	{
		const float X = std::abs(Radius[0]), Y = std::abs(Radius[1]);
		if (X == 0 || Y == 0)
		{
			return {};
		}
		if (std::abs(D[0]) < 0.0001f)
		{
			return {0, D[1] <= 0 ? -Y : Y};
		}
		const float Across = (D[0] * (X * Y)) / std::sqrt(D[0] * (D[0] * (Y * Y)) + D[1] * (D[1] * (X * X)));
		return {Across, (D[1] * Across) / D[0]};
	}

	namespace
	{
		struct FSpine
		{
			Point Root, Bend, Tip, MiddleDirection;
			float TangentLength, Distance;
		};

		FSpine Spine(const std::array<float, 4>& Body, Point Target, Point Radius, uint32 Placement, uint32& Random)
		{
			const auto [X, Y, W, H] = Body;
			const float Right = X + W, Bottom = Y + H;
			const float Diagonal = Length({X - Right, Y - Bottom});
			const float MinScale = Placement == 0 ? 0.7f : 0.4f;
			const float ScaleRange = Placement == 0 ? 0.3f : 0.6f;
			const float Size =
			    Diagonal > 300 ? 1 : (Diagonal < 50 ? MinScale : (Diagonal - 50) / 250 * ScaleRange + MinScale);
			const auto Centre = Point{W * 0.5f + X, H * 0.5f + Y};
			float Angle = Simulation::Atan2f(Target[0] - Centre[0], -(Target[1] - Centre[1]));
			if (Angle < 0)
			{
				Angle += 2 * std::numbers::pi_v<float>;
			}
			constexpr std::array Thresholds{1.0471976f, 1.5707964f, 2.0943952f, 3.1415927f,
			                                4.1887903f, 4.712389f,  5.2359877f};
			const auto Sector = static_cast<std::size_t>(std::upper_bound(Thresholds.begin(), Thresholds.end(), Angle) -
			                                             Thresholds.begin());
			constexpr std::array RightSide{false, true, true, false, true, false, false, true};
			const float Across = RightSide[Sector] ? Right + (Right - X) * -0.15f : (Right - X) * 0.15f + X;
			Point Root{Across, Sector >= 2 && Sector < 6 ? Bottom - 12 : Y + 12};
			float Distance = Length(Subtract(Root, Target));
			const float Fraction = std::clamp((Distance - 100) / 100, 0.f, 1.f);
			const bool Dots = Placement == 3, Bent = Placement == 0;
			float Arm = 40 + (Dots ? 60.f : 10.f) * Fraction;
			float Reach = 40 + (Bent ? 20.f : 40.f) * Fraction;
			if (Distance > 200)
			{
				Root[0] = (X + Right) * 0.5f;
				if (!Bent)
				{
					Arm = 75;
				}
				if (Dots)
				{
					Distance = Length(Subtract(Root, Target));
				}
			}
			const float Side = (Sector == 2 || Sector == 3 || Sector >= 6) ? -1.f : 1.f;
			const float RandAngle = (static_cast<float>(Next(Random)) / 32767.f) * 10 + (Dots ? -35.f : -60.f);
			const float Turn = Side * RandAngle * 0.017453292f;
			const Point Direction = WithLength(Subtract(Target, Root), Arm * Size);
			const Point Bend = Add(Root, Rotate(Direction, Turn));
			const Point Toward = Subtract(Target, Bend);
			const float BendDistance = Length(Toward);
			auto Delta = Subtract(Subtract(Target, EllipseOffset(Toward, Radius)), Bend);
			if (Length(Delta) > Reach * Size)
			{
				Delta = WithLength(Delta, Reach * Size);
			}
			const Point Tip = Add(Bend, Delta);
			const float Ratio = Arm * Size / (Arm * Size + BendDistance);
			const Point Middle = Scale(Subtract(Bend, Subtract(Root, Scale(Subtract(Root, Target), Ratio))), Side);
			return {Root, Bend, Tip, Middle, (100 + 100 * Fraction) * Size, Distance};
		}

		void Dotted(const FBalloonBodyPainter& Draw, const FSpine& S)
		{
			const int32 Steps = Simulation::TruncateToInt32(S.Distance / 70.f);
			if (Steps < 0 || Steps > (std::numeric_limits<int32>::max() - 6) / 2)
			{
				return;
			}
			const Point Start = WithLength(Subtract(S.Bend, S.Root), S.TangentLength);
			const Point End = WithLength(Subtract(S.Tip, S.Bend), S.TangentLength);
			for (int32 I = 0; I <= Steps; ++I)
			{
				const float T = static_cast<float>(I + 1) / static_cast<float>(Steps + 1);
				const Point Centre = Hermite(S.Root, Start, S.Tip, End, T);
				const float Remaining = static_cast<float>(Steps - I);
				const int32 Sides = 2 * (Steps - I) + 6;
				std::vector<Point> Fan{Centre};
				for (int32 J = 0; J < Sides; ++J)
				{
					const float Radians = static_cast<float>(J) * (static_cast<float>(360 / Sides) * 0.017453292f);
					Fan.push_back({Centre[0] - Simulation::Cosf(Radians) * (Remaining * 5 + 5),
					               Centre[1] - Simulation::Sinf(Radians) * (Remaining * 0.8f + 3)});
				}
				Draw.Polygon(EBalloonPolygon::Fan, Fan);
			}
		}
	}

	void FBalloonBodyPainter::Tail(const std::array<float, 4>& Body, const std::array<Point, 2>& Speaker,
	                               uint32 Placement) const
	{
		if (Placement > 3)
		{
			return;
		}
		const Point Target = Scale(Add(Speaker[0], Speaker[1]), 0.5f);
		const Point Radius = Subtract(Speaker[1], Target);
		if (Placement == 1)
		{
			DrawStraightBalloonTail(*this, Body, Target, Radius);
			return;
		}
		const auto S = Spine(Body, Target, Radius, Placement, Random);
		if (Placement == 3)
		{
			Dotted(*this, S);
			return;
		}
		const auto D = Subtract(S.Bend, S.Root);
		const Point BaseWidth = WithLength({D[1], -D[0]}, 8);
		const Point MidWidth = WithLength(S.MiddleDirection, Placement == 0 ? 4.f : 6.f);
		const auto A = Subtract(S.Root, BaseWidth), B = Add(S.Root, BaseWidth);
		const auto C = Add(S.Bend, MidWidth), E = Subtract(S.Bend, MidWidth);
		if (Placement == 0)
		{
			Polygon(EBalloonPolygon::Quad, std::array{A, B, C, E});
			Polygon(EBalloonPolygon::Triangle, std::array{C, S.Tip, E});
			return;
		}
		const auto LA = WithLength(Subtract(E, A), S.TangentLength), LB = WithLength(Subtract(C, B), S.TangentLength);
		const auto RA = WithLength(Subtract(S.Tip, E), S.TangentLength),
		           RB = WithLength(Subtract(S.Tip, C), S.TangentLength);
		std::array<Point, 11> Strip;
		for (int I = 0; I < 5; ++I)
		{
			Strip[2 * I] = Hermite(A, LA, S.Tip, RA, I * 0.2f);
			Strip[2 * I + 1] = Hermite(B, LB, S.Tip, RB, I * 0.2f);
		}
		Strip.back() = S.Tip;
		Polygon(EBalloonPolygon::Strip, Strip);
	}
}

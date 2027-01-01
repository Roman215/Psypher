#include "Presentation/BalloonBody.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace BalloonGeometry;

	namespace
	{
		float Uniform(uint32& Random)
		{
			return static_cast<float>(Next(Random)) / 32767.f;
		}

		Point SpikeDirection(Point Relative, float QuarterWidth)
		{
			const float Outside = std::abs(Relative[0]) - QuarterWidth;
			if (Outside <= 0)
			{
				Relative[0] = 0;
			}
			else
			{
				const float Inset = QuarterWidth - Outside;
				Relative[0] = Relative[0] >= 0 ? Relative[0] - Inset : Relative[0] + Inset;
			}
			return Relative;
		}

		void Spikes(const FBalloonBodyPainter& Draw, Point Previous, Point At, Point Following, Point Centre,
		            float QuarterWidth, float Size)
		{
			auto& Random = Draw.Random;
			const auto ToPrev = Subtract(Previous, At), ToNext = Subtract(Following, At);
			const auto Direction = SpikeDirection(Subtract(At, Centre), QuarterWidth);
			const auto Tip = Add(At, WithLength(Direction, Size * (Uniform(Random) * 15 + 35)));
			const float HalfBase = (Uniform(Random) * 4 + 8) * Size;
			const std::array<Point, 3> Main{
			    {Add(At, WithLength(ToPrev, HalfBase)), Tip, Add(At, WithLength(ToNext, HalfBase))}};
			Draw.Polygon(EBalloonPolygon::Triangle, Main);
			constexpr std::array<unsigned, 4> Sides{1, 2, 3, 3};
			const auto Choices = Sides[Next(Random) % 4];
			for (unsigned Side = 0; Side < 2; ++Side)
			{
				if (!(Choices & (1u << Side)))
				{
					continue;
				}
				const auto D = Side == 0 ? ToNext : ToPrev;
				const auto Base = Add(At, WithLength(D, HalfBase));
				const auto Relative = Subtract(Base, Centre);
				const auto Outer =
				    Add(Base, WithLength(SpikeDirection(Relative, QuarterWidth), (Uniform(Random) * 20 + 25) * Size));
				const float Small = (Uniform(Random) * 5 + 6) * Size;
				if (HalfBase + Small > Length(D))
				{
					continue;
				}
				const auto Along = WithLength(D, Side == 0 ? -Small : Small);
				const auto Inset = WithLength(Relative, 2);
				const std::array<Point, 3> Triangle{
				    {Subtract(Add(Base, Along), Inset), Outer, Subtract(Subtract(Base, Along), Inset)}};
				Draw.Polygon(EBalloonPolygon::Triangle, Triangle);
			}
		}
	}

	void FBalloonBodyPainter::Burst(const std::array<Point, 4>& Corners, Point Centre, float Width, float Height) const
	{
		const float MinAcross = std::trunc(Width / 6.f);
		const float AcrossRange = std::min(std::trunc(Width / 5.f + Width / 5.f), 100000.f) - MinAcross;
		const float DownRange = std::min(std::trunc(Height * 0.5f), 100000.f) - 5;
		std::array<Point, 9> Fan{Centre};
		auto Rim = std::span(Fan).subspan(1);
		for (unsigned I = 0; I < 4; ++I)
		{
			const auto Corner = Corners[I];
			if ((I % 2) && Next(Random) % 3 != 0 && Width < 150)
			{
				Rim[2 * I] = Corner;
				Rim[2 * I + 1] =
				    Add(Corner, WithLength(Subtract(Corner, Rim[2 * I - 1]), Uniform(Random) * DownRange + 5));
				continue;
			}
			float Angle = Uniform(Random) * 0.2617994f - 0.34906584f;
			if (I % 2)
			{
				Angle = -1.5707964f - Angle;
			}
			const auto D = Rotate(Subtract(Corners[(I + 1) % 4], Corner), Angle);
			const float Before = I % 2 ? Uniform(Random) * AcrossRange + MinAcross : Uniform(Random) * DownRange + 5;
			const Point Arm = WithLength(D, Before);
			const float After = I % 2 ? Uniform(Random) * DownRange + 5 : Uniform(Random) * AcrossRange + MinAcross;
			Rim[2 * I] = Subtract(Corner, Arm);
			Rim[2 * I + 1] = Add(Corner, WithLength(Arm, After));
		}
		Polygon(EBalloonPolygon::Fan, Fan);
		const float Diagonal = Length(Subtract(Corners[0], Corners[2]));
		const float Size = Diagonal > 300 ? 1.f : (Diagonal < 50 ? 0.4f : ((Diagonal - 50) / 250.f) * 0.6f + 0.4f);
		for (unsigned I = 0; I < Rim.size(); ++I)
		{
			if (I % 2 == 0 && Length(Subtract(Rim[I], Corners[I / 2])) < 0.1f)
			{
				continue;
			}
			Spikes(*this, Rim[(I + 7) % 8], Rim[I], Rim[(I + 1) % 8], Centre, Width * 0.25f, Size);
		}
	}
}

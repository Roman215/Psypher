#include "Presentation/BalloonBody.h"

#include <algorithm>
#include <vector>

namespace Psypher::Presentation
{
	using namespace BalloonGeometry;

	void FBalloonBodyPainter::Polygon(EBalloonPolygon Kind, std::span<const Point> Points) const
	{
		if (Fill)
		{
			QueueBalloonPolygon(List, Paint.SplitLayers ? Style.SplitView : Style.FillView, Kind, Points, EBalloonSurface::Fill, Paint, Style);
		}
		if (Border)
		{
			QueueBalloonPolygon(List, Paint.SplitLayers ? Style.SplitView : Style.BorderView, Kind, Points, EBalloonSurface::Border, Paint, Style);
		}
	}

	namespace
	{
		void Paper(const FBalloonBodyPainter& Draw, const std::array<float, 4>& B, bool Wide, bool Flat)
		{
			const auto [X, Y, W, H] = B;
			const float Right = X + W, Bottom = Y + H, Centre = W * 0.5f + X, Swell = Draw.PaperSwell;
			if (Flat)
			{
				const std::array<Point, 6> Strip{
				    {{X, Bottom - 10}, {X, Y}, {Centre, Bottom - 10}, {Centre, Y}, {Right, Bottom - 10}, {Right, Y}}};
				Draw.Polygon(EBalloonPolygon::Strip, Strip);
				return;
			}
			auto Roll = [&](uint32 Limit) { return static_cast<float>(Next(Draw.Random) % Limit); };
			const auto Quarter = Simulation::TruncateToInt32(W * 0.25f);
			if (Quarter <= 0)
			{
				return;
			}
			const float LeftBottom = X - Roll(15), LeftTop = X - Roll(15);
			const float MidBottom = Centre - Roll(Quarter), MidTop = Centre + Roll(Quarter);
			const float RightBottom = Roll(15) + Right, RightTop = Roll(15) + Right;
			const float Down = Roll(15), Up = Roll(15);
			if (!Wide)
			{
				const std::array<Point, 6> Strip{{{LeftBottom, Bottom},
				                                  {LeftTop, Y},
				                                  {MidBottom, (Down + Y) + H + Swell},
				                                  {MidTop, (Y - Swell) - Up},
				                                  {RightBottom, Bottom},
				                                  {RightTop, Y}}};
				Draw.Polygon(EBalloonPolygon::Strip, Strip);
				return;
			}
			const float DownRight = Roll(15), UpRight = Roll(15);
			const std::array<Point, 10> Strip{{{LeftBottom, Bottom},
			                                   {LeftTop, Y},
			                                   {(MidBottom + LeftBottom) * 0.5f, Down + Bottom + Swell},
			                                   {(MidTop + LeftTop) * 0.5f, (Y - Swell) - Up},
			                                   {MidBottom, Bottom + 6},
			                                   {MidTop, Y - 6},
			                                   {(MidBottom + RightBottom) * 0.5f, DownRight + Bottom + Swell},
			                                   {(MidTop + RightTop) * 0.5f, (Y - Swell) - UpRight},
			                                   {RightBottom, Bottom},
			                                   {RightTop, Y}}};
			Draw.Polygon(EBalloonPolygon::Strip, Strip);
		}

		void Rounded(const FBalloonBodyPainter& Draw, const std::array<Point, 4>& Corners, Point Centre, float W,
		             float H)
		{
			const float Extent = (std::min(W, H) * 0.5f) * 1.4142f;
			std::vector<Point> Fan{Centre};
			for (std::size_t Side = 0; Side < 4; ++Side)
			{
				const auto A = Corners[Side], B = Corners[(Side + 1) % 4];
				const auto D = Subtract(B, A);
				const Point Start = WithLength(Rotate(D, -0.7853982f), Extent);
				const Point End = WithLength(Rotate(D, 0.7853982f), Extent);
				const int32 Steps = Simulation::TruncateToInt32((Side % 2 ? H : W) / 20.f + 2);
				const float Step = 1.f / static_cast<float>(Steps);
				for (int32 J = 0; J < Steps; ++J)
				{
					Fan.push_back(Hermite(A, Start, B, End, static_cast<float>(J) * Step));
				}
			}
			Draw.Polygon(EBalloonPolygon::Fan, Fan);
		}
	}

	void FSceneBalloon::QueueGeometry(FDisplayList& List, const FSceneBalloonFrame& Frame, int32 Age, uint8 Theme,
	                                  const FSceneBalloonStyle& Style)
	{
		if (!Frame.Body)
		{
			return;
		}
		const auto [X, Y, W, H] = *Frame.Body;
		const std::array<Point, 4> Corners{{{X, Y}, {X + W, Y}, {X + W, Y + H}, {X, Y + H}}};
		const Point Centre{W * 0.5f + X, H * 0.5f + Y};
		const auto Kind = (Flags >> 8) & 15;
		FBalloonPaint Paint{Theme,
		                    Style.ThemeOverride,
		                    std::min(static_cast<float>(Age) / 18.f, 1.f),
		                    Kind == 2,
		                    (Flags & 4) != 0,
		                    Frame.Tail && Frame.Tail->FromFallback,
		                    (Flags & 0x80) ? std::optional(Opacity) : std::nullopt};
		for (int Pass = 0; Pass < (Paint.SplitLayers ? 2 : 1); ++Pass)
		{
			RandomState = Seed;
			Next(RandomState);
			const FBalloonBodyPainter Draw{List,      Style.Shapes, Paint, !Paint.SplitLayers || Pass == 1,
			                               Pass == 0, RandomState, Style.PaperSwell};
			switch (Kind)
			{
			case 1:
				Paper(Draw, *Frame.Body, W - Style.PaperMargin > Style.FontSize * 11, Paint.Opacity.has_value());
				break;
			case 2:
			case 6:
				Rounded(Draw, Corners, Centre, W, H);
				break;
			case 3:
				Draw.Polygon(EBalloonPolygon::Quad, Corners);
				break;
			case 5:
				Draw.Burst(Corners, Centre, W, H);
				break;
			}
			const uint32 Placement = (Flags >> 16) & 15;
			const bool HasBodyStyle = Kind == 1 || Kind == 2 || Kind == 3 || Kind == 5 || Kind == 6;
			// A split pass can reuse the last tail box after its actor disappears.
			const bool DrawTail = Paint.SplitLayers ? HasBodyStyle : Frame.Tail.has_value();
			if (Placement != 15 && DrawTail)
			{
				const auto& Target = Frame.Tail ? Frame.Tail->Corners : LastTailCorners;
				Draw.Tail(*Frame.Body, Target, Kind == 2 ? 3 : Placement);
			}
		}
	}
}

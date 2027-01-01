#include "Presentation/BalloonShape.h"
#include "Presentation/BalloonContour.h"
#include "Presentation/Data/BalloonInkData.h"
#include "Presentation/DisplayList.h"
#include "Simulation/Math/SingleFloat.h"

namespace Psypher::Presentation
{
	FBalloonShapeStyle FBalloonShapeStyle::Read(const FRefinedParameters& P)
	{
		return {P.Float(6373),      P.Float(6374),
		        P.Float(6375),      P.Float(6376),
		        P.Float(6367) != 0, {P.Float(6377) != 0, P.Float(6378) != 0, P.Float(6379) != 0, P.Float(6380) != 0}};
	}

	namespace
	{
		std::array<uint8, 4> SurfaceColour(EBalloonSurface Surface, const FBalloonPaint& Paint)
		{
			const int32 Selected = Paint.ThemeOverride > 0 ? Paint.ThemeOverride : Paint.Theme;
			const auto& Ink = BalloonInkData::Themes[Selected < 6 ? Selected : 1];
			auto Colour = Paint.Alternate ? Ink.AlternateFill : Ink.Fill;
			if (Surface == EBalloonSurface::Border)
			{
				Colour = Paint.Alternate ? Ink.AlternateBorder : Ink.Border;
				const auto Start = Paint.Alternate ? Ink.AlternateOpeningBorder : Ink.OpeningBorder;
				if (Paint.Progress < 1)
				{
					for (int I = 0; I < 3; ++I)
					{
						Colour[I] = static_cast<uint8>(
						    Simulation::TruncateToInt32(Start[I] + (Colour[I] - Start[I]) * Paint.Progress));
					}
				}
			}
			if (Paint.Fallback)
			{
				Colour = {255, 0, 0, 255};
			}
			if (Paint.Opacity)
			{
				Colour[3] = *Paint.Opacity;
			}
			return Colour;
		}
	}

	void QueueBalloonPolygon(FDisplayList& List, uint32 View, EBalloonPolygon Polygon,
	                         std::span<const FBalloonPoint> Points, EBalloonSurface Surface, const FBalloonPaint& Paint,
	                         const FBalloonShapeStyle& Style)
	{
		const bool Strip = Polygon == EBalloonPolygon::Strip, Fan = Polygon == EBalloonPolygon::Fan;
		const bool Triangle = Polygon == EBalloonPolygon::Triangle, Quad = Polygon == EBalloonPolygon::Quad;
		if (Points.size() < 3 || (Triangle && Points.size() != 3) || (Quad && Points.size() != 4) ||
		    (Fan && Points.size() < 5) || Style.Hidden || Style.Suppressed[static_cast<std::size_t>(Polygon)] ||
		    (!Strip && Paint.Theme == 5))
		{
			return;
		}

		const bool Border = Surface == EBalloonSurface::Border;
		std::vector<FBalloonPoint> Built;
		if (Border)
		{
			Built = BalloonBorder(Polygon, Points);
			Points = Built;
		}
		const auto Colour = SurfaceColour(Surface, Paint);
		std::vector<FShapeVertex> Vertices;
		Vertices.reserve(Points.size() + 1);
		for (auto P : Points)
		{
			Vertices.push_back({{P[0], P[1], 0}, Colour, {}});
		}
		if (Fan && !Border)
		{
			Vertices.push_back(Vertices[1]);
		}
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(Strip ? EShapeKind::TriangleStrip : EShapeKind::TriangleFan);
		Item.Vertices = Vertices;
		constexpr std::size_t Most = 18;
		std::array<Simulation::FMatrix44, Most> Matrices;
		std::array<uint8, Most> Opacities;
		std::size_t Count = 0;
		if (!Border && (Triangle || Quad))
		{
			Opacities[Count] = Colour[3];
			Matrices[Count++] = Item.World;
		}
		float Offset = Style.Offset;
		float Alpha = Style.Alpha;
		for (int Round = 0; Round < Style.Rounds && Count + 5 <= Most; ++Round)
		{
			const auto CopyAlpha = static_cast<uint8>(Simulation::TruncateToInt32(Alpha * Colour[3]));
			for (float Y : {-Offset, Offset})
			{
				for (float X : {-Offset, Offset})
				{
					Opacities[Count] = CopyAlpha;
					auto& Matrix = Matrices[Count++] = Simulation::FMatrix44::Identity();
					Matrix.Rows[3][0] = X;
					Matrix.Rows[3][1] = Y;
				}
			}
			Offset += Offset * Style.OffsetGrowth;
			Alpha *= Style.AlphaDecay;
		}
		if (Style.CopyOpacity == EBalloonCopyOpacity::SharedFinal)
		{
			// The original draws every placement from the vertex buffer written by the last round.
			Opacities.fill(Opacities[Count - 1]);
		}
		else
		{
			Opacities[Count] = Colour[3];
		}
		Matrices[Count++] = Item.World;
		const int32 Layer = Paint.SplitLayers ? 3 : (Border ? 0 : 1);
		for (std::size_t First = 0; First < Count;)
		{
			std::size_t End = First + 1;
			while (End < Count && Opacities[End] == Opacities[First]) { ++End; }
			for (auto& Vertex : Vertices) { Vertex.Colour[3] = Opacities[First]; }
			List.QueueShapeInstances(View, Layer, 0, Item, std::span(Matrices).subspan(First, End - First));
			First = End;
		}
	}
}

#pragma once

#include "Presentation/BalloonGeometry.h"
#include "Presentation/SceneBalloon.h"

namespace Psypher::Presentation
{
	struct FBalloonBodyPainter
	{
		FDisplayList& List;
		const FBalloonShapeStyle& Style;
		FBalloonPaint Paint;
		bool Fill, Border;
		uint32& Random;
		float PaperSwell = 7;

		void Polygon(EBalloonPolygon Kind, std::span<const FBalloonPoint> Points) const;
		void Burst(const std::array<FBalloonPoint, 4>& Corners, FBalloonPoint Centre, float Width, float Height) const;
		void Tail(const std::array<float, 4>& Body, const std::array<FBalloonPoint, 2>& Speaker,
		          uint32 Placement) const;
	};
}

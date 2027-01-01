#pragma once

#include "Presentation/BalloonBody.h"

namespace Psypher::Presentation
{
	BalloonGeometry::Point EllipseOffset(BalloonGeometry::Point Direction, BalloonGeometry::Point Radius);
	void DrawStraightBalloonTail(const FBalloonBodyPainter& Draw, const std::array<float, 4>& Body,
	                             FBalloonPoint Speaker, FBalloonPoint Radius);
}

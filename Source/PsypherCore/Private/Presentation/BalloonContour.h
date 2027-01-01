#pragma once

#include "Presentation/BalloonShape.h"

#include <vector>

namespace Psypher::Presentation
{
	std::vector<FBalloonPoint> BalloonBorder(EBalloonPolygon Polygon, std::span<const FBalloonPoint> Points);
}

#include "Simulation/RefinedView.h"
#include "Simulation/Math/LibraryMath.h"

#include <cmath>

namespace Psypher
{
	float StageLapX(float X, float Period)
	{
		if (X >= 0 && X < Period) { return X; }
		float Wrapped = Simulation::Fmodf(X, Period);
		if (X < 0) { Wrapped += Period; }
		return X + (Wrapped - X);
	}

	float FRefinedView::WrappedX(float Place) const
	{
		if (!bStageLoops || !(StageWidth > 0) || !std::isfinite(StageWidth) || !std::isfinite(Place))
		{
			return Place;
		}
		while (Place < 0 || Place >= StageWidth)
		{
			const float Next = Place < 0 ? Place + StageWidth : Place - StageWidth;
			if (Next == Place)
			{
				// At this magnitude a single lap is too small to change the coordinate.
				Place = std::fmod(Place, StageWidth);
			}
			else
			{
				Place = Next;
			}
		}
		return Place;
	}

	float FRefinedView::NearerX(float Place) const
	{
		float Shift = 0.0f;
		if (bStageLoops)
		{
			if (X - StageReach > Place)
			{
				return StageWidth + Place;
			}
			if (Place > StageReach + X)
			{
				Shift = -StageWidth;
			}
		}
		return Shift + Place;
	}
}

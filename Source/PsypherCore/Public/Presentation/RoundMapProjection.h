#pragma once

#include "Presentation/RoundPortalMarker.h"
#include "Simulation/Math/SingleFloat.h"

namespace Psypher::Presentation
{
	struct FRoundMapPortal
	{
		FRoundPortalMarker Marker;
		std::array<float,2> Direction{};
	};

	/** A stage's footprint on the round map and the transform shared by its portals. */
	class FRoundMapProjection
	{
	public:
		PSYPHERCORE_API FRoundMapProjection(const FMapStageFields& Stage, Simulation::EMultiplyAdd Arithmetic);
		/** A place of the stage's on the map. */
		PSYPHERCORE_API std::array<float,2> Project(std::array<float,2> Point) const;
		PSYPHERCORE_API FRoundMapPortal PlacePortal(const FMapPortalFields& Portal, FRoundPortalState State) const;

		int32 Icon = 0, AlternateIcon = 10, SizeClass = 0;
		float Radius = 0;
		std::array<float,2> Size{58,48};
		std::array<float,4> Bounds{};

	private:
		std::array<float,2> Minimum, Maximum, Centre;
		float Rotation;
		bool Loop, Empty;
		Simulation::EMultiplyAdd Rule;
	};
}

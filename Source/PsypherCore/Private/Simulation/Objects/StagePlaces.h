#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Psypher
{
	struct FStageCameraLayout;

	/** Places on a Refined stage as objects measure them, the nearer way round a stage that loops. */
	namespace StagePlaces
	{
		/** The copy of a place across that lies nearer another on a looping stage (the place itself on any other, or
		 * with no stage). */
		float NearerX(const FStageCameraLayout* Stage, float From, float X);

		/** A place across brought within a looping stage's width (the place itself on any other, or with no stage). */
		float WrapX(const FStageCameraLayout* Stage, float X);

		/** Which side of a place another lies: 1 to its right, -1 to its left or level. */
		float SideOf(const FStageCameraLayout* Stage, float X, float OtherX);

		/** How a distance is measured: across only, down only, or straight. */
		enum class EMeasure : uint8 { Across, Down, Straight };

		/** The distance between two places by a measure (both as given: bring the second nearer first). */
		float Distance(const std::array<float, 2>& A, const std::array<float, 2>& B, EMeasure Measure);
		/** Its square, as the original compares some distances without the root. */
		float DistanceSquared(const std::array<float, 2>& A, const std::array<float, 2>& B, EMeasure Measure);
	}
}

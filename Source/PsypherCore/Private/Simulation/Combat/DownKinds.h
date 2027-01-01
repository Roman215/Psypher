#pragma once

#include "Formats/RefinedParameters.h"

#include <array>

namespace Psypher::DownKinds
{
	/** A down kind's launch: its speed across (by the striker's facing) and up. */
	std::array<float, 2> Launch(const FRefinedParameters& Parameters, int32 Kind);

	/** A kind whose launch goes by the height between the struck body and its striker: the launch at the upper height
	 * and that height, then the lower's. */
	struct FLaunchByHeight
	{
		std::array<float, 2> Upper{}, Lower{};
		float UpperHeight = 0.0f, LowerHeight = 0.0f;
	};
	/** The kind's launch by height, or none for a kind whose launch is fixed. */
	bool LaunchByHeight(const FRefinedParameters& Parameters, int32 Kind, FLaunchByHeight& Out);

	/** Its gravity while rising, and while falling. */
	float RisingGravity(const FRefinedParameters& Parameters, int32 Kind);
	float FallingGravity(const FRefinedParameters& Parameters, int32 Kind);

	/** How much of its speed across a body thrown down by the kind keeps as it bounces back off the camera's edge, or
	 * a negative rate for a kind that passes the edge. */
	float CameraBounceRate(const FRefinedParameters& Parameters, int32 Kind);

	/** How much of the speed it lands with a body thrown down by the kind bounces up again with, or none. */
	float GroundBounceRate(int32 Kind);
}

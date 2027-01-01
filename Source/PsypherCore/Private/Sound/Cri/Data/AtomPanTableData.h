#pragma once

// Written from the game's programs; held to them by the project's tools. Do not edit.

#include "Foundation/Types.h"

namespace Psypher::Cri::AtomPanTableData
{
	struct FPanSpeaker
	{
		float Angle;
		uint8 Output;
		float Weight;
	};

	/** The speakers the pan shares a sound among, round the listener: each one's angle (degrees clockwise from the
	 * front), the output it is and its weight. */
	inline constexpr FPanSpeaker Speakers[] = {
		{-0x1.ep+6f, 4, 0x1p+0f},
		{-0x1.ep+4f, 0, 0x1p+0f},
		{0x1.ep+4f, 1, 0x1p+0f},
		{0x1.ep+6f, 5, 0x1p+0f},
	};

	/** A one-channel sound's own angle. */
	inline constexpr float MonoAngles[] = {
		0.0f,
	};

	/** A two-channel sound's channels' own angles. */
	inline constexpr float StereoAngles[] = {
		-0x1.ep+4f, 0x1.ep+4f,
	};

}

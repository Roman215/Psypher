#pragma once

#include "Foundation/Types.h"
#include "Sound/Cri/AtomRouting.h"

#include <array>

namespace Psypher::Cri
{
	/** Each of a sound's channels' level at each of the output's speakers. */
	using FAtomSpeakerLevels = std::array<std::array<float, AtomSpeakers>, 2>;

	/**
	 * The levels the sound library's pan gives a sound of one or two channels on the game's eight outputs: each channel
	 * placed at its own angle (the middle for one channel, 30 degrees either side for two) turned by the pan angle, and
	 * shared between the two speakers of the library's ring it falls between (the front pair at 30 degrees either side,
	 * the side pair at 120) by a quarter turn of sine and cosine (the library's own short series), so its power stays
	 * whole; the centre and low-frequency levels added besides (a pair's channels each at -3 dB of them). The library's
	 * single-precision arithmetic, in its order.
	 */
	PSYPHERCORE_API FAtomSpeakerLevels PanLevels(uint32 Channels, float Angle, float CentreLevel, float LowFrequencyLevel);
}

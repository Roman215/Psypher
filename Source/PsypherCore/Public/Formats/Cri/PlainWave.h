#pragma once

#include "Formats/WaveFile.h"
#include "Foundation/Types.h"

#include <vector>

namespace Psypher::Cri
{
	/**
	 * A recording as one of the sound library's waves, for as many channels as the voice it is played by takes, at the most Rate
	 * frames a second: an HCA header whose compression is none ("pcm"), and blocks of 1024 frames as HCA's, their samples as they
	 * are. One that is to loop and names no loop of its own loops as a whole.
	 */
	PSYPHERCORE_API std::vector<uint8> MakePlainWave(const FWaveFile& Recorded, uint32 Channels, uint32 Rate, bool bLoops);
}

#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace Psypher
{
	/** A recording as a WAV file holds it: its samples of 16 bits, the channels' by turns, and the part of it that plays again and
	 * again, where it names one (its first frame and the one after its last). */
	struct FWaveFile
	{
		uint32 Channels = 0;
		uint32 Rate = 0;
		std::vector<int16> Samples;
		std::optional<std::pair<uint32, uint32>> Loop;

		std::size_t Frames() const { return Channels == 0 ? 0 : Samples.size() / Channels; }
	};

	/** Uncompressed ones, of 8, 16, 24 or 32 bits a sample, or 32 bits of floating point. */
	PSYPHERCORE_API TResult<FWaveFile> ReadWaveFile(std::span<const uint8> File);
	PSYPHERCORE_API std::vector<uint8> WriteWaveFile(const FWaveFile& Wave);
}

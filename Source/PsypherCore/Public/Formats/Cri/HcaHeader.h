#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>

namespace Psypher::Cri
{
	/** HCA's samples a block holds, a channel. */
	inline constexpr uint32 HcaBlockSamples = 1024;
	/** The samples one decode step makes, a channel: an eighth of a block. */
	inline constexpr uint32 HcaSubframeSamples = 128;
	inline constexpr uint32 HcaMaxChannels = 16;
	/** How large a block of plain samples is: its sync word, then sixteen bits a sample, the channels' by turns. */
	constexpr uint32 HcaPlainBlockSize(uint32 Channels) { return 2 + HcaBlockSamples * Channels * 2; }

	/**
	 * The header of one of CRI's HCA waves, the codec of every wave of the game's banks: big-endian chunks, each name's
	 * bytes perhaps masked in their high bits. The format (channels, rate, blocks, the samples the encoder put before the
	 * sound and after it), the compression (a block's size, the resolutions, the tracks, the channels' arrangement, the
	 * bands: all, the base ones, the stereo ones, a high group's), and where present the loop, the cipher and a volume.
	 */
	struct FHcaHeader
	{
		uint16 Version = 0;
		uint16 HeaderSize = 0;
		uint32 Channels = 0;
		uint32 Rate = 0;
		uint32 Blocks = 0;
		uint32 Delay = 0;
		uint32 Padding = 0;
		uint32 BlockSize = 0;
		uint32 MinResolution = 0;
		uint32 MaxResolution = 0;
		uint32 Tracks = 0;
		uint32 Arrangement = 0;
		uint32 TotalBands = 0;
		uint32 BaseBands = 0;
		uint32 StereoBands = 0;
		uint32 HighGroupBands = 0;
		uint32 LoopStart = 0;
		uint32 LoopEnd = 0;
		uint32 LoopStartDelay = 0;
		uint32 LoopEndPadding = 0x400;
		uint32 Cipher = 0;
		float Volume = 1.0f;
		/** Whether the header has a loop chunk (without one the loop's fields keep their defaults). */
		bool bHasLoop = false;
		/** The port's own kind, for the recordings of mods (MakePlainWave): its blocks hold the samples as they are. */
		bool bPlain = false;

		/** Read and checked as the game's decoder reads and checks it; refused where the decoder refuses. */
		PSYPHERCORE_API static TResult<FHcaHeader> Parse(std::span<const uint8> Bytes);

		bool Loops() const { return bHasLoop; }
		/** The sound's samples, a channel, the encoder's own left out. */
		uint64 Samples() const { return uint64{Blocks} * HcaBlockSamples - Delay - Padding; }
		/** The loop's first sample and the one after its last, counted from the sound's first. */
		uint64 LoopStartSample() const { return uint64{LoopStart} * HcaBlockSamples - Delay + LoopStartDelay; }
		uint64 LoopEndSample() const { return (uint64{LoopEnd} + 1) * HcaBlockSamples - LoopEndPadding - Delay; }
		/** The groups of rebuilt high bands, by C's division of the bands above the base and stereo ones. */
		PSYPHERCORE_API int32 HighGroups() const;
	};
}

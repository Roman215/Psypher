#pragma once

#include "Formats/Cri/HcaDecoder.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <optional>
#include <span>
#include <vector>

namespace Psypher::Cri
{
	/** What a call of a codec did: the input bytes it took and the frames it made. */
	struct FAtomDecoded
	{
		uint32 Consumed = 0;
		uint32 Made = 0;
	};

	/**
	 * CRI's HCA codec as the sound library drives it, a call at a time: given the input left (up to two runs of bytes)
	 * and an output of a buffer a channel with room for some frames, it reads the wave's header on its first call
	 * (choosing the samples to skip, the start's place within its block, and the samples to make, to the end or to the
	 * loop's end), then feeds a block whenever its decoder wants one and the input holds it whole, and decodes subframes
	 * while 128 frames of room remain and the block lasts. Once the loop's end has been made it starts again from the
	 * loop's first sample, the input then being the loop's blocks. With less than 128 frames of room it does nothing.
	 */
	class FAtomHcaCodec
	{
	public:
		/** For waves of up to MostChannels channels. */
		explicit FAtomHcaCodec(uint32 MostChannels) : ChannelCapacity(MostChannels) {}

		/** Ready for a new sound: its header to read, from its first sample, its loop honoured. */
		PSYPHERCORE_API void Reset();

		/** The next sound started at its sample Sample (wrapped into its loop when at or past the loop's end). */
		void Seek(int32 Sample) { StartSample = Sample; }

		/** The next sound played through its loop to its end. */
		void DisableLoop() { bLoopDisabled = true; }

		/**
		 * A call: from First, then Second, into Out (a buffer a channel, each with room for Room frames). Refused where
		 * the library's codec fails: a header its decoder refuses, a block read past the decoder's tables.
		 */
		PSYPHERCORE_API TResult<FAtomDecoded> Decode(std::span<const uint8> First, std::span<const uint8> Second,
			std::span<float* const> Out, uint32 Room);

	private:
		/** A block fed, when the input holds one whole: the bytes taken (none while it holds less). */
		struct FFed
		{
			uint32 Consumed = 0;
			bool bFed = false;
		};

		TResult<FAtomDecoded> ReadHeader(std::span<const uint8> First, std::span<const uint8> Second);
		FFed Feed(std::span<const uint8> First, std::span<const uint8> Second);

		uint32 ChannelCapacity = 0;
		std::optional<FHcaDecoder> Decoder;
		/** A subframe's samples, 128 a channel, before they are placed. */
		std::vector<float> Subframe;
		/** A header or block that lies across both runs of input, joined. */
		std::vector<uint8> Joined;
		bool bHeaderRead = false;
		bool bLoopDisabled = false;
		int32 StartSample = 0;
		/** The samples the loop's first block holds before the loop's first. */
		int32 LoopStartCut = 0;
		/** The loop's samples; none for a sound that plays to its end. */
		int64 LoopLength = 0;
	};
}

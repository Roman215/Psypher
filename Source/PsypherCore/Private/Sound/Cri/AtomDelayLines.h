#pragma once

#include "Foundation/Types.h"

#include <span>
#include <vector>

namespace Psypher::Cri
{
	/**
	 * A ring of frames, one ring a channel, written at one position and read at another a delay behind: CRI's reverb's
	 * delays, each operation as the library performs it.
	 */
	struct FAtomDelayLine
	{
		uint32 Delay = 0;
		uint32 Maximum = 0;
		uint32 Write = 0;
		uint32 Read = 0;
		uint32 Channels = 0;
		uint32 Length = 0;
		std::vector<float> Frames;

		/** A silent ring for delays up to Maximum frames, its delay half that. */
		void Initialize(uint32 RingChannels, uint32 MaximumDelay);

		/** The delay set (at most the maximum), the read position moved behind the write position by it. */
		void SetDelay(uint32 NewDelay);

		/** The frames of each channel written at the write position, which moves on. */
		void WriteFrames(uint32 Count, std::span<float* const> Channels);

		/** The frames of each channel read from the read position, which moves on. */
		void ReadFrames(uint32 Count, std::span<float* const> Channels);

		/** The first channel's frames written, then the same count read back into it. */
		void Pass(uint32 Count, float* Channel);

		float* Ring(uint32 Channel) { return Frames.data() + static_cast<std::size_t>(Channel) * Length; }
	};

	/** A delay whose change of length cross-fades from the old read position to the new over 512 frames. */
	struct FAtomFadingDelay : FAtomDelayLine
	{
		uint32 Target = 0;
		uint32 Progress = 0;
		uint32 FadeLength = 0;

		void Initialize(uint32 RingChannels, uint32 MaximumDelay);

		/** The delay to fade to (at most the ring's length), the fade begun. */
		void SetTarget(uint32 NewTarget);

		/** Each channel's frames written, and the frames a delay behind read into the same buffers. */
		void Process(uint32 Count, std::span<float* const> Channels);
	};

	/** A one-channel all-pass of a delay and a coefficient (Schroeder's). */
	struct FAtomAllpass : FAtomDelayLine
	{
		float Coefficient = 0.0f;

		/** The delay (16 frames to the maximum) and the coefficient (within 0.99 either way) set. */
		void Set(uint32 NewDelay, float NewCoefficient);

		/** The frames passed through, in place. */
		void Process(uint32 Count, float* Channel);
	};
}

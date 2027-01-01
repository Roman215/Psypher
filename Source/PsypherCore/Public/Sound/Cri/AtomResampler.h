#pragma once

#include "Foundation/Types.h"

#include <array>
#include <span>

namespace Psypher::Cri
{
	/** What a call of the resampler made: its channels (none when it made no frame) and frames. */
	struct FAtomResampled
	{
		uint32 Channels = 0;
		uint32 Frames = 0;
	};

	/**
	 * CRI's mixer's resampler, which brings a voice's rate to the mixer's: linear interpolation at a step in 4.12 fixed
	 * point, its position carried from call to call against the last eight frames of the input before (and the first of
	 * the input now), kept for each channel. A plain value.
	 */
	struct FAtomResampler
	{
		static constexpr int32 Unity = 0x1000;
		static constexpr uint32 MaximumChannels = 8;
		/** The history a channel keeps: the eight frames before the input, then the input's first. */
		static constexpr uint32 HistoryFrames = 9;

		/** When it brings a rate up, the frames it holds back so that it never reads past its input. */
		int32 HeldBack = 0;
		int32 Step = Unity;
		/** The next frame's place, in 4.12 fixed point, from the input's first frame (negative: in the history). */
		int32 Position = 0;
		uint32 Channels = 0;
		std::array<std::array<float, HistoryFrames>, MaximumChannels> History{};

		/** A resampler for the given channels, at the mixer's own rate. */
		PSYPHERCORE_API static FAtomResampler Made(uint32 Channels);

		/** Back to the first frame of a new input: no position, no history (its step kept). */
		PSYPHERCORE_API void Reset();

		/** The step from a voice's rate to the mixer's, the voice's rate at most eight times the mixer's. */
		PSYPHERCORE_API void SetRate(int32 Rate, int32 OutputRate);

		/** Whether the rate differs from the mixer's (else the voice's frames go to the mixer as they are). */
		bool Converts() const { return Step != Unity; }

		/** The frames of input that Frames frames of output need. */
		PSYPHERCORE_API uint32 InputFor(uint32 Frames) const;

		/**
		 * Up to Requested frames of the first Count channels made from InputFrames frames of input (each channel's
		 * input followed by one frame it may read), as many as the input holds; the history and the position carried to
		 * the next call, unless the call makes no frame (then no channels). Count is the caller's, as the library's
		 * caller passes it: with none, the position moves on and nothing is written.
		 */
		PSYPHERCORE_API FAtomResampled Resample(uint32 Count, uint32 InputFrames, std::span<const float* const> Input,
			uint32 Requested, std::span<float* const> Output);
	};
}

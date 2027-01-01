#pragma once

#include "Foundation/Types.h"

#include <memory>
#include <span>

namespace Psypher::Cri
{
	/**
	 * The reverb's seventeen parameters, in the configuration's order: I3DL2's eleven (levels in millibels, times in
	 * seconds), then six levels of CRI's own (millibels) for the inputs and outputs by speaker pair. The defaults are
	 * the library's own.
	 */
	struct FAtomReverbParameters
	{
		float Room = -1000.0f;
		float RoomHighFrequency = -100.0f;
		float DecayTime = 1.49f;
		float DecayHighFrequencyRatio = 0.83f;
		float Reflections = -2602.0f;
		float ReflectionsDelay = 0.007f;
		float Reverb = 200.0f;
		float ReverbDelay = 0.011f;
		/** Percent. */
		float Diffusion = 100.0f;
		/** Percent. */
		float Density = 100.0f;
		/** Hz. */
		float HighFrequencyReference = 5000.0f;
		float FrontInput = 0.0f;
		float BackInput = 0.0f;
		float CentreInput = -10000.0f;
		float FrontOutput = 0.0f;
		float BackOutput = 0.0f;
		float CentreOutput = -10000.0f;
	};

	struct FAtomReverbOutput
	{
		uint32 Channels = 0;
		uint32 Frames = 0;
	};

	/**
	 * CRI's mixer's reverb (the configuration's effect type 14), operation for operation: the input brought to two
	 * channels, a high shelf for the room's high frequencies, the early reflections' delay, a network of delays mixing
	 * the two sides by sums and differences (the density), the late reverb's delay, then four delay lines fed back
	 * through a sum-and-difference matrix, a shelf each for the decay's high frequencies, an all-pass each (the
	 * diffusion) and the decay's gain. Its output is the late lines and the early reflections at their levels, by
	 * speaker. It runs on blocks of frames a multiple of 32, as the mixer gives it.
	 */
	class FAtomReverb
	{
	public:
		/** A reverb for Channels output channels (at most six are used) at Rate frames a second, its parameters the
		 * defaults. */
		PSYPHERCORE_API FAtomReverb(uint32 Channels, uint32 Rate);
		PSYPHERCORE_API ~FAtomReverb();
		PSYPHERCORE_API FAtomReverb(FAtomReverb&& Other) noexcept;
		PSYPHERCORE_API FAtomReverb& operator=(FAtomReverb&& Other) noexcept;

		PSYPHERCORE_API void SetParameters(const FAtomReverbParameters& Parameters);

		/**
		 * Frames of InputChannels channels (their frames beyond InputFrames silenced in place) reverberated into
		 * Outputs; with no input, its tail until the tail has run out (then no channels and no frames). Inputs must hold
		 * at least one buffer even without input.
		 */
		PSYPHERCORE_API FAtomReverbOutput Process(uint32 InputChannels, uint32 InputFrames,
			std::span<float* const> Inputs, uint32 Frames, std::span<float* const> Outputs);

	private:
		struct FState;
		std::unique_ptr<FState> State;
	};
}

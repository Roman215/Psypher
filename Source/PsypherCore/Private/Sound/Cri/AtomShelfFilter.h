#pragma once

#include "Foundation/Types.h"

#include <array>
#include <span>

namespace Psypher::Cri
{
	/** A biquad's coefficients: the denominator's (feedback) and the numerator's (feed-forward), unnormalised. */
	struct FAtomBiquadCoefficients
	{
		std::array<float, 3> Denominator{};
		std::array<float, 3> Numerator{};
	};

	/**
	 * Robert Bristow-Johnson's shelving filters as CRI's reverb designs them: the corner frequency kept between 10 Hz
	 * and 100 Hz below the Nyquist frequency, A the square root of the gain (an amplitude, at least 2^-16), alpha the
	 * corner's sine over twice Quality (at least 0.001, else 0.002 in all).
	 */
	FAtomBiquadCoefficients LowShelf(float Rate, float Frequency, float Quality, float Gain);
	FAtomBiquadCoefficients HighShelf(float Rate, float Frequency, float Quality, float Gain);

	/**
	 * A biquad run four frames at a time, as the reverb runs one: the coefficients normalised into an eight-column
	 * matrix that makes four outputs from four inputs and the two inputs and two outputs before them, its sums in the
	 * original's order. Each channel keeps those four values (x[n-2], x[n-1], y[n-2], y[n-1]).
	 */
	struct FAtomBiquadBlock
	{
		/** Column by column, four lanes each. */
		std::array<float, 32> Matrix{};

		void Set(const FAtomBiquadCoefficients& Coefficients);

		/** The channels filtered in place, eight frames at a time: frames beyond a multiple of eight are left. */
		void Process(std::span<std::array<float, 4>> States, uint32 Frames, std::span<float* const> Channels) const;
	};
}

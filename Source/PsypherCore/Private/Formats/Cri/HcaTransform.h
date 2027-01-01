#pragma once

#include "Formats/Cri/HcaDecoder.h"

#include <span>

namespace Psypher::Cri
{
	/**
	 * HCA's inverse transform of a subframe's 128 coefficients into 128 samples, as CRI's library computes it: two
	 * stages of butterflies, two of rotations, and a last that rotates, windows, keeps one half for the next subframe and
	 * adds the half the last one kept. The coefficients serve as scratch, as they do in the library.
	 */
	void InverseTransform(FHcaOverlap& Overlap, std::span<float, HcaSubframeSamples> Coefficients,
		std::span<float, HcaSubframeSamples> Out);
}

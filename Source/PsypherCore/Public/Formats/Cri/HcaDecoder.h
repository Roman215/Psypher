#pragma once

#include "Formats/Cri/HcaHeader.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace Psypher::Cri
{
	/** A channel's half of the last subframe's transform, which the next one adds to its own. */
	struct FHcaOverlap
	{
		std::array<std::array<float, HcaSubframeSamples>, 2> Halves{};
		/** Which half the next transform writes into. */
		bool bSecond = false;
	};

	/**
	 * CRI's HCA decoder, as the game's library decodes: a block is fed whole, and each decode step makes one subframe,
	 * an eighth of a block, reading the block's scale factors with its first. The samples to skip first (the encoder's,
	 * or those before a loop's start) and the samples to make after them are the player's, as the library's player sets
	 * them, and the steps take them as the library does: a subframe far from the first sample passed over unread, one
	 * nearer decoded without its transform, the last ones before it transformed and dropped. Every float operation is
	 * single precision in the library's order, so the samples are the original's to the bit.
	 */
	class FHcaDecoder
	{
	public:
		PSYPHERCORE_API static TResult<FHcaDecoder> Create(const FHcaHeader& Header);

		/** Made anew for another wave's header, keeping its storage where it suffices; refused as Create refuses. */
		PSYPHERCORE_API std::optional<FError> Restart(const FHcaHeader& Header);

		const FHcaHeader& Header() const { return Format; }

		/** The samples to skip, then the samples to make. */
		void SetRange(uint64 Skip, uint64 Count)
		{
			SkipLeft = static_cast<int64>(Skip);
			CountLeft = static_cast<int64>(Count);
		}

		/** Takes the next block, which must start with its sync word. */
		PSYPHERCORE_API std::optional<FError> Feed(std::span<const uint8> Block);

		/** Whether the block fed is done (or none is): the next decode step wants another. */
		bool WantsBlock() const { return Step < 1 || Step > 10; }

		/** Whether every sample of its range has been made and its block is done. */
		bool IsEnded() const { return CountLeft < 1 && Step > 10; }

		/**
		 * One decode step: each channel's samples into Out, a channel's at 128 times its number, and how many it made a
		 * channel (0 to 128). Out holds 128 floats a channel. Refused when the block reads past the decoder's tables.
		 */
		PSYPHERCORE_API TResult<uint32> Decode(std::span<float> Out);

	private:
		struct FChannel
		{
			/** 0 alone, 1 the first of an intensity pair, 2 its second. */
			uint8 Kind = 0;
			/** The bands its block codes. */
			uint32 Coded = 0;
			std::array<uint8, 128> Scales{};
			std::array<uint8, 128> Resolutions{};
			std::array<float, 128> Gains{};
			std::array<float, 128> Spectra{};
			std::array<uint8, 8> Intensity{};
			FHcaOverlap Overlap;
		};

		FHcaDecoder() = default;

		uint32 Bits(uint32 At, uint32 Count) const;
		std::optional<FError> ReadBlockHeader();
		std::optional<FError> DecodeSubframe(std::span<float> Out);
		/** The same of a block of plain samples. */
		void CopySubframe(std::span<float> Out);

		FHcaHeader Format;
		int32 HighGroups = 0;
		std::vector<FChannel> Channels;
		/** The block fed, with room for the bit reader's last reach past its end. */
		std::vector<uint8> Block;
		/** Where the block's next bits are. */
		uint32 Position = 0;
		uint32 Noise = 0;
		uint32 Boundary = 0;
		/** The library's own count of a block's steps: 1 its header unread, to 11 done. */
		int32 Step = 11;
		int64 SkipLeft = 0;
		int64 CountLeft = 0;
	};
}

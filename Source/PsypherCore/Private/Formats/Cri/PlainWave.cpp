#include "Formats/Cri/PlainWave.h"

#include "Formats/Cri/HcaHeader.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>

namespace Psypher::Cri
{
	namespace
	{
		constexpr std::size_t HeaderSize = 0x60;

		/** The recording with as many channels as are asked for: one goes to all, and more are laid together. */
		FWaveFile Spread(const FWaveFile& From, uint32 Channels)
		{
			FWaveFile Made{Channels, From.Rate, {}, From.Loop};
			Made.Samples.resize(From.Frames() * Channels);
			for (std::size_t Frame = 0; Frame < From.Frames(); ++Frame)
			{
				const int16* const Heard = From.Samples.data() + Frame * From.Channels;
				for (uint32 Channel = 0; Channel < Channels; ++Channel)
				{
					int32 Sum = 0, Count = 0;
					for (uint32 Each = Channel; Each < From.Channels; Each += Channels) { Sum += Heard[Each]; ++Count; }
					Made.Samples[Frame * Channels + Channel] = static_cast<int16>(Count != 0 ? Sum / Count : int32{Heard[Channel % From.Channels]});
				}
			}
			return Made;
		}

		/** The recording at a lower rate, what the rate cannot hold taken out first: a sine's curve over a window. */
		FWaveFile Slowed(const FWaveFile& From, uint32 Rate)
		{
			constexpr int64 Reach = 16;
			const double Step = static_cast<double>(From.Rate) / Rate;
			const auto Frames = static_cast<std::size_t>(static_cast<double>(From.Frames()) / Step);
			const int64 Around = static_cast<int64>(std::ceil(static_cast<double>(Reach) * Step)), Last = static_cast<int64>(From.Frames()) - 1;
			FWaveFile Made{From.Channels, Rate, {}, {}};
			Made.Samples.resize(Frames * From.Channels);
			std::vector<double> Sums(From.Channels);
			for (std::size_t Frame = 0; Frame < Frames; ++Frame)
			{
				const double At = static_cast<double>(Frame) * Step;
				const auto Middle = static_cast<int64>(At);
				std::ranges::fill(Sums, 0.0);
				double Whole = 0.0;
				for (int64 Each = Middle - Around; Each <= Middle + Around; ++Each)
				{
					const double Away = (static_cast<double>(Each) - At) / Step;
					if (static_cast<double>(Reach) <= std::abs(Away)) { continue; }
					const double Turn = std::numbers::pi * Away;
					const double Weight = (Away == 0.0 ? 1.0 : std::sin(Turn) / Turn) * (0.5 + 0.5 * std::cos(Turn / static_cast<double>(Reach)));
					Whole += Weight;
					const int16* const Heard = From.Samples.data() + std::clamp<int64>(Each, 0, Last) * From.Channels;
					for (uint32 Channel = 0; Channel < From.Channels; ++Channel) { Sums[Channel] += Weight * Heard[Channel]; }
				}
				for (uint32 Channel = 0; Channel < From.Channels; ++Channel)
				{
					Made.Samples[Frame * From.Channels + Channel] = static_cast<int16>(std::lrint(std::clamp(Sums[Channel] / Whole, -32768.0, 32767.0)));
				}
			}
			if (From.Loop)
			{
				const auto Moved = [Step](uint32 Frame) { return static_cast<uint32>(std::lround(Frame / Step)); };
				Made.Loop = {Moved(From.Loop->first), std::min(Moved(From.Loop->second), static_cast<uint32>(Frames))};
			}
			return Made;
		}

		void PutName(std::vector<uint8>& Into, std::size_t At, std::string_view Name) { std::ranges::copy(Name, Into.begin() + static_cast<std::ptrdiff_t>(At)); }
		/** Big-endian, as all of HCA's numbers. */
		void Put(std::vector<uint8>& Into, std::size_t At, uint32 Value, int32 Size)
		{
			for (int32 Byte = 0; Byte < Size; ++Byte) { Into[At + static_cast<std::size_t>(Byte)] = static_cast<uint8>(Value >> (Size - 1 - Byte) * 8); }
		}
	}

	std::vector<uint8> MakePlainWave(const FWaveFile& Recorded, uint32 Channels, uint32 Rate, bool bLoops)
	{
		FWaveFile Wave = Recorded.Channels == Channels ? Recorded : Spread(Recorded, Channels);
		if (Rate < Wave.Rate) { Wave = Slowed(Wave, Rate); }
		const auto Frames = static_cast<uint32>(Wave.Frames()), Blocks = (Frames + HcaBlockSamples - 1) / HcaBlockSamples;
		const std::size_t BlockSize = HcaPlainBlockSize(Channels);
		std::vector<uint8> Made(HeaderSize + Blocks * BlockSize);
		PutName(Made, 0x00, "HCA");
		Put(Made, 0x04, 0x200, 2);
		Put(Made, 0x06, HeaderSize, 2);
		PutName(Made, 0x08, "fmt");
		Put(Made, 0x0C, Channels, 1);
		Put(Made, 0x0D, Wave.Rate, 3);
		Put(Made, 0x10, Blocks, 4);
		Put(Made, 0x16, Blocks * HcaBlockSamples - Frames, 2);
		PutName(Made, 0x18, "pcm");
		Put(Made, 0x1C, static_cast<uint32>(BlockSize), 2);
		if (bLoops)
		{
			const auto [First, End] = Wave.Loop.value_or(std::pair{0u, Frames});
			PutName(Made, 0x20, "loop");
			Put(Made, 0x24, First / HcaBlockSamples, 4);
			Put(Made, 0x28, (End - 1) / HcaBlockSamples, 4);
			Put(Made, 0x2C, First % HcaBlockSamples, 2);
			Put(Made, 0x2E, HcaBlockSamples - 1 - (End - 1) % HcaBlockSamples, 2);
		}
		for (std::size_t Block = 0; Block < Blocks; ++Block)
		{
			uint8* To = Made.data() + HeaderSize + Block * BlockSize;
			*To++ = 0xFF;
			*To++ = 0xFF;
			const std::size_t From = Block * HcaBlockSamples * Channels, Count = std::min<std::size_t>(Wave.Samples.size() - From, std::size_t{HcaBlockSamples} * Channels);
			for (std::size_t Sample = 0; Sample < Count; ++Sample)
			{
				const auto Value = static_cast<uint16>(Wave.Samples[From + Sample]);
				*To++ = static_cast<uint8>(Value >> 8);
				*To++ = static_cast<uint8>(Value);
			}
		}
		return Made;
	}
}

#include "Formats/WaveFile.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace Psypher
{
	namespace
	{
		using namespace LittleEndian;

		constexpr uint32 Riff = 0x46464952, Wave = 0x45564157, Format = 0x20746D66, Data = 0x61746164, Sampler = 0x6C706D73;
		constexpr uint16 Whole = 1, Floating = 3, Extended = 0xFFFE;
		/** A sampler's numbers before its loops, and each loop's. */
		constexpr std::size_t SamplerSize = 36, LoopSize = 24;

		/** A sample of any width as one of 16 bits. */
		int16 SampleAt(std::span<const uint8> Bytes, std::size_t At, uint16 Kind, uint16 Bits)
		{
			if (Kind == Floating)
			{
				const float Value = std::bit_cast<float>(ReadU32(Bytes, At));
				return static_cast<int16>(std::lrint(std::clamp(std::isfinite(Value) ? Value : 0.0f, -1.0f, 1.0f) * 32767.0f));
			}
			// The upper two bytes, wherever they stand; eight bits are counted from the middle.
			return Bits == 8 ? static_cast<int16>((Bytes[At] - 128) * 256) : static_cast<int16>(ReadU16(Bytes, At + Bits / 8 - 2));
		}

		void Put(std::vector<uint8>& Into, uint32 Value, int32 Size = 4)
		{
			for (int32 Byte = 0; Byte < Size; ++Byte) { Into.push_back(static_cast<uint8>(Value >> Byte * 8)); }
		}
	}

	TResult<FWaveFile> ReadWaveFile(std::span<const uint8> File)
	{
		if (File.size() < 12 || ReadU32(File, 0) != Riff || ReadU32(File, 8) != Wave) { return MakeError("not a WAV file"); }
		FWaveFile Read;
		uint16 Kind = 0, Bits = 0;
		std::span<const uint8> Sound;
		for (std::size_t At = 12; At + 8 <= File.size();)
		{
			const uint32 Named = ReadU32(File, At);
			const std::size_t Size = std::min<std::size_t>(ReadU32(File, At + 4), File.size() - At - 8);
			const std::span<const uint8> Chunk = File.subspan(At + 8, Size);
			if (Named == Format && 16 <= Size)
			{
				Kind = ReadU16(Chunk, 0);
				Read.Channels = ReadU16(Chunk, 2);
				Read.Rate = ReadU32(Chunk, 4);
				Bits = ReadU16(Chunk, 14);
				if (Kind == Extended && 26 <= Size) { Kind = ReadU16(Chunk, 24); }
			}
			else if (Named == Data) { Sound = Chunk; }
			else if (Named == Sampler && SamplerSize + LoopSize <= Size && ReadU32(Chunk, 28) != 0)
			{
				// Its last frame plays too.
				Read.Loop = {ReadU32(Chunk, SamplerSize + 8), ReadU32(Chunk, SamplerSize + 12) + 1};
			}
			At += 8 + Size + Size % 2;
		}
		const bool bRead = Kind == Floating ? Bits == 32 : Kind == Whole && (Bits == 8 || Bits == 16 || Bits == 24 || Bits == 32);
		if (!bRead || Read.Channels == 0 || Read.Rate == 0) { return MakeError("a WAV file of a kind not read; it must not be compressed"); }
		const std::size_t Step = Bits / 8u, Count = Sound.size() / Step / Read.Channels * Read.Channels;
		if (Count == 0) { return MakeError("a WAV file without any sound"); }
		Read.Samples.resize(Count);
		for (std::size_t Index = 0; Index < Count; ++Index) { Read.Samples[Index] = SampleAt(Sound, Index * Step, Kind, Bits); }
		if (Read.Loop)
		{
			Read.Loop->second = std::min(Read.Loop->second, static_cast<uint32>(Read.Frames()));
			if (Read.Loop->second <= Read.Loop->first) { Read.Loop.reset(); }
		}
		return Read;
	}

	std::vector<uint8> WriteWaveFile(const FWaveFile& Recorded)
	{
		const uint32 SoundSize = static_cast<uint32>(Recorded.Samples.size() * 2);
		const uint32 LoopPart = Recorded.Loop ? static_cast<uint32>(8 + SamplerSize + LoopSize) : 0;
		std::vector<uint8> File;
		File.reserve(44 + SoundSize + LoopPart);
		Put(File, Riff);
		Put(File, 36 + SoundSize + LoopPart);
		Put(File, Wave);
		Put(File, Format);
		Put(File, 16);
		Put(File, Whole, 2);
		Put(File, Recorded.Channels, 2);
		Put(File, Recorded.Rate);
		Put(File, Recorded.Rate * Recorded.Channels * 2);
		Put(File, Recorded.Channels * 2, 2);
		Put(File, 16, 2);
		if (Recorded.Loop)
		{
			constexpr uint32 MiddleC = 60;
			Put(File, Sampler);
			Put(File, static_cast<uint32>(SamplerSize + LoopSize));
			for (const uint32 Number : {0u, 0u, 1000000000u / Recorded.Rate, MiddleC, 0u, 0u, 0u, 1u, 0u}) { Put(File, Number); }
			for (const uint32 Number : {0u, 0u, Recorded.Loop->first, Recorded.Loop->second - 1, 0u, 0u}) { Put(File, Number); }
		}
		Put(File, Data);
		Put(File, SoundSize);
		for (const int16 Sample : Recorded.Samples) { Put(File, static_cast<uint16>(Sample), 2); }
		return File;
	}
}

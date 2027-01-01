#include "Sound/Cri/AtomHcaCodec.h"

#include "Foundation/BigEndian.h"

#include <algorithm>
#include <cstring>

namespace Psypher::Cri
{
	namespace
	{
		constexpr uint8 Sync = 0xFF;

		/** Where the input's next sync byte may be, for a run of bytes that does not start a block: after its first. */
		uint32 Resynchronized(std::span<const uint8> Bytes)
		{
			uint32 Index = 1;
			while (Index < Bytes.size() && Bytes[Index] != Sync)
			{
				++Index;
			}
			return static_cast<uint32>(std::min<std::size_t>(Index, Bytes.size()));
		}

		/** The first Count bytes of First then Second, laid end to end in Into. */
		std::span<const uint8> Join(std::vector<uint8>& Into, std::span<const uint8> First, std::span<const uint8> Second,
			std::size_t Count)
		{
			Into.resize(Count);
			const std::size_t FromFirst = std::min(Count, First.size());
			std::copy_n(First.begin(), FromFirst, Into.begin());
			std::copy_n(Second.begin(), Count - FromFirst, Into.begin() + static_cast<std::ptrdiff_t>(FromFirst));
			return Into;
		}
	}

	void FAtomHcaCodec::Reset()
	{
		bHeaderRead = false;
		bLoopDisabled = false;
		StartSample = 0;
		LoopStartCut = 0;
		LoopLength = 0;
	}

	TResult<FAtomDecoded> FAtomHcaCodec::ReadHeader(std::span<const uint8> First, std::span<const uint8> Second)
	{
		if (First.empty())
		{
			std::swap(First, Second);
		}
		if (First.empty())
		{
			return FAtomDecoded{};
		}
		if ((First[0] & 0x7F) != 'H')
		{
			return MakeError("HCA: the sound's data does not start with its header");
		}
		std::span<const uint8> Bytes = First;
		if (First.size() >= 8 && BigEndian::ReadU16(First, 6) > First.size())
		{
			const std::size_t Size = BigEndian::ReadU16(First, 6);
			if (First.size() + Second.size() < Size)
			{
				return FAtomDecoded{};
			}
			Bytes = Join(Joined, First, Second, Size);
		}
		TResult<FHcaHeader> Header = FHcaHeader::Parse(Bytes);
		if (!Header)
		{
			return Header.Error();
		}
		if (Header->Channels > ChannelCapacity)
		{
			return MakeError("HCA: more channels than the player takes");
		}
		if (!Decoder)
		{
			TResult<FHcaDecoder> Made = FHcaDecoder::Create(*Header);
			if (!Made)
			{
				return Made.Error();
			}
			Decoder.emplace(std::move(*Made));
		}
		else if (std::optional<FError> Error = Decoder->Restart(*Header))
		{
			return *Error;
		}
		Subframe.resize(std::size_t{Header->Channels} * HcaSubframeSamples);
		bHeaderRead = true;

		// The player's range, in the library's arithmetic: the start wrapped into the loop when past its end, the
		// samples before it in its block skipped, and the samples to make to the end, or to the loop's end.
		const int64 Delay = Header->Delay;
		const int64 StartCut = Header->LoopStartDelay;
		const int64 EndCut = Header->LoopEndPadding;
		const int64 LoopFirst = int64{Header->LoopStart} * HcaBlockSamples - Delay + StartCut;
		const int64 Length = (HcaBlockSamples - StartCut - EndCut)
			+ (int64{Header->LoopEnd} - int64{Header->LoopStart}) * HcaBlockSamples;
		LoopLength = bLoopDisabled ? 0 : Length;
		LoopStartCut = static_cast<int32>(StartCut);
		int64 Start = StartSample;
		if (Length + LoopFirst <= Start && LoopLength > 0)
		{
			Start = (Start - LoopFirst) % Length + LoopFirst;
		}
		const int64 Skip = Delay + Start % HcaBlockSamples;
		const int64 Count = LoopLength < 1
			? int64{Header->Blocks} * HcaBlockSamples - Skip - int64{Header->Padding}
			: int64{Header->LoopEnd} * HcaBlockSamples + HcaBlockSamples - (EndCut + Skip);
		StartSample = 0;
		Decoder->SetRange(static_cast<uint64>(Skip), static_cast<uint64>(Count - Start / HcaBlockSamples * HcaBlockSamples));
		return FAtomDecoded{Header->HeaderSize, 0};
	}

	FAtomHcaCodec::FFed FAtomHcaCodec::Feed(std::span<const uint8> First, std::span<const uint8> Second)
	{
		if (First.empty())
		{
			std::swap(First, Second);
		}
		if (First.empty())
		{
			return {};
		}
		if (First[0] != Sync)
		{
			return {Resynchronized(First), false};
		}
		const std::size_t BlockSize = Decoder->Header().BlockSize;
		if (First.size() + Second.size() < BlockSize)
		{
			return {};
		}
		const std::span<const uint8> Block = First.size() >= BlockSize ? First.first(BlockSize)
			: Join(Joined, First, Second, BlockSize);
		if (Block[1] != Sync)
		{
			return {Resynchronized(First), false};
		}
		static_cast<void>(Decoder->Feed(Block));
		return {static_cast<uint32>(BlockSize), true};
	}

	TResult<FAtomDecoded> FAtomHcaCodec::Decode(std::span<const uint8> First, std::span<const uint8> Second,
		std::span<float* const> Out, uint32 Room)
	{
		if (Room < HcaSubframeSamples)
		{
			return FAtomDecoded{};
		}
		if (!bHeaderRead)
		{
			return ReadHeader(First, Second);
		}
		FAtomDecoded Result;
		if (Decoder->IsEnded() && LoopLength > 0)
		{
			Decoder->SetRange(static_cast<uint64>(LoopStartCut), static_cast<uint64>(LoopLength));
		}
		if (Decoder->WantsBlock())
		{
			const FFed Fed = Feed(First, Second);
			Result.Consumed = Fed.Consumed;
			if (!Fed.bFed)
			{
				return Result;
			}
		}
		const uint32 Channels = Decoder->Header().Channels;
		while (!Decoder->WantsBlock())
		{
			TResult<uint32> Made = Decoder->Decode(Subframe);
			if (!Made)
			{
				return Made.Error();
			}
			for (uint32 Channel = 0; Channel < Channels; ++Channel)
			{
				std::memcpy(Out[Channel] + Result.Made, Subframe.data() + std::size_t{Channel} * HcaSubframeSamples,
					*Made * sizeof(float));
			}
			Result.Made += *Made;
			if (Room - Result.Made < HcaSubframeSamples)
			{
				break;
			}
		}
		return Result;
	}
}

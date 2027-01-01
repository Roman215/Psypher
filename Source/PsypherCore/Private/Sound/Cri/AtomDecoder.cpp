#include "Sound/Cri/AtomDecoder.h"

#include <algorithm>

namespace Psypher::Cri
{
	namespace
	{
		/** The rounds of a server call: the library's count by the packets already handed on, four throughout for the
		 * decoding latency every one of the game's players is made with. */
		constexpr uint32 Rounds = 4;

		/** A packet's frames for a server call's worth of a sound: whole 128s, in the library's integer arithmetic. */
		uint32 PacketFrames(uint32 ServerRate, uint32 Channels, uint32 Rate)
		{
			const auto Count = static_cast<int32>(Channels);
			int32 Value = static_cast<int32>(Rate) * Count * 12 >> 1;
			Value = Value / static_cast<int32>(ServerRate) / Count / 4;
			const int32 Bytes = (Value + 0x1FF) / 0x200 * Count * 0x800;
			return static_cast<uint32>(Bytes / Count / 16);
		}
	}

	FAtomDecoder::FAtomDecoder(uint32 Channels, uint32 MostRate, uint32 Server)
		: HcaCodec(Channels)
		, ChannelCount(Channels)
		, MostFrames(PacketFrames(Server, Channels, MostRate))
		, Frames(MostFrames)
		, ServerRate(Server)
		, Storage(std::size_t{Packets} * Channels * MostFrames)
	{
		float* Next = Storage.data();
		for (FAtomSamplePacket& Packet : SamplePackets)
		{
			Packet.Packet.Channels = Channels;
			for (uint32 Channel = 0; Channel < Channels; ++Channel)
			{
				Packet.Buffers[Channel] = Next;
				Next += MostFrames;
			}
			FreePackets.Give(Packet);
		}
	}

	void FAtomDecoder::SetRate(uint32 Channels, uint32 Rate)
	{
		if (MostFrames == 0 || Channels == 0 || Rate == 0)
		{
			return;
		}
		Frames = std::min(PacketFrames(ServerRate, Channels, Rate), MostFrames);
	}

	void FAtomDecoder::Reset()
	{
		FreeHanded();
		while (FAtomSamplePacket* Packet = Partial.Take())
		{
			FreePackets.Give(*Packet);
		}
		HcaCodec.Reset();
		HandedCount = 0;
		bDataEnded = false;
		bDecodingEnded = false;
		bActive = false;
		bFailed = false;
	}

	void FAtomDecoder::SetActive(bool bNow)
	{
		if (!bNow)
		{
			bFailed = false;
			HcaCodec.Reset();
		}
		bActive = bNow;
	}

	void FAtomDecoder::FreeHanded()
	{
		while (FAtomSamplePacket* Packet = Handed.Take())
		{
			FreePackets.Give(*Packet);
		}
	}

	void FAtomDecoder::Reclaim()
	{
		for (FAtomSamplePacket& Packet : SamplePackets)
		{
			if (Packet.bWithVoice && !Packet.Packet.bQueued)
			{
				Packet.bWithVoice = false;
				FreePackets.Give(Packet);
			}
		}
	}

	bool FAtomDecoder::IsFull()
	{
		Reclaim();
		return FreePackets.IsEmpty();
	}

	void FAtomDecoder::HandOn(FAtomSamplePacket& Packet)
	{
		Packet.Packet.Frames = Packet.Capacity - Packet.Left;
		Packet.Packet.Samples = {};
		for (uint32 Channel = 0; Channel < ChannelCount; ++Channel)
		{
			Packet.Packet.Samples[Channel] = Packet.Buffers[Channel];
		}
		Handed.Give(Packet);
		++HandedCount;
	}

	void FAtomDecoder::Fill()
	{
		if (Input == nullptr || !bActive || bFailed)
		{
			return;
		}
		Reclaim();
		for (uint32 Round = 0; Round < Rounds && !bDecodingEnded; ++Round)
		{
			FAtomSamplePacket* Out = Partial.Take();
			const bool bPartial = Out != nullptr;
			if (Out == nullptr)
			{
				Out = FreePackets.Take();
				if (Out == nullptr)
				{
					return;
				}
				Out->Capacity = Frames;
				Out->Left = Frames;
			}
			FAtomDataPacket* First = Input->Ready.Take();
			FAtomDataPacket* Second = Input->Ready.Take();
			std::span<const uint8> Bytes = First != nullptr ? First->Bytes : std::span<const uint8>{};
			std::span<const uint8> Later = Second != nullptr ? Second->Bytes : std::span<const uint8>{};
			const auto FirstSize = static_cast<int64>(Bytes.size());
			const auto SecondSize = static_cast<int64>(Later.size());
			const uint32 Room = std::min(Out->Left, Frames);
			std::array<float*, AtomSpeakers> Write{};
			for (uint32 Channel = 0; Channel < ChannelCount; ++Channel)
			{
				Write[Channel] = Out->Buffers[Channel] + (Out->Capacity - Out->Left);
			}

			uint32 Consumed = 0;
			uint32 Made = 0;
			TResult<FAtomDecoded> Call = HcaCodec.Decode(Bytes, Later, Write, Room);
			while (Call && (Call->Consumed > 0 || Call->Made > 0))
			{
				if (Call->Consumed >= Bytes.size())
				{
					Later = Later.subspan(Call->Consumed - Bytes.size());
					Bytes = Later;
					Later = {};
				}
				else
				{
					Bytes = Bytes.subspan(Call->Consumed);
				}
				for (uint32 Channel = 0; Channel < ChannelCount; ++Channel)
				{
					Write[Channel] += Call->Made;
				}
				Made += Call->Made;
				Consumed += Call->Consumed;
				Call = HcaCodec.Decode(Bytes, Later, Write, Room - Made);
			}
			if (!Call)
			{
				// What this round made is dropped: the packet and the data go back as they were.
				(bPartial ? Partial : FreePackets).PutBack(*Out);
				if (Second != nullptr)
				{
					Input->Ready.PutBack(*Second);
				}
				if (First != nullptr)
				{
					Input->Ready.PutBack(*First);
				}
				bFailed = true;
				return;
			}

			const int64 IntoSecond = static_cast<int64>(Consumed) - FirstSize;
			if (First != nullptr)
			{
				First->Bytes = First->Bytes.subspan(static_cast<std::size_t>(std::min<int64>(Consumed, FirstSize)));
			}
			if (Second != nullptr && IntoSecond > 0)
			{
				Second->Bytes = Second->Bytes.subspan(static_cast<std::size_t>(IntoSecond));
			}
			Out->Left -= Made;
			bool bEnd = false;
			if (Second != nullptr && IntoSecond < SecondSize)
			{
				Input->Ready.PutBack(*Second);
			}
			if (First != nullptr)
			{
				if (static_cast<int64>(Consumed) < FirstSize)
				{
					Input->Ready.PutBack(*First);
				}
				else
				{
					bEnd = First->bEnd;
					Input->Free.Give(*First);
				}
			}
			if (Second != nullptr && SecondSize <= IntoSecond)
			{
				bEnd = bEnd || Second->bEnd;
				Input->Free.Give(*Second);
			}
			bDataEnded = bDataEnded || bEnd;

			if (Made < 1 && bDataEnded)
			{
				bDecodingEnded = true;
				Out->bEnd = true;
				HandOn(*Out);
			}
			else
			{
				Out->bEnd = false;
				if (Room - Made < HcaSubframeSamples || (Made > 0 && HandedCount > 3))
				{
					HandOn(*Out);
				}
				else
				{
					Partial.Give(*Out);
				}
			}
		}
	}
}

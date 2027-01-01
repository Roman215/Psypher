#pragma once

#include "Foundation/Types.h"
#include "Sound/Cri/AtomHcaCodec.h"
#include "Sound/Cri/AtomMixerVoice.h"
#include "Sound/Cri/AtomQueue.h"

#include <array>
#include <span>
#include <vector>

namespace Psypher::Cri
{
	/** A run of a sound's bytes handed to its decoder: what is left of it; an empty one marks the data's end. */
	struct FAtomDataPacket
	{
		std::span<const uint8> Bytes;
		bool bEnd = false;
		FAtomDataPacket* Link = nullptr;
	};

	/** A player's line of data: its two packets, those given to its decoder in turn and those free. */
	struct FAtomDataLine
	{
		std::array<FAtomDataPacket, 2> Packets;
		TAtomQueue<FAtomDataPacket> Ready;
		TAtomQueue<FAtomDataPacket> Free;

		FAtomDataLine()
		{
			for (FAtomDataPacket& Packet : Packets)
			{
				Free.Give(Packet);
			}
		}
		FAtomDataLine(const FAtomDataLine&) = delete;
		FAtomDataLine& operator=(const FAtomDataLine&) = delete;
	};

	/** One of a decoder's packets of samples: filled, handed on to its voice, played, then free again. */
	struct FAtomSamplePacket
	{
		/** What the voice plays once it is handed on. */
		FAtomPacket Packet;
		std::array<float*, AtomSpeakers> Buffers{};
		/** The frames it had room for when it was taken, and the room still left. */
		uint32 Capacity = 0;
		uint32 Left = 0;
		/** Handed on as the last of the sound. */
		bool bEnd = false;
		/** Given to a voice, which lets it go once played. */
		bool bWithVoice = false;
		FAtomSamplePacket* Link = nullptr;
	};

	/**
	 * The sound library's decoder of a player: once a server call, up to four rounds, each filling a packet of samples
	 * (one left partly filled, else a free one sized for a server call's frames at the sound's rate) from the player's
	 * data through its codec until the codec takes and makes nothing, then handing it on when less than 128 frames of
	 * room remain, or when it made something and four packets have already been handed on, else keeping it for the next
	 * round. A round that makes nothing once the data has ended hands on the last packet, marked, and decoding ends.
	 */
	class FAtomDecoder
	{
	public:
		static constexpr uint32 Packets = 4;

		/** For sounds of up to Channels channels at up to MostRate frames a second, its server called ServerRate times a
		 * second (which sizes its packets). */
		PSYPHERCORE_API FAtomDecoder(uint32 Channels, uint32 MostRate, uint32 ServerRate);
		FAtomDecoder(const FAtomDecoder&) = delete;
		FAtomDecoder& operator=(const FAtomDecoder&) = delete;

		FAtomHcaCodec& Codec() { return HcaCodec; }

		void SetInput(FAtomDataLine& Line) { Input = &Line; }

		/** Its packets' frames, for a sound of Channels channels played at Rate frames a second (at most its most). */
		PSYPHERCORE_API void SetRate(uint32 Channels, uint32 Rate);

		/** Ready for a new sound: its packets not yet played free again, its codec reset, its counts and marks cleared. */
		PSYPHERCORE_API void Reset();

		/** Stopped (its failure forgotten and its codec reset) or started. */
		PSYPHERCORE_API void SetActive(bool bActive);

		bool HasFailed() const { return bFailed; }
		bool HasEnded() const { return bDecodingEnded; }
		/** Whether no packet is free: all are filled, handed on or playing. */
		PSYPHERCORE_API bool IsFull();

		/** The server call's rounds. */
		PSYPHERCORE_API void Fill();

		/** The packet handed on first, out of the line; none when none waits. */
		FAtomSamplePacket* TakeHanded() { return Handed.Take(); }
		/** A packet that holds no frames, free again without being played. */
		void Free(FAtomSamplePacket& Packet) { FreePackets.Give(Packet); }
		/** Every packet handed on and not yet taken, free again. */
		PSYPHERCORE_API void FreeHanded();

	private:
		/** The packets their voices have let go of, free again. */
		void Reclaim();
		void HandOn(FAtomSamplePacket& Packet);

		FAtomDataLine* Input = nullptr;
		FAtomHcaCodec HcaCodec;
		uint32 ChannelCount = 0;
		uint32 MostFrames = 0;
		uint32 Frames = 0;
		uint32 ServerRate = 0;
		std::vector<float> Storage;
		std::array<FAtomSamplePacket, Packets> SamplePackets;
		TAtomQueue<FAtomSamplePacket> FreePackets;
		TAtomQueue<FAtomSamplePacket> Handed;
		TAtomQueue<FAtomSamplePacket> Partial;
		/** The packets handed on since it was reset. */
		uint32 HandedCount = 0;
		bool bDataEnded = false;
		bool bDecodingEnded = false;
		bool bActive = false;
		bool bFailed = false;
	};
}

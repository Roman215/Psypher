#pragma once

#include "Foundation/Types.h"
#include "Sound/Cri/AtomReverb.h"
#include "Sound/Cri/AtomRouting.h"

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <vector>

namespace Psypher::Cri
{
	class FAtomMixerVoice;

	/** The most buses a rack numbers. */
	inline constexpr uint32 AtomMostBuses = 72;

	/** The most effects a bus runs in turn. */
	inline constexpr uint32 AtomBusEffects = 8;

	/**
	 * A bus of CRI's mixer: what the chunk's voices and buses send it, run through its effects in turn, then mixed by its
	 * own routing into the buses it sends to.
	 */
	struct FAtomBus
	{
		FAtomBusBuffer Buffer;
		FAtomRouting Routing = FAtomRouting::Made();
		/** The only effect the game's configuration puts on a bus is the reverb. */
		std::array<std::optional<FAtomReverb>, AtomBusEffects> Effects;
		std::array<bool, AtomBusEffects> Bypassed{};
		/** The longest chain of sends below it, as measured; the library raises it while the bus sends anywhere. */
		uint8 Depth = 0;
		bool bMeasuring = false;
	};

	/**
	 * CRI's mixer's rack: its buses (the first the master, whose own speakers are the output), the voices mixed into
	 * them, and a chunk's mix: the buses emptied, every voice rendered and mixed in turn, the buses processed deepest
	 * first (in the order the console's C library sorts them into), the master's speakers given out.
	 */
	class FAtomRack
	{
	public:
		/** BusCount buses (at most 72) mixing to OutputChannels speakers at Rate, the master sending to itself whole. */
		PSYPHERCORE_API FAtomRack(uint32 OutputChannels, uint32 Rate, uint32 BusCount);
		PSYPHERCORE_API ~FAtomRack();
		FAtomRack(const FAtomRack&) = delete;
		FAtomRack& operator=(const FAtomRack&) = delete;

		uint32 OutputChannels() const { return Speakers; }
		uint32 Rate() const { return FrameRate; }
		uint32 BusCount() const { return static_cast<uint32>(Buses.size()); }
		FAtomBus& Bus(uint32 Number) { return Buses[Number]; }

		/** A reverb for Channels channels as the bus's effect in Slot. */
		PSYPHERCORE_API FAtomReverb& AttachReverb(uint32 Number, uint32 Slot, uint32 Channels, bool bBypassed);

		/** The buses' order measured again from their sends, as the library does after it sets them. */
		PSYPHERCORE_API void UpdateOrder();

		/** The voice put last among the rack's voices (taken out of any rack's first). */
		PSYPHERCORE_API void Join(FAtomMixerVoice& Voice);
		PSYPHERCORE_API void Leave(FAtomMixerVoice& Voice);

		/**
		 * A chunk of Frames frames (at most 256) mixed; the master's frames written to Output (a buffer a speaker) and
		 * their count returned.
		 */
		PSYPHERCORE_API uint32 Mix(uint32 Frames, std::span<float* const> Output);

		/**
		 * The output's step: Frames frames mixed in chunks of up to 256 rounded up to 32 (the last the rest), each chunk
		 * whole (silence after the master's frames) given to Take with its frames and its speakers' buffers.
		 */
		template <typename FTake>
		void Step(uint32 Frames, FTake&& Take)
		{
			uint32 Done = 0;
			while (Done < Frames)
			{
				uint32 Chunk = (Frames + 31 - Done) & ~31u;
				Chunk = Chunk > 255 ? 256 : Chunk;
				const uint32 Made = Mix(Chunk, std::span<float* const>(OutputPointers.data(), Speakers));
				for (uint32 Speaker = 0; Speaker < Speakers && Made < Chunk; ++Speaker)
				{
					std::fill(OutputPointers[Speaker] + Made, OutputPointers[Speaker] + Chunk, 0.0f);
				}
				Take(Chunk, std::span<float* const>(OutputPointers.data(), Speakers));
				Done += Chunk;
			}
		}

	private:
		uint32 Measure(uint32 Number);
		void MixVoices(uint32 Frames);
		void Process(FAtomBus& Bus, uint32 Frames);

		uint32 Speakers = 0;
		uint32 FrameRate = 0;
		std::vector<FAtomBus> Buses;
		/** The bus numbers in processing order, then -1 for the rest of the library's 72 places. */
		std::array<int32, AtomMostBuses> Order{};
		std::array<std::array<float, AtomChunkFrames>, AtomSpeakers> Work{};
		std::array<float*, AtomSpeakers> WorkPointers{};
		std::array<const float*, AtomSpeakers> WorkInputs{};
		std::array<std::array<float, AtomChunkFrames>, AtomSpeakers> OutputBuffers{};
		std::array<float*, AtomSpeakers> OutputPointers{};
		std::vector<FAtomBusBuffer*> BusBuffers;

		FAtomMixerVoice* FirstVoice = nullptr;
		FAtomMixerVoice* LastVoice = nullptr;
	};
}

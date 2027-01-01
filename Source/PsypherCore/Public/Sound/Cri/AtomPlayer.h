#pragma once

#include "Foundation/Types.h"
#include "Sound/Cri/AtomDecoder.h"
#include "Sound/Cri/AtomVoice.h"

#include <memory>
#include <span>

namespace Psypher::Cri
{
	class FAtomRack;

	/** Where a player is, as the game's code reads it. */
	enum class EAtomPlayerStatus : uint8
	{
		Stopped,
		Preparing,
		Playing,
		/** Its sound played to its end. */
		Ended,
		Failed,
	};

	/**
	 * The sound library's player of its lower level (each of the game's voices is one): an HCA wave in memory decoded by
	 * its decoder and played by its voice. Prepared, it reads the wave's header, readies its decoder and voice for it,
	 * and fills its decoder's packets, paused until it is resumed; it then plays until its sound ends or it is stopped.
	 * Its data reaches its decoder a run at a time, the next run queued while the decoder works through the last: the
	 * whole wave, or up to the loop's end and then the loop again for as many times as it loops (for ever unless
	 * limited), then a mark of the data's end. The game's players take sounds of one or two channels.
	 */
	class FAtomPlayer
	{
	public:
		/** For sounds of up to Channels channels (one or two) at up to MostRate frames a second, mixed into Rack, the
		 * library's server called ServerRate times a second. */
		PSYPHERCORE_API FAtomPlayer(FAtomRack& Rack, uint32 Channels, uint32 MostRate, uint32 ServerRate);
		FAtomPlayer(const FAtomPlayer&) = delete;
		FAtomPlayer& operator=(const FAtomPlayer&) = delete;

		FAtomVoice& Voice() { return SoundVoice; }
		FAtomDecoder& Decoder() { return SoundDecoder; }

		/** The wave to play next. Owner, when given, keeps its bytes until the player is given others (a sound stopping
		 * still reads them); without one they must outlive its playing. */
		PSYPHERCORE_API void SetData(std::span<const uint8> Bytes, std::shared_ptr<const void> Owner = nullptr);
		/** The next sound started Milliseconds into it. */
		void SetStartTime(uint32 Milliseconds) { StartTime = Milliseconds; }
		/** How many times the next sound loops: -1 as the wave does (for ever), -2 not at all (played to its end). */
		PSYPHERCORE_API void LimitLoops(int32 Count);
		PSYPHERCORE_API void SetFrequencyRatio(float Ratio);
		PSYPHERCORE_API void SetVolume(float Volume);
		/** A channel's levels at the speakers (see FAtomVoice::SetLevels), the player's own panning forgotten. */
		PSYPHERCORE_API void SetLevels(uint32 Channel, std::span<const float> Levels);
		/** Its voice's parameters back to their own, its sound panned by its channels, no start time, the wave's loops. */
		PSYPHERCORE_API void ResetParameters();

		/** Readied to play the wave set, paused. */
		PSYPHERCORE_API void Prepare();
		void SetPaused(bool bPause) { bPaused = bPause; }
		bool IsPaused() const { return bPaused; }
		PSYPHERCORE_API void Stop();

		PSYPHERCORE_API EAtomPlayerStatus Status() const;

		/** Its step in the library's server; the server's later steps leave it be once it plays. */
		PSYPHERCORE_API void Serve(bool bLater);

	private:
		enum class EState : uint8
		{
			Idle,
			ReadHeader,
			TrimData,
			AwaitData,
			FillPackets,
			AwaitResume,
			Playing,
			Finishing,
			Ended,
			Failed,
		};

		/** The wave's format, as its header gives it. */
		struct FFormat
		{
			uint32 Channels = 0;
			uint32 Rate = 0;
			int64 Samples = 0;
			int32 HeaderSize = 0;
			int32 BlockSize = 0;
			/** -1 for a wave that loops for ever, else the runs of its loop still to give (none for one without). */
			int32 Loops = 0;
			int32 LoopStartByte = 0;
			int32 LoopEndByte = 0;
			int64 LoopStartSample = 0;
			int64 LoopEndSample = 0;
			float Volume = 1.0f;
		};

		void Handle(EState State);
		void ReadHeader();
		void TrimData();
		void AwaitData();
		void FillPackets();
		void AwaitResume();
		void Play();
		void Finish();
		void Fail();
		/** Whether its format was read from the data's first run (it then stays in the line for the decoder). */
		bool ReadFormat();
		/** The next run of data, when one is set, given to the decoder. */
		void Supply();
		/** The run after the last, once the last has been taken: the loop again, the run a start time asks for, or the
		 * data's end. */
		void SupplyNext();
		/** A stop asked for carried out, once its voice has stopped. */
		void CheckStop();
		void ReleasePackets();

		FAtomRack& Rack;
		uint32 ChannelCapacity = 0;
		uint32 MostRate = 0;
		FAtomDataLine Line;
		FAtomDecoder SoundDecoder;
		FAtomVoice SoundVoice;
		EState State = EState::Idle;

		std::span<const uint8> Data;
		std::shared_ptr<const void> DataOwner;
		/** The run last given to the decoder, and the next to give it. */
		bool bGiving = false;
		bool bNextSet = false;
		int32 NextOffset = 0;
		int32 NextSize = 0;
		bool bLooping = false;
		bool bSeeking = false;
		bool bEndGiven = false;
		FFormat Format;

		bool bDefaultLevels = true;
		bool bPaused = false;
		bool bStopRequested = false;
		float FrequencyRatio = 1.0f;
		uint32 StartTime = 0;
		int64 StartSample = 0;
		int32 LoopLimit = -1;
	};
}

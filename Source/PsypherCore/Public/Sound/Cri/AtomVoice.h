#pragma once

#include "Foundation/Types.h"
#include "Sound/Cri/AtomDecoder.h"
#include "Sound/Cri/AtomMixerVoice.h"

#include <array>
#include <span>

namespace Psypher::Cri
{
	class FAtomRack;

	/** Where a voice is, as its player reads it. */
	enum class EAtomVoiceStatus : uint8
	{
		Stopped,
		/** Asked to play, its first packet not yet come. */
		Waiting,
		Playing,
		/** Its sound played to its end. */
		Ended,
		Failed,
	};

	/**
	 * The sound library's voice of a player: its mixer voice and what the player sets of it, every change applied to the
	 * mixer voice at the next server call: its rows (each of the sound's channels a gain, then a level a speaker), its
	 * volume and gain (by which every row is scaled), its rate and frequency ratio, its pause. Asked to play, it waits
	 * for its first packet, then starts its mixer voice, and at every server call gives it the packets its decoder has
	 * handed on; asked to stop, it releases its mixer voice and is stopped once that has finished.
	 */
	class FAtomVoice
	{
	public:
		static constexpr uint32 Speakers = AtomSpeakers;
		/** A channel's row: its gain, then its level at each speaker. */
		using FRow = std::array<float, Speakers + 1>;

		/** A voice for sounds of up to Channels channels at up to MostRate frames a second. */
		PSYPHERCORE_API FAtomVoice(uint32 Channels, uint32 MostRate);
		FAtomVoice(const FAtomVoice&) = delete;
		FAtomVoice& operator=(const FAtomVoice&) = delete;

		FAtomMixerVoice& Mixer() { return MixerVoice; }

		/** Its gain and frequency ratio whole, each row a whole gain at no speaker. */
		PSYPHERCORE_API void ResetParameters();

		/** Joined to Rack for a sound of Channels channels whose packets Decoder hands on. */
		PSYPHERCORE_API void Attach(FAtomRack& Rack, uint32 Channels, FAtomDecoder& Decoder);

		void RequestPlay() { bPlayRequested = true; }
		PSYPHERCORE_API void RequestStop();
		PSYPHERCORE_API void SetPaused(bool bPause);
		bool IsPaused() const { return bPaused; }
		PSYPHERCORE_API EAtomVoiceStatus Status() const;

		/** The sound's own rate, before the frequency ratio. */
		PSYPHERCORE_API void SetRate(uint32 Rate);
		/** The sound's own volume, which scales every row with the gain (taken with the next change of the rows). */
		void SetVolume(float Value) { Volume = Value; }
		PSYPHERCORE_API void SetGain(float Value);
		PSYPHERCORE_API void SetFrequencyRatio(float Ratio);

		/** A channel panned from -1 (all left) to 1 (all right) between the front speakers. */
		PSYPHERCORE_API void SetPan(uint32 Channel, float Pan);
		/** Every row at no speaker, each keeping its gain. */
		PSYPHERCORE_API void ClearLevels();
		PSYPHERCORE_API void SetLevel(uint32 Channel, uint32 Speaker, float Level);
		/** A channel's levels: four for the front and back pairs, else a level a speaker from the first. */
		PSYPHERCORE_API void SetLevels(uint32 Channel, std::span<const float> Levels);

		/** Its turn in the library's server, before the output is mixed. */
		PSYPHERCORE_API void Serve();

	private:
		enum class EState : uint8
		{
			Stopped,
			Ended,
			Failed,
			Waiting,
			Playing,
			Stopping,
		};

		static constexpr uint8 RowsChanged = 1;
		static constexpr uint8 RateChanged = 2;
		static constexpr uint8 PauseChanged = 4;

		void Step();
		void Apply();
		void Give(FAtomSamplePacket& Packet);

		FAtomMixerVoice MixerVoice;
		FAtomDecoder* Source = nullptr;
		EState State = EState::Stopped;
		bool bPlayRequested = false;
		uint32 RowCount = 0;
		uint32 Channels = 0;
		uint32 Rate = 0;
		float Volume = 1.0f;
		uint8 Changed = 0;
		/** As set, and as last applied to the mixer voice. */
		bool bPaused = false;
		float Ratio = 1.0f;
		float Gain = 1.0f;
		std::array<FRow, Speakers> Rows{};
		bool bAppliedPause = false;
		float AppliedRatio = 0.0f;
		float AppliedGain = 0.0f;
		std::array<FRow, Speakers> AppliedRows{};
	};
}

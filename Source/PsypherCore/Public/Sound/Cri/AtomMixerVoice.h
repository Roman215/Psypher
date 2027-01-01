#pragma once

#include "Foundation/Types.h"
#include "Sound/Cri/AtomEnvelope.h"
#include "Sound/Cri/AtomResampler.h"
#include "Sound/Cri/AtomRouting.h"

#include <array>
#include <span>

namespace Psypher::Cri
{
	class FAtomRack;

	/**
	 * Decoded samples handed to a voice to play, owned by whoever decoded them: a buffer a channel. The voice plays it
	 * from its front and lets it go (no longer queued) once it has played its last frame.
	 */
	struct FAtomPacket
	{
		std::array<const float*, AtomSpeakers> Samples{};
		uint32 Channels = 0;
		/** The frames not yet played. */
		uint32 Frames = 0;
		bool bQueued = false;
		FAtomPacket* Next = nullptr;

		/** Up to Count frames played from its front. */
		PSYPHERCORE_API void Consume(uint32 Count);
	};

	/** What a voice's numbered parameters belong to, by the library's numbers. */
	enum class EAtomVoiceModule : uint32
	{
		Envelope = 14,
		/** Its one parameter (0): the silence before the voice's first frame, in milliseconds. */
		StartDelay = 15,
	};

	/**
	 * CRI's mixer's voice: after a start delay of silence, the frames of the packets it is given in turn, brought to the
	 * mixer's rate by its resampler, its gain its envelope's level (or whole, or nothing once released), mixed by its
	 * routing into a rack's buses. Released or paused, its gain falls to nothing across the next chunk; a pause then
	 * holds its place. Its filters and insert effect are the library's too, set only by parameters the game's data never
	 * gives, and are not carried.
	 */
	class FAtomMixerVoice
	{
	public:
		/** A voice of up to Channels channels (at most eight) playing at up to MostRate frames a second. */
		PSYPHERCORE_API FAtomMixerVoice(uint32 Channels, uint32 MostRate);
		PSYPHERCORE_API ~FAtomMixerVoice();
		FAtomMixerVoice(const FAtomMixerVoice&) = delete;
		FAtomMixerVoice& operator=(const FAtomMixerVoice&) = delete;

		/**
		 * Readied to play Channels channels in Rack (its packets let go, its place, resampler and envelope's rate those of
		 * a new sound) and joined to the rack's voices, last. It stays among them, silent, until started.
		 */
		PSYPHERCORE_API void Attach(FAtomRack& Rack, uint32 Channels);

		/** Taken out of its rack's voices. */
		PSYPHERCORE_API void Detach();

		/** Playing from its first frame (its start delay first), its routing's targets taken at once. */
		PSYPHERCORE_API void Start();

		/** Released: to silence over its envelope's release, or the next chunk; at once when paused. */
		PSYPHERCORE_API void Stop();

		/** Paused after the next chunk (which falls silent), or resumed. */
		PSYPHERCORE_API void SetPaused(bool bPaused);

		/** No more packets will come: it finishes when they run out. */
		PSYPHERCORE_API void EndData();

		/** The library's step of a voice each server call, before mixing: a released voice whose sound is over stops. */
		PSYPHERCORE_API void Update();

		/** Another packet to play after those it holds. */
		PSYPHERCORE_API void Queue(FAtomPacket& Packet);

		/** The rate its frames come at (its resampler's step to the mixer's rate). */
		PSYPHERCORE_API void SetRate(uint32 Rate);

		/** Its matrix's first Rows rows: each row a channel, Columns speakers of it. */
		PSYPHERCORE_API void SetMatrix(int32 Rows, int32 Columns, std::span<const float* const> RowValues);

		PSYPHERCORE_API void EnableModule(EAtomVoiceModule Module, bool bEnabled);
		PSYPHERCORE_API void SetModuleParameter(EAtomVoiceModule Module, uint32 Index, float Value);

		/** The envelope's times zero, its sustain whole and itself off; no start delay. */
		PSYPHERCORE_API void ResetParameters();

		PSYPHERCORE_API void SetSend(int8 Bus, float Level, uint8 Kind);

		/** Every send let go of but one: to the master, whole. */
		PSYPHERCORE_API void ResetSends();

		bool IsPlaying() const { return (Flags & Playing) != 0; }
		/** The input frames it has played since it started. */
		uint32 Position() const { return Played; }
		uint32 Rate() const { return InputRate; }
		uint32 Channels() const { return ChannelCount; }
		uint32 State() const { return Flags; }
		const FAtomEnvelope& Envelope() const { return Shape; }
		FAtomRouting& Routing() { return Mix; }

		/** Up to Frames frames rendered into Work (a buffer a channel) for the chunk; the frames made. */
		PSYPHERCORE_API uint32 Render(uint32 Frames, std::span<float* const> Work);

	private:
		friend class FAtomRack;

		static constexpr uint32 Playing = 0x1;
		static constexpr uint32 Released = 0x2;
		static constexpr uint32 Paused = 0x4;
		static constexpr uint32 PauseRequested = 0x8;
		static constexpr uint32 DataEnded = 0x10;
		/** Attached but not yet started: kept among the rack's voices though silent. */
		static constexpr uint32 Waiting = 0x40;
		static constexpr uint32 EnvelopeOn = 0x400;

		void ReleasePackets();

		uint32 ChannelCount = 0;
		uint32 OutputChannels = 0;
		uint32 InputRate = 0;
		uint32 MixerRate = 0;
		uint32 Played = 0;
		uint32 Flags = 0;
		uint32 DelayPlayed = 0;
		float StartDelay = 0.0f;
		FAtomPacket* Head = nullptr;
		FAtomPacket* Tail = nullptr;
		FAtomResampler Resampler;
		FAtomEnvelope Shape;
		FAtomRouting Mix;

		FAtomRack* Rack = nullptr;
		FAtomMixerVoice* Previous = nullptr;
		FAtomMixerVoice* Next = nullptr;
	};
}

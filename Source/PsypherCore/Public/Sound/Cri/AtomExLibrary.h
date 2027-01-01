#pragma once

#include "Formats/Cri/AtomRandom.h"
#include "Formats/Cri/CueSheet.h"
#include "Formats/Cri/SoundConfiguration.h"
#include "Foundation/Types.h"
#include "Sound/Cri/AtomCueCommands.h"
#include "Sound/Cri/AtomExCueSheet.h"
#include "Sound/Cri/AtomExDspSetting.h"
#include "Sound/Cri/AtomExParameters.h"
#include "Sound/Cri/AtomExPlayer.h"
#include "Sound/Cri/AtomExVoice.h"
#include "Sound/Cri/AtomServer.h"
#include "Sound/Cri/AtomVoicePool.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace Psypher::Cri
{
	/** A count of the library's voices: those in use, and how many there are. */
	struct FAtomVoiceCount
	{
		uint32 Used = 0;
		uint32 Voices = 0;
	};

	/**
	 * CRI's sound library as the game starts it, above its lower level: the game's players, the playbacks they start and
	 * the sounds those play on the voices of its pools (for the effects 32 of one channel and 23 of two, up to 96 kHz;
	 * for the streamed music and scenes' voices 4 of two channels, for the characters' voices 1 of one, up to 48 kHz),
	 * mixed into a rack. A streamed wave plays as a wave in memory does, read from its sheet's stream archive well ahead of
	 * its sound (FAtomExStreamWave). A sound finding no voice free in its player's pools takes the voice of the lowest priority there, of
	 * those the oldest, when its own priority is at least that one's. A new sound is set up once its voice's player has
	 * stopped (a taken voice's still stopping), and given its parameters and resumed once the player has prepared. A start applies the cue's sequence's commands and chooses its tracks: all of them, one by chance by their
	 * weights, one by chance but never the last chosen, or, for a combo, the one after the last while starts follow each
	 * other quickly enough. A server call, once a frame, first serves the playbacks: each counts the milliseconds since
	 * its last serving (from the call before its first) and reads its tracks' events while their time allows, a wait
	 * setting a track back by its length, a play giving a synth's sound a voice (the synth's commands applied), a loop's
	 * end returning to its mark until its count is spent, an end stopping the track's sounds; a playback whose tracks are
	 * read and whose sounds are gone ends. Then the sounds: the new set up and resumed, those stopping asked to stop,
	 * those whose players have ended or stopped, or whose voices were taken, letting go. It then runs the lower level,
	 * the upper level taking its turn again after the players' second step, where the playbacks that ended are let go. A
	 * sound's end is so seen by its playback a call after its voice is let go, and its status says so a call later. A
	 * voice limit group at its limit gives a new sound the voice of its oldest sound of the lowest priority, when the new
	 * sound's priority is at least that one's (above it, by the new sound's voice control).
	 *
	 * A sequence's or track's AISACs are graphs of its time: each serving sets the sequence's time control to its time
	 * before the serving (the servings' milliseconds summed, less the loops its first track returned through) and each
	 * track's to the sequence's time plus the serving's milliseconds less its own loops; every sound whose sources'
	 * controls so changed merges its sources again, the graphs driving its volume or pan, and gives its player what they
	 * drove and its sends.
	 *
	 * Between the playbacks and the sounds, each player's fader takes its step: the volume it gives the playbacks it
	 * fades, the playback it holds released once its fade in has begun, the playback it faded out stopped once the fade
	 * and its end delay have passed. A paused playback's clock does not run; its sounds are paused.
	 *
	 * A cue's limit counts its playbacks from their start until they are let go; a start finding its limit reached
	 * stops the oldest at once and takes its place. A start time seeks: each track's first reading begins that far in,
	 * holding its plays until it reaches a wait it does not pass, or its end, where they play from how far past them it
	 * is; a wait it passes drops the plays held.
	 *
	 * What this port carries of the upper level plays the cues whose tracks play synths of one wave, in memory or
	 * streamed; a cue that needs more of the sequencer does not start, nor one whose tracks loop or end started with a
	 * start time.
	 */
	class FAtomExLibrary
	{
	public:
		/** The configuration's virtual voices: the most playbacks and sounds at once. */
		static constexpr uint32 MostPlaybacks = 96;
		static constexpr uint32 MostTracks = 16;
		/** The library's clock at its server calls, one a frame of the console's 59.94 a second: the n-th at
		 * n x 1,001,000 / 60 microseconds. */
		static constexpr uint64 FrameMicroseconds = 1001000;
		static constexpr uint64 FramesASecond = 60;
		/** The game's voice pools by the identifiers its players name: the effects', the music's and the scenes' voices'
		 * (streamed, of two channels), the characters' voices' (streamed, of one). */
		static constexpr uint32 EffectPool = 0x1234;
		static constexpr uint32 StereoStreamPool = 0x5678;
		static constexpr uint32 MonoStreamPool = 0x9ABC;

		/** Mixing into Rack, the configuration's DSP setting of that name attached to it (its buses, by which sends
		 * are named). */
		PSYPHERCORE_API FAtomExLibrary(FAtomRack& Rack, const FSoundConfiguration& Configuration,
			std::string_view DspSetting);
		FAtomExLibrary(const FAtomExLibrary&) = delete;
		FAtomExLibrary& operator=(const FAtomExLibrary&) = delete;

		/** A player, its generators seeded from the library's in the order players are made. */
		PSYPHERCORE_API FAtomExPlayer& CreatePlayer();

		PSYPHERCORE_API EAtomExPlaybackStatus Status(uint32 Playback) const;

		/** The voices of the pools a player naming Identifier draws from, and of them those its sounds own. */
		PSYPHERCORE_API FAtomVoiceCount VoiceCount(uint32 Identifier) const;
		/** The virtual voices: in use, the larger of the playbacks' and the sounds' counts; there are as many as the
		 * configuration allows of either. */
		PSYPHERCORE_API FAtomVoiceCount VirtualVoices() const;

		/** A playback paused or resumed by itself, as its player's pause would (a resume leaves its fader's hold). */
		PSYPHERCORE_API void PausePlayback(uint32 Playback, bool bPause);

		/** The attached DSP setting's snapshot of that name (empty for the setting's own buses) applied at the next
		 * server call, as the game applies a stage's. */
		PSYPHERCORE_API void ApplySnapshot(std::string_view Name);

		/** A category's volume (by its id), as the game sets each from its options every frame: when it changes, the
		 * sounds of that category merge their sources again at the next server call and give their players their
		 * volume and sends. */
		PSYPHERCORE_API void SetCategoryVolume(uint32 Category, float Volume);

		/** The output's matrix (each of the master's speakers' share in each of the output's, row by row), which the
		 * master moves to across the next chunk mixed. */
		PSYPHERCORE_API void SetOutputMatrix(std::span<const float, AtomSpeakers * AtomSpeakers> Matrix);

		/** A server call: Frames frames of output mixed and given to Take in chunks (see FAtomRack::Step). */
		template <typename FTake>
		void Run(uint32 Frames, FTake&& Take)
		{
			++Calls;
			const uint64 Now = Calls * FrameMicroseconds / FramesASecond;
			if (Dsp)
			{
				Dsp->Serve();
			}
			ReadStreams();
			ServePlaybacks(Now);
			StepFaders(Now);
			ServeSounds();
			Server.Run(Frames, std::forward<FTake>(Take), [this]
				{
					SetUpWaitingSounds();
					FinishPlaybacks();
				});
		}

	private:
		friend class FAtomExPlayer;

		/** A loop a track's events mark: its number, the returns left, and where its mark is read from. */
		struct FLoop
		{
			uint16 Number = 0;
			int32 Count = 0;
			std::size_t Mark = 0;
		};

		struct FTrackPlay
		{
			const FCueTrack* Track = nullptr;
			FAtomExParameters Parameters;
			/** Where its events are read from, and the milliseconds left before the next (read while not negative). */
			std::size_t Position = 0;
			int32 Remaining = 0;
			bool bRead = false;
			std::vector<FLoop> Loops;
			/** The row of its AISAC its time drives; this serving's milliseconds less the loops it returned through;
			 * whether its time control changed in this serving. */
			std::optional<uint16> TimeAisac;
			int32 Elapsed = 0;
			bool bTimeChanged = false;
			/** Its first reading under a start time, and the synths of the plays it holds meanwhile. */
			bool bSeeking = false;
			std::vector<uint16> Held;
		};

		struct FPlayback
		{
			uint32 Id = 0;
			FAtomExPlayer* Player = nullptr;
			FAtomExCueSheet* Sheet = nullptr;
			const FCueSequence* Sequence = nullptr;
			FAtomExParameters Own;
			FAtomExParameters SequenceParameters;
			std::optional<uint32> Category;
			std::array<FTrackPlay, MostTracks> Tracks{};
			uint32 TrackCount = 0;
			bool bServed = false;
			/** Stopped by its player: its clock no longer runs. */
			bool bStopped = false;
			bool bEnded = false;
			/** Why it is paused (PauseBy): while it is, its clock does not run and its sounds are paused. */
			uint32 Paused = 0;
			/** Started under its player's fader, whose fade stops it. */
			bool bFaded = false;
			/** Given its player's parameters again, or its fader's volume, since the sounds were last served. */
			bool bUpdated = false;
			bool bFaderChanged = false;
			/** Its sounds; of them, those refused a voice in this serving, let go at the voices' pass. */
			uint32 Sounds = 0;
			uint32 Refused = 0;
			/** Its clock: the library's time it was last served at, and the part of a millisecond carried. */
			uint64 Last = 0;
			double Fraction = 0.0;
			/** The voice control a synth's command gave the sounds made after it in this serving. */
			uint8 VoiceControl = 0;
			/** The sequence's time, its time AISAC's row, and whether its time control changed in this serving. */
			int32 Time = 0;
			std::optional<uint16> TimeAisac;
			bool bTimeChanged = false;
		};

		struct FSound
		{
			FAtomExVoice Voice;
			FAtomVoicePool* Pool = nullptr;
			uint32 Playback = 0;
			/** The track of its playback that played it, and its synth's own parameters. */
			uint32 Track = 0;
			FAtomExParameters Synth;
			/** Its voice limit group (by the configuration's order) or -1, and its place in the order sounds were made. */
			int32 Group = -1;
			uint32 Serial = 0;
			int32 Priority = 0;
			/** Waiting for its voice's player to stop (a voice taken from another sound), then prepared on it until the
			 * player waits to be resumed, when its first update gives it all its parameters; then playing. */
			enum class EStage : uint8
			{
				AwaitVoice,
				Preparing,
				Playing,
			};
			EStage Stage = EStage::AwaitVoice;
			/** Asked to stop by its track's end. */
			bool bStopping = false;
			/** Its voice taken by a newer sound of its group. */
			bool bLost = false;
		};

		/** Why a playback is paused: its player's pause, or its fader's hold until the fade in begins. */
		enum EPauseBy : uint32
		{
			PausedByPlayer = 0x1,
			PausedByAll = 0xFFFF,
			HeldByFader = 0x10000,
		};

		uint32 Start(FAtomExPlayer& Player);
		void Stop(FAtomExPlayer& Player);
		void Update(const FAtomExPlayer& Player);
		void Pause(FAtomExPlayer& Player, bool bPause);
		void SetPaused(FPlayback& Playback, uint32 By, bool bPause);
		/** A playback stopped: its tracks' items and reading, its clock, and its sounds asked to stop. */
		void StopPlayback(FPlayback& Playback);
		/** A playback's reading stopped (its pending waits and loops dropped), its sounds left to play. */
		void EndReading(FPlayback& Playback);
		/** The players' statuses after the playbacks that ended are let go. */
		void SettlePlayers();
		/** Whether this port carries everything a start of the cue would need. */
		bool CueCarried(const FAtomExCueSheet& Loaded, const FCueSequence& Sequence) const;
		/** The tracks a start of the sequence at Index plays, chosen by its kind with Random; a combo's last start then. */
		std::vector<uint16> ChooseTracks(FAtomExCueSheet& Sheet, uint16 Index, const std::optional<FAtomCueCombo>& Combo,
			uint64 LastStart, FAtomRandom& Random) const;
		/** Each streamed wave that plays and is not whole yet read a piece on. */
		void ReadStreams();
		void ServePlaybacks(uint64 Now);
		void ReadEvents(FPlayback& Playback, uint32 TrackIndex);
		/** The plays a track's seek held, each from Milliseconds into its wave. */
		void PlayHeld(FPlayback& Playback, uint32 TrackIndex, int32 Milliseconds);
		/** A synth's sound, from StartTime milliseconds into its wave. */
		void PlaySynth(FPlayback& Playback, uint32 TrackIndex, uint16 SynthIndex, int32 StartTime);
		/** A sound's parameters: its sources (the sequence, the track, the synth, the playback's own, the category)
		 * merged in turn, each source's AISACs applied right after it; what the AISACs drove added to Given. */
		FAtomExParameters MergeSources(const FPlayback& Playback, uint32 TrackIndex, const FAtomExParameters& Synth,
			uint8& Given) const;
		/** The sounds the track played that still hold voices asked to stop. */
		void StopTrack(const FPlayback& Playback, uint32 TrackIndex);
		/** Of the sounds holding voices that Takes allows, the one a new sound (numbered Serial, of Priority and voice
		 * control) takes the place of: the lowest priority, of those the oldest, when the new one's priority is at least
		 * its (above it, by voice control 1). */
		template <typename FTakes>
		FSound* SoundToReplace(FTakes&& Takes, uint32 Serial, int32 Priority, uint8 VoiceControl);
		int32 GroupOf(const FSynth& Synth) const;
		void ServeSounds();
		/** A new sound's stages taken as far as its player allows (EStage), or the sound let go when its player ended or
		 * failed meanwhile; whether Index's was let go. */
		bool AdvanceStage(std::size_t Index);
		/** The voices' second pass, after the players' second step: only the sounds not yet playing. */
		void SetUpWaitingSounds();
		/** A sound let go: its voice no longer its, its playback's count of sounds lowered. */
		void LetGo(std::size_t Index);
		void FinishPlaybacks();
		EAtomExPlaybackStatus StatusOf(const FPlayback& Playback) const;
		FPlayback* FindPlayback(uint32 Id);
		const FPlayback* FindPlayback(uint32 Id) const;

		/** The faders (AtomExFading.cpp): a player's attached, a start's fade in, a stop's fade out, a server call's
		 * step of each, and what a fader does to the playbacks it fades. */
		void AttachFader(FAtomExPlayer& Player);
		void FadeIn(FAtomExFader& Fader, uint32 Playback);
		void FadeOut(FAtomExFader& Fader);
		void StepFaders(uint64 Now);
		void StepFader(FAtomExFader& Fader, int32 Milliseconds);
		void SetFaderVolume(uint32 Playback, float Volume);
		void StopPlaybackById(uint32 Playback);
		EAtomExPlaybackStatus StatusOf(uint32 Playback) const;
		const FAtomExParameters* CategoryParameters(std::optional<uint32> Category) const;
		/** Whether the playback's category's volume changed since the sounds were last served. */
		bool CategoryChanged(const FPlayback& Playback) const;
		/** A voice for a sound of a player naming Pool, of Channels channels at Rate, streamed or not, from the first of
		 * those pools that can play it with one free. */
		FAtomPlayer* AcquireVoice(uint32 Pool, uint32 Channels, uint32 Rate, bool bStreamed, FAtomVoicePool*& From);
		/** A sound's voice taken from it by another: its player stopped, the voice no longer its. */
		void TakeVoice(FSound& Sound);

		FAtomRack& Mixer;
		const FSoundConfiguration& Configuration;
		std::span<const FSoundBus> Buses;
		std::optional<FAtomExDspSetting> Dsp;
		FAtomServer Server;
		FAtomVoicePool MonoPool;
		FAtomVoicePool StereoPool;
		FAtomVoicePool StereoStreams;
		FAtomVoicePool MonoStreams;
		/** In the order the library searches them. */
		std::array<FAtomVoicePool*, 4> Pools;
		FAtomRandom Random;
		std::vector<std::unique_ptr<FAtomExPlayer>> Players;
		std::vector<std::pair<uint32, FAtomExParameters>> Categories;
		std::vector<uint32> ChangedCategories;
		std::vector<FPlayback> Playbacks;
		std::vector<FSound> Sounds;
		/** The streamed waves still to be read on. */
		std::vector<std::weak_ptr<FAtomExStreamWave>> Reading;
		std::vector<uint32> GroupSounds;
		uint32 NextPlayback = 1;
		uint32 NextSerial = 0;
		uint64 Calls = 0;
		/** The library's time at its last serving of the playbacks. */
		uint64 LastServe = 0;
		/** The faders attached, and the library's milliseconds at their last step. */
		uint32 Faders = 0;
		uint64 FaderClock = 0;
	};
}

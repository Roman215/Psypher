#pragma once

#include "Formats/Cri/AtomRandom.h"
#include "Foundation/Types.h"
#include "Sound/Cri/AtomExFader.h"
#include "Sound/Cri/AtomExParameters.h"

#include <array>
#include <optional>

namespace Psypher::Cri
{
	class FAtomExCueSheet;
	class FAtomExLibrary;

	/** Where a playback is, by the library's numbers. */
	enum class EAtomExPlaybackStatus : uint8
	{
		/** Started, not yet served (or its first sound not yet set up). */
		Preparing = 1,
		Playing = 2,
		/** Its every sound has ended (or no such playback is left). */
		Ended = 3,
	};

	/** Where a player is, by the library's numbers. */
	enum class EAtomExPlayerStatus : uint8
	{
		/** Never started, or stopped and its playbacks gone. */
		Stopped = 0,
		Preparing = 1,
		Playing = 2,
		/** Its playbacks have ended by themselves. */
		PlayEnded = 3,
	};

	/**
	 * One of the sound library's players, as the game keeps one for each sound it may start: its parameters (the game's
	 * volume, pitch and pan angle for the next start, or for its playbacks when it updates them) and its cue. A start
	 * makes a playback of the cue with a copy of the parameters, applying the cue's sequence's and tracks' commands at
	 * once; its synths are played at the library's next server call. A stop stops every playback the player has going:
	 * its sequence's clock and reading end and its sounds are asked to stop (each releasing as its envelope says). A
	 * pause holds its playbacks (their sounds, and their sequences' clocks) until it is resumed. A player has two random
	 * generators, seeded when it is made from the library's own: the first draws for what is done on the game's thread (a
	 * start), the second for what the library's server does.
	 *
	 * With a fader attached (FAtomExFader), a start fades its playback in and the one before out, and a stop fades the
	 * playing one out: its sequence stops reading, its sounds play on as they fade and are stopped once the fade and the
	 * fader's end delay have passed. A fader stays attached.
	 *
	 * Its sounds take voices from the pools of the identifier it names. A start time starts its cue that far in: each
	 * track's first reading passes over the events before it, and the sounds still due play from where it falls in them.
	 * The pool and the start time are kept apart from its parameters, which a reset forgets.
	 */
	class FAtomExPlayer
	{
	public:
		FAtomExPlayer(FAtomExLibrary& Owner, uint32 FirstSeed, uint32 SecondSeed);
		FAtomExPlayer(const FAtomExPlayer&) = delete;
		FAtomExPlayer& operator=(const FAtomExPlayer&) = delete;

		/** Its parameters forgotten. */
		void ResetParameters() { Parameters.Clear(); }
		/** The cue of Sheet with that id, which must outlive its playing. */
		PSYPHERCORE_API void SetCue(FAtomExCueSheet& Sheet, uint32 CueId);
		void SetVolume(float Volume) { Parameters.Set(EAtomExParameter::Volume, Volume); }
		/** Cents. */
		void SetPitch(float Cents) { Parameters.Set(EAtomExParameter::Pitch, Cents); }
		/** Degrees clockwise from the front. */
		void SetPanAngle(float Degrees) { Parameters.Set(EAtomExParameter::PanAngle, Degrees); }
		/** The voice pools its next starts' sounds take voices from (FAtomExLibrary's identifiers). */
		void SetVoicePool(uint32 Identifier) { VoicePool = Identifier; }
		/** How far into its cue its next starts begin, in milliseconds (0 from its start). */
		void SetStartTime(uint32 Milliseconds) { StartTime = Milliseconds; }

		/** A playback of its cue started; its id, or 0 when none could start. */
		PSYPHERCORE_API uint32 Start();

		/** Its playbacks stopped (faded out, with a fader). */
		PSYPHERCORE_API void Stop();

		/** Its playbacks given its parameters in place of their own: at the next server call each of their sounds merges
		 * its sources again and gives its player all of them. */
		PSYPHERCORE_API void Update();

		/** Its playbacks paused, or resumed; those it starts while paused start paused. */
		PSYPHERCORE_API void Pause(bool bPause);

		/**
		 * A fader attached, in place of any it had (whose settings are forgotten): fading in over no time, out over 500
		 * ms, then 500 ms before a playback faded out is stopped. Attached, as the game attaches one, to a player with
		 * nothing playing; its status is then Stopped.
		 */
		PSYPHERCORE_API void AttachFader();
		/** Its fader's fade in and out from the next start or stop, in milliseconds (needing a fader attached). */
		PSYPHERCORE_API void SetFadeInTime(int32 Milliseconds);
		PSYPHERCORE_API void SetFadeOutTime(int32 Milliseconds);

		/** Preparing from a start until a server call has served its playback (or until its fader begins to fade it in),
		 * then playing until its playbacks have ended (PlayEnded), or, once stopped, two server calls after they have. */
		PSYPHERCORE_API EAtomExPlayerStatus Status() const;

		/** The time, in milliseconds, of the playback it started last, from the start time it was given: 0 until a server
		 * call has served it, and kept once it has gone. */
		int32 Time() const { return LastTime; }

	private:
		friend class FAtomExLibrary;

		FAtomExLibrary& Library;
		std::array<FAtomRandom, 2> Random;
		FAtomExParameters Parameters;
		FAtomExCueSheet* Sheet = nullptr;
		uint32 Cue = 0;
		uint32 VoicePool = 0;
		uint32 StartTime = 0;

		EAtomExPlayerStatus OwnStatus = EAtomExPlayerStatus::Stopped;
		/** Started and not stopped since; once stopped, the server calls its status waits after its playbacks are gone. */
		bool bStarted = false;
		int8 StopCalls = 0;
		bool bPaused = false;
		/** The playback it started last. */
		uint32 LastStarted = 0;
		int32 LastTime = 0;
		std::optional<FAtomExFader> Fader;
	};
}

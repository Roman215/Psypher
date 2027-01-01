#pragma once

#include "Foundation/Types.h"
#include "Sound/SoundEffects.h"

namespace Psypher
{
	namespace Cri
	{
		class FAtomExPlayer;
	}

	class FSoundManager;

	/**
	 * One of the game's stream players, which play its music and its scenes' and characters' voices: two players of the
	 * sound library, each with a fader, that take turns. A play fades out what plays over the stream player's own fade-out
	 * time and starts the cue on the other player, faded in over its own fade-in time: its sounds take the voices of the
	 * music's pool when its waveform has two channels, else the characters' voices' pool.
	 */
	class FStreamPlayer
	{
	public:
		/** Its two players made, each given a fader. */
		PSYPHERCORE_API explicit FStreamPlayer(FSoundManager& Manager);
		FStreamPlayer(const FStreamPlayer&) = delete;
		FStreamPlayer& operator=(const FStreamPlayer&) = delete;

		/** Its own fade times (ms), for its next plays and stops: as made, in over nothing and out over 400 ms. */
		void SetFadeInTime(int32 Milliseconds) { FadeIn = Milliseconds; }
		void SetFadeOutTime(int32 Milliseconds) { FadeOut = Milliseconds; }

		/**
		 * Cue played from StartTime ms into it, paused or not: what plays faded out, the players' turns swapped, the cue
		 * started on the other. The playback's id, or 0 when no registered sheet has the cue (what played is still faded
		 * out).
		 */
		PSYPHERCORE_API uint32 Play(int32 Cue, bool bPaused, uint32 StartTime);
		/** While its playback prepares or plays, faded out over FadeOutTime ms (its own when negative); then forgotten. */
		PSYPHERCORE_API void Stop(int32 FadeOutTime);
		/** The playing player paused, or resumed. */
		PSYPHERCORE_API void Pause(bool bPause);
		/** The playing player's sound placed at Point, at its level, as an effect is (FSoundEffects), and updated. */
		PSYPHERCORE_API void Place(const FSoundPoint* Point);

		/** A frame: the playing player updated. */
		PSYPHERCORE_API void Step();

		/** Whether its playback prepares or plays; whether it prepares. */
		PSYPHERCORE_API bool IsPlaying() const;
		PSYPHERCORE_API bool IsPreparing() const;
		/** How far into its cue the playing player is, in milliseconds: from a start's first serving on, while it plays
		 * and, once its playback has gone, where that was. */
		PSYPHERCORE_API uint32 Time() const;
		/** The cue it last played, -1 once stopped or when none played. */
		int32 Cue() const { return CurrentCue; }
		/** The playback it keeps, 0 for none. */
		uint32 Playback() const { return CurrentPlayback; }
		/** The volume it last placed its sound at, whole from each play. */
		float Volume() const { return PlacedVolume; }

	private:
		FSoundManager& Manager;
		int32 FadeIn = 0;
		int32 FadeOut = 400;
		/** The player whose turn it is, and the other. */
		Cri::FAtomExPlayer* Current;
		Cri::FAtomExPlayer* Other;
		uint32 CurrentPlayback = 0;
		int32 CurrentCue = -1;
		float PlacedVolume = 1.0f;
		/** Of 127, whole from each play. */
		uint8 Level = 127;
	};
}

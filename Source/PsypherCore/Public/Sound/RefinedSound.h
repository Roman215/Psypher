#pragma once

#include "Foundation/Types.h"
#include "Simulation/RefinedView.h"
#include "Sound/SoundEffects.h"

#include <string_view>

namespace Psypher
{
	class FSoundManager;

	/** The Refined mode's sound options: four volumes, each 0 to 10, and whether the output is mono. */
	struct FRefinedSoundOptions
	{
		uint8 Music = 10;
		uint8 Effects = 10;
		uint8 Voices = 10;
		uint8 SceneVoices = 10;
		bool bMono = false;
	};

	/**
	 * The Refined mode's sound: the game's calls on the sound manager by its own numbers, and the categories' volumes it
	 * sets every frame from the options. The music is eased toward its level over a second, and lowered while the voices
	 * speak (by half their volume) or the game asks it to be; the ambience fades out over a second and a half while the
	 * game holds it down, and back. The music and effects never go below a quarter of their whole, however low their
	 * options are set.
	 */
	class FRefinedSound
	{
	public:
		/** ContinueFadeIn: the time (ms) music continued from a point fades in over, a parameter of the mode's. */
		PSYPHERCORE_API FRefinedSound(FSoundManager& Manager, int32 ContinueFadeIn);

		/** The options' levels kept for the volumes, and the output set when it changes. */
		PSYPHERCORE_API void ReadOptions(const FRefinedSoundOptions& Options);

		/** For this frame: the music lowered; the ambience held down (which lowers the music as well). */
		void LowerMusic() { Requests |= LowerMusicRequest; }
		void HoldAmbience() { Requests |= HoldAmbienceRequest; }

		/** The voices placed at a place across the stage (their speaker's) every frame from now, or no longer. */
		void PlaceVoicesAt(float Place)
		{
			bPlacingVoices = true;
			VoicesAt = Place;
		}
		void StopPlacingVoices() { bPlacingVoices = false; }
		bool IsPlacingVoices() const { return bPlacingVoices; }
		float VoicesPlace() const { return VoicesAt; }

		/** A frame: the categories' volumes set, then, while they are placed, the voices placed across the screen by
		 * their place: the way round a looping stage nearer the view, less the view's place. */
		PSYPHERCORE_API void Step(const FRefinedView& View);

		/** A sound by the game's number started as an effect, at Point when given and at Level of 127: the effect's
		 * handle (FSoundEffects::Play), 0 when nothing plays. */
		PSYPHERCORE_API int32 PlayEffect(int32 Number, const FSoundPoint* Point, int32 Level);
		/** The effects whose cues loop paused, or resumed. */
		PSYPHERCORE_API void PauseEffects(bool bPause);

		/** Music continued on the music's player from StartTime ms (fading in when not from its start), unless that cue
		 * plays there already. */
		PSYPHERCORE_API void PlayMusic(int32 Cue, uint32 StartTime);
		PSYPHERCORE_API void StopMusic(int32 FadeOutTime);
		/** The Classic mode's music by its number from its start, whatever plays, with what is heard along with it (held back
		 * until it is resumed when asked so); nothing for a number without any. */
		PSYPHERCORE_API void PlayClassicMusic(int32 Number, bool bPaused);
		/** The same with another music in its place, along with what is heard with its own. */
		PSYPHERCORE_API void PlayClassicMusic(int32 Number, int32 Cue, bool bPaused);
		/** The music, and what is heard along with it, paused, or resumed. */
		PSYPHERCORE_API void PauseMusic(bool bPause);
		/** The music's cue (-1 none), and how far into it the player is, in milliseconds. */
		PSYPHERCORE_API int32 MusicCue() const;
		PSYPHERCORE_API uint32 MusicTime() const;
		/** How long the music's cue lasts, in milliseconds (0 none, -1 one that loops). */
		PSYPHERCORE_API int32 MusicLength() const;
		PSYPHERCORE_API bool IsMusicPlaying() const;
		PSYPHERCORE_API bool IsMusicPreparing() const;

		/** There are no English voices beside the Japanese ones: every voice is one of these. */
		void HasNoEnglish() { bHasEnglish = false; }
		/** A voice by its number (or a cue id from the voices' count), its English twin when the voices are English. */
		PSYPHERCORE_API void PlayVoice(int32 Number, bool bPaused, uint32 StartTime, bool bEnglish);
		PSYPHERCORE_API void StopVoice(int32 FadeOutTime);
		PSYPHERCORE_API void PauseVoice();
		PSYPHERCORE_API void ResumeVoice();
		PSYPHERCORE_API bool IsVoicePlaying() const;
		PSYPHERCORE_API bool IsVoicePreparing() const;
		/** How many steps the voice last played lasts, 0 when none plays. */
		PSYPHERCORE_API int32 VoiceSteps() const;

		/**
		 * What is heard all through a stage, and its reverb, as its start sets them: by its file's name up to its first
		 * '-', its sound started on the stage's player unless it plays already, and its place's snapshot applied; a stage
		 * not in the game's table stops that sound and takes the plain reverb.
		 */
		PSYPHERCORE_API void EnterStage(std::string_view Stage);
		PSYPHERCORE_API void StopAmbience();

		/** The music's level the volumes have eased to, of 127; whether it was lowered at the last frame, and the frames
		 * since that last changed; the ambience's fade, of one. */
		uint32 EasedMusicLevel() const { return EasedMusic; }
		bool IsMusicLowered() const { return bMusicLowered; }
		int32 FramesSinceLowering() const { return LoweringFrames; }
		float AmbienceFade() const { return Ambience; }

	private:
		static constexpr uint32 LowerMusicRequest = 1;
		static constexpr uint32 HoldAmbienceRequest = 2;

		/** The categories' volumes for this frame. */
		void ApplyVolumes();

		FSoundManager& Manager;
		int32 ContinueFadeIn;
		bool bHasEnglish = true;
		bool bPlacingVoices = false;
		float VoicesAt = 0.0f;
		/** The options' levels, of 127. */
		uint32 MusicLevel = 127;
		uint32 EasedMusic = 127;
		uint32 EffectsLevel = 127;
		uint32 VoicesLevel = 127;
		uint32 SceneVoicesLevel = 127;
		/** Whether the music was lowered at the last frame, and the frames since that last changed. */
		bool bMusicLowered = false;
		int32 LoweringFrames = 500;
		uint32 Requests = 0;
		float Ambience = 1.0f;
	};
}

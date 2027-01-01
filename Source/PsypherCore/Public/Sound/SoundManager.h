#pragma once

#include "Foundation/Types.h"
#include "Sound/SoundEffects.h"
#include "Sound/StreamPlayer.h"

#include <string_view>
#include <vector>

namespace Psypher
{
	namespace Cri
	{
		class FAtomExCueSheet;
		class FAtomExLibrary;
	}

	/** How the sound is put out: every speaker of the mix shared between the front pair, or each to its own. */
	enum class ESoundOutput : uint8
	{
		Mono = 1,
		Stereo = 2,
	};

	/**
	 * The game's sound: its effects and three stream players over the sound library (the music, the stage's music, the
	 * voices), the cue sheets they play from, and what it keeps of the library's voices. A cue is looked for in the sheets
	 * in the order they were registered.
	 *
	 * Its step, once a frame after the game's logic, steps the effects and the stream players, then counts the voices in
	 * use, which the effects' budget reads until the next step: before the first, every effect is refused.
	 */
	class FSoundManager
	{
	public:
		/** Its effects' players made, then its stream players'. */
		PSYPHERCORE_API explicit FSoundManager(Cri::FAtomExLibrary& Library);
		FSoundManager(const FSoundManager&) = delete;
		FSoundManager& operator=(const FSoundManager&) = delete;

		Cri::FAtomExLibrary& Library() const { return AtomLibrary; }

		/** A sheet the manager plays from, after those registered before it; once only. It must outlive its registration. */
		PSYPHERCORE_API void RegisterSheet(Cri::FAtomExCueSheet& Sheet);
		/** The first registered sheet holding Cue, or null. */
		PSYPHERCORE_API Cri::FAtomExCueSheet* FindSheet(int32 Cue) const;
		/** Whether the sheet holding Cue gives it no length (a cue that loops). */
		PSYPHERCORE_API bool IsLoop(int32 Cue) const;
		/** How long a cue lasts in milliseconds, as its sheet tells it: 0 for a cue no sheet holds, -1 for one that loops. */
		PSYPHERCORE_API int32 CueLength(int32 Cue) const;
		/** How many of the game's steps a cue's waveform lasts: its samples at its rate. 0 for a cue no sheet holds a
		 * waveform of. */
		PSYPHERCORE_API float CueSteps(int32 Cue) const;

		/** Whether the voices counted at the last step leave no room for an effect: the effects' voices or the virtual
		 * voices in use (the larger) reach the virtual voices less ten and the streamed voices. */
		PSYPHERCORE_API bool IsOverBudget() const;
		/** How strongly a placed effect is lowered by its distance from the centre. */
		float Attenuation() const { return 1.0f; }

		FSoundEffects& Effects() { return EffectSlots; }
		const FSoundEffects& Effects() const { return EffectSlots; }
		/** The music when continued; the stage's music; the scenes' and characters' voices. */
		FStreamPlayer& Music() { return MusicPlayer; }
		FStreamPlayer& StageMusic() { return StageMusicPlayer; }
		FStreamPlayer& Voices() { return VoicePlayer; }

		/** A category's volume (by its id) from a level of 127, at most whole. */
		PSYPHERCORE_API void SetCategoryVolume(uint32 Category, uint8 Level);
		/** The snapshot of that name applied at once (empty for the DSP setting's own buses). */
		PSYPHERCORE_API void ApplySnapshot(std::string_view Name);
		/** The output's matrix set when the output changes, or always when forced; the mix moves to it across the next
		 * chunk. Until one is chosen the output is stereo's, set as the manager is made. */
		PSYPHERCORE_API void SetOutput(ESoundOutput Output, bool bForce);

		/** A frame: the effects and stream players stepped, then the voices counted. */
		PSYPHERCORE_API void Step();

		/** The voices counted at the last step: the effects' in use, the virtual voices in use and their most, and the
		 * streamed voices of two channels and of one. */
		struct FVoiceCounts
		{
			uint32 Effects = 0;
			uint32 Virtual = 0;
			uint32 MostVirtual = 0;
			uint32 StereoStreams = 0;
			uint32 MonoStreams = 0;
		};
		const FVoiceCounts& Counts() const { return VoiceCounts; }

	private:
		Cri::FAtomExLibrary& AtomLibrary;
		std::vector<Cri::FAtomExCueSheet*> Sheets;
		FSoundEffects EffectSlots;
		FStreamPlayer MusicPlayer;
		FStreamPlayer StageMusicPlayer;
		FStreamPlayer VoicePlayer;
		FVoiceCounts VoiceCounts;
		/** The output last chosen, 0 for none yet. */
		uint8 OutputChosen = 0;
	};
}

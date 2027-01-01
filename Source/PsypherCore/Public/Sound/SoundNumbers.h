#pragma once

#include "Foundation/Types.h"

#include <span>
#include <string_view>

namespace Psypher
{
	/**
	 * The game's sound numbers. The game names its sounds by number: below Records one of its sound records, from it a cue
	 * id. A record gives a cue of its own, or one of its variants by the floor or the character; the voices are numbered
	 * apart. An English cue's id is its Japanese twin's plus English, for the cues each mode takes in English.
	 */
	namespace SoundNumbers
	{
		inline constexpr int32 Records = 743;
		inline constexpr int32 Voices = 472;
		inline constexpr int32 English = 1000000;

		/** How the Classic mode plays a record's sound while that sound already plays. */
		enum class EReplay : uint8
		{
			/** The playing one stopped, the new one played. */
			Restart,
			/** The playing one kept, only its level set again. */
			Keep,
			/** Played again beside it. */
			Again,
			/** Once an owner: not for a sound without one, nor again for its owner. */
			OncePerOwner,
		};

		/** The Classic mode's flags of a record. */
		enum ERecordFlags : uint8
		{
			/** A loop faded in, and faded out by the first or the second of its owner's two calls for loops. */
			FadedLoopFirst = 0x01,
			FadedLoopSecond = 0x02,
			/** Never placed. */
			Unplaced = 0x08,
			/** Played at its rolled level alone, whatever its owner's volume. */
			RolledLevelOnly = 0x10,
		};

		/** A record's variants: six cues by the floor's kind (Floors), or five by the character (Characters). */
		enum class EVariants : uint8
		{
			Characters = 0,
			Floors = 1,
		};

		struct FSoundRecord
		{
			/** Its own cue, -1 for none. */
			int32 Cue = -1;
			uint8 Kind = 0;
			EReplay Replay = EReplay::Restart;
			/** The Classic mode's level: 0 whole, 1 to 3 a random range, 4 a fixed 70 of 127. */
			uint8 Level = 0;
			uint8 Flags = 0;
			bool bHasVariants = false;
			EVariants VariantKind = EVariants::Characters;
			/** Its variants' cues (-1 for none), when it has them. */
			std::span<const int32> Variants;
		};

		/** The record of Number, or null for a number that is none (negative, or from Records). */
		PSYPHERCORE_API const FSoundRecord* FindRecord(int32 Number);

		/**
		 * The Refined mode's cue of a record: its own, else its variant by the floor's Kind (a record of kind 2, its
		 * special cue first when one is given and has one) or by the Character and the Ground (a record of kind 1;
		 * negative ones taken as character 2 and ground 0). -1 for none.
		 */
		PSYPHERCORE_API int32 RefinedCue(int32 Number, int32 Character, int32 Ground, int32 Kind, int32 Special);
		/** A floor's special cue: the floors' numbers 0 to 30 have them (and 739, as 19's). -1 for none. */
		PSYPHERCORE_API int32 SpecialCue(int32 Number, int32 Special);
		/**
		 * The cue of a sound the Refined player's animation plays: a record's by the player's character, its ground and
		 * the floor's kind and special its step takes; a cue id as it is. In English, the cues Refined takes in English
		 * are their English twins. -1 for none.
		 */
		PSYPHERCORE_API int32 RefinedStepCue(int32 Number, int32 Character, int32 Ground, uint32 Step, bool bEnglish);

		/** Whether the Refined mode takes Cue in English, when its voices are; the Classic mode likewise. */
		PSYPHERCORE_API bool IsRefinedEnglish(int32 Cue);
		PSYPHERCORE_API bool IsClassicEnglish(int32 Cue);

		/** A voice's cue by its number, -1 for a number that is none. */
		PSYPHERCORE_API int32 VoiceCue(int32 Number);

		/** The Classic mode's music of a number: the music's cue, and that of what is heard along with it (0: none). */
		struct FClassicMusic
		{
			int32 Music = 0;
			int32 Ambience = 0;
		};
		PSYPHERCORE_API FClassicMusic ClassicMusicOf(int32 Number);

		/** A Refined round's music and the reverb snapshot of its place. */
		struct FStageSound
		{
			int32 Music = 0;
			std::string_view Snapshot;
		};
		/**
		 * The music and snapshot of a Refined round by its name, as the game finds them: the name's last part of a path,
		 * without its extension, in capitals, looked for by halves in the game's table. False for a name it does not find.
		 */
		PSYPHERCORE_API bool FindStageSound(std::string_view Round, FStageSound& Found);
		/** The rounds the game's table names, in its order. */
		PSYPHERCORE_API uint32 StageSoundCount();
		PSYPHERCORE_API std::string_view StageSoundRound(uint32 Index);
	}
}

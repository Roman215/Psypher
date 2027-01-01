#pragma once

#include "Foundation/Types.h"

namespace Psypher::GameSoundData
{
	/** A sound record as the game keeps it: its own cue (-1 none), its kind, the Classic mode's rule, level and flags, and
	 * its variant list's index (-1 none). */
	struct FSoundRecordEntry
	{
		int32 Cue;
		uint8 Kind;
		uint8 Rule;
		uint8 Level;
		uint8 Flags;
		int8 Variants;
	};

	/** A record's variant cues: six by the floor's kind (kind 1), or five by the character (kind 0, the sixth unused). */
	struct FVariantListEntry
	{
		uint8 Kind;
		int32 Cues[6];
	};

	/** A Refined round's music and reverb snapshot, by the round's name. */
	struct FStageSoundEntry
	{
		const char* Round;
		int32 Music;
		const char* Snapshot;
	};

	/** A Refined player's step sound: the floor's kind and the special (-1 none). */
	struct FStepSoundEntry
	{
		int8 Kind;
		int8 Special;
	};

	/** A Classic music number's music cue and its ambience's (0 none). */
	struct FClassicMusicEntry
	{
		int32 Music;
		int32 Ambience;
	};

	/** A group of the Classic mode's alternative sounds: its count, and its sound numbers. */
	struct FAlternativesEntry
	{
		uint8 Count;
		uint16 Numbers[5];
	};

	/** A run of consecutive cue ids, first and last. */
	struct FCueRunEntry
	{
		int32 First;
		int32 Last;
	};
}

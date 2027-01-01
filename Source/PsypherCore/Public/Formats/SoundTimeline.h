#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/** A sound a sprite's sequence fires when its clock passes the step. */
	struct FSoundCue
	{
		/** The sequence's step it fires at. */
		uint16 Step = 0;
		/** 0 plays the sound, 1 stops it; the game does nothing for another. */
		uint8 Action = 0;
		/** Level out of 127. Zero selects 127. */
		uint8 Level = 0;
		/** The sound, as the sprite's owner numbers its sounds. */
		uint32 Sound = 0;
		/** Bit 0 ends a one-shot on animation change, bit 1 follows sprite speed, bit 2 skips placement. */
		uint8 Flags = 0;
		/** Where it sounds, from the sprite's place. */
		int16 OffsetX = 0;
		int16 OffsetY = 0;

		bool operator==(const FSoundCue&) const = default;
	};

	/** The cues one sequence of an animation fires, in the file's order. */
	struct FSoundCueTrack
	{
		uint8 Sequence = 0;
		std::vector<FSoundCue> Cues;

		bool operator==(const FSoundCueTrack&) const = default;
	};

	/** A sprite file's sound timeline: for each of its animations by number, the tracks of cues its sequences fire. */
	struct FSoundTimeline
	{
		/** The sprite file it was made for (its animations are the ones counted here). */
		std::string SpriteFile;
		std::vector<std::vector<FSoundCueTrack>> Animations;

		bool operator==(const FSoundTimeline&) const = default;
	};

	/**
	 * "OTBM", the OTM folder's files: the chunk's sizes (little-endian on both consoles), the sprite file's name, a
	 * flag of the file's byte order (1: big-endian, the PS3's), the three tables' counts and offsets (8-byte slots),
	 * then the tables: an animation's sequences (a first and a count), a sequence's cues (a first, a count, the
	 * sequence), the 16-byte cues. Refused when a table or a range runs past its end.
	 */
	PSYPHERCORE_API TResult<FSoundTimeline> ReadSoundTimeline(std::span<const uint8> Bytes);
}

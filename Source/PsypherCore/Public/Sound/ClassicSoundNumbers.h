#pragma once

#include "Foundation/Types.h"
#include "Simulation/Math/SingleFloat.h"
#include "Sound/SoundNumbers.h"

#include <string_view>

namespace Psypher
{
	namespace Simulation
	{
		class FLibraryRand;
	}

	namespace SoundNumbers
	{
		/** What chooses a Classic record's variant: the floor and the character in play. */
		struct FClassicSoundSet
		{
			/** While a stage is up, its ground chooses the floor's kind; else the floors' sound set does, by its name. */
			bool bStageUp = false;
			int32 Ground = 0;
			std::string_view FloorSet;
			/** While the player is out, its character chooses; else the characters' sound set does, by its name. */
			bool bPlayerOut = false;
			int32 Character = 0;
			std::string_view CharacterSet;
		};

		/**
		 * The Classic mode's cue of a record: its own, else its variant by the floor (a record of kind 2) or by the
		 * character (a record of kind 1, and only while Given is negative: the game's calls give -1, a few of its
		 * objects their own kind, which then gives none). -1 for none.
		 */
		PSYPHERCORE_API int32 ClassicCue(const FSoundRecord& Record, int32 Given, const FClassicSoundSet& Set);

		/**
		 * A Classic sound number, or another chosen at random from its group of alternatives: for each group holding it,
		 * a draw of the C library's rand plus Counter (the game's own count) chooses one of the group, the last group's
		 * choice kept.
		 */
		PSYPHERCORE_API int32 ClassicAlternative(int32 Number, Simulation::FLibraryRand& Rand, int32 Counter);

		/** How the room of an area sounds, by the area's number (-1: no area's): the reverb's snapshot. */
		PSYPHERCORE_API std::string_view ClassicSnapshot(int32 Area);

		/** What a step of the numbers of the floors sounds as on the second kind of floor of the first area. */
		PSYPHERCORE_API int32 ClassicStepThere(int32 Number);

		/** How a Classic sound is lowered and panned by its distance from the player: the volume in decibels, and the
		 * pan's strength of one (the side the caller's); between the curve's points as the build adds a product. */
		struct FDistanceShare
		{
			float Volume = 0.0f;
			float Pan = 0.0f;
		};
		PSYPHERCORE_API FDistanceShare ClassicDistanceShare(float Distance, Simulation::EMultiplyAdd Rule);
	}
}

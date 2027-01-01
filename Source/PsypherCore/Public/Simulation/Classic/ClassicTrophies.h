#pragma once

#include "Simulation/Trophies.h"

namespace Psypher::Simulation
{
	class FClassicFlags;

	/** What a game of the Classic mode counts for the sake of its trophies alone. */
	struct FClassicCounts
	{
		int32 MandragoraBlows = 0, Phozons = 0;
	};

	/** The numbers of two trophies that Classic has for something else, not having what they are for. */
	namespace ClassicTrophy
	{
		/** Life and strength of one of the five have both come far: here nobody learns abilities. */
		constexpr int32 BothLevels = Trophy::Abilities;
		/** The last of its books lies in the room, once nothing of the game is left to be seen: here there is no Rift. */
		constexpr int32 LastBook = Trophy::Rift;
	}

	/**
	 * The Classic mode's own trophies, asked for as it is played: by the numbers of the Refined mode's, and for the same or for what
	 * is most like it here. What one is for is told of each time it is done; whether the trophy is held already is not looked to.
	 */
	class FClassicTrophyAsks
	{
	public:
		/** The flags and the counts of the game that is played outlast it. */
		FClassicTrophyAsks(const FClassicFlags& InFlags, FClassicCounts& InCounts) : Flags(InFlags), Counts(InCounts) {}

		/** A book has turned to a chapter. */
		PSYPHERCORE_API void TurnChapter(int32 Book, int32 Chapter);
		/** One has been told to its end, the last battles' whoever was sent to them; before anything is put down for that. */
		PSYPHERCORE_API void EndBook(int32 Book);
		void FindLastBook() { Ask(ClassicTrophy::LastBook); }
		/** One of the last battles, counted from 1, has been won by the one of a book. */
		PSYPHERCORE_API void WinLastBattle(int32 Battle, int32 Who);
		/** Each battle of a zone that is ranked has been won with the best rank. */
		void MasterZone() { Ask(Trophy::AreaMastered); }
		/** The levels the one of a book has now, from 0, and the number of their body. */
		PSYPHERCORE_API void Grow(int32 Who, uint8 Body, int32 LifeLevel, int32 StrengthLevel);
		/** Something mixed by a recipe, to a degree; a blow added to a chain; a dish eaten. */
		PSYPHERCORE_API void Mix(int32 Degree);
		PSYPHERCORE_API void Strike(int32 Chain);
		PSYPHERCORE_API void Eat();
		/** A mandragora has struck, or a phozon has been taken: both are counted. */
		PSYPHERCORE_API void StruckByMandragora();
		PSYPHERCORE_API void TakePhozon();
		void GiveCoin() { Ask(Trophy::Coin); }
		/** A text has been found, the cooks' recipes and the mixes' among them. */
		PSYPHERCORE_API void FindText();

		/** Those asked for since they were last taken. */
		PSYPHERCORE_API FTrophySet Take();

	private:
		void Ask(int32 Number) { Asked.set(static_cast<std::size_t>(Number)); }

		const FClassicFlags& Flags;
		FClassicCounts& Counts;
		FTrophySet Asked;
	};
}

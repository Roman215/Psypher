#pragma once

#include "Foundation/Types.h"

#include <array>
#include <bitset>
#include <cstddef>

namespace Psypher { class FSaveArchive; }

namespace Psypher::Simulation
{
	/** The words of the Classic game's flags that the port asks by name. */
	namespace ClassicWord
	{
		/** The last book's: which character was sent to each of its battles (-1: none yet). */
		constexpr int32 FirstSent = 0x180, Battles = 5;
		/** How many of them are won (-1: they have not begun); and the steps they took. */
		constexpr int32 BattlesWon = 0x185, BattlesSteps = 0x186;
		/** The options lie between these two. */
		constexpr int32 FirstOption = 0x190, LastOption = 0x1D9;
		constexpr int32 Difficulty = 0x190, Vibration = 0x192, Timer = 0x193, EnglishVoices = 0x1B2;
		/** The book in play, its chapter and act, and for each book how far it has been told. */
		constexpr int32 Book = 0, Chapter = 1, Act = 3, FirstChapter = 4, FirstAct = 10, Books = 6;
		/** The area each was last in. */
		constexpr int32 FirstArea = 0x10;
		/** And the farthest it has been. */
		constexpr int32 FarthestChapter = 0x2C, FarthestAct = 0x32;
		/** The options that make it more than the first of its releases was, each on or off. */
		constexpr int32 FirstSpecial = 0x19A, Specials = 24;
		/** Of these: the small gauges are of two colours, with her power among them; and how many phozons are about is told. */
		constexpr int32 TwoGauges = 0x19C, CountsPhozons = 0x19D;
		/** What is said can be put on by a button; and the button that takes in the menus speaks too. */
		constexpr int32 PutsLinesOn = 0x19B, TakeSpeaks = 0x1A7;
		/** A sign stands over her where a mandragora is hidden; it may be of any sort; and blows dig it out too. */
		constexpr int32 MarksHidden = 0x19F, AnyMandragora = 0x1A0, BlowsDig = 0x1A1;
		/** The buttons of what she does, each by a number of its own. */
		constexpr int32 FirstButton = 0x1CE, Buttons = 9;
		/** After them, the guard's button of the third character on, each a word of their own. */
		constexpr int32 AllButtons = 12;
		/** Whose guard has which word, by the book: the first two share one. */
		constexpr int32 GuardButton(int32 OfBook) { return OfBook < 2 ? FirstButton + 2 : FirstButton + Buttons + OfBook - 2; }
		/** The number that gives the guard the strike's button. */
		constexpr int32 AsTheStrike = 10;
		/** Which of them show how she stands. */
		constexpr int32 StatsButton = FirstButton + 7;
	}

	/** The same of its bits. */
	namespace ClassicBit
	{
		/** The first questions have been answered. */
		constexpr int32 Asked = 0x2BF;
		/** Every book lies in the room; the game was begun from one that had been played to its end. */
		constexpr int32 AllBooks = 0x2E8, Cleared = 0x2EA;
		/** The maps of a book's chapters are known, eight bits a book, before the first book's those of none; a text is found, by its
		 * number. */
		constexpr int32 Maps = 0x1F8, MapsOfBook = 8, FirstText = 9, LastText = 0x82, NoText = 0x2B;
		/** How many texts there are. */
		constexpr int32 Texts = LastText - FirstText;
		/** Those meant for them were sent to the last battles; each of the first five books has been told to its end. */
		constexpr int32 RightOrder = 0x280, FirstBookTold = 0x281;
		/** It has been played to its whole end: every scene of the last battles and the endings has been seen. */
		constexpr int32 Ended = 0x2C6, LastScenes = 0x2C7, LastScenesCount = 30;
	}

	/** How far a game of the Classic mode has come, as its scripts ask and tell: counts, words and bits by their numbers. */
	class FClassicFlags
	{
	public:
		PSYPHERCORE_API FClassicFlags();

		PSYPHERCORE_API int32 Word(int32 Number) const;
		PSYPHERCORE_API void SetWord(int32 Number, int32 To);
		PSYPHERCORE_API bool Bit(int32 Number) const;
		/** Some bits are one answer together, whichever of them is told. */
		PSYPHERCORE_API void SetBit(int32 Number, bool bTo);

		/** A book has come to a chapter's act. */
		PSYPHERCORE_API void Tell(int32 Book, int32 Chapter, int32 Act);

		/** A book has been told to its end: it is told of from its beginning again, but for how far it has been. */
		PSYPHERCORE_API void BeginAnew(int32 Book);
		/** The maps of its chapters are known no longer. */
		PSYPHERCORE_API void ForgetMaps(int32 Book);

		/** Who each of the last battles is meant for, by their books. */
		static constexpr std::array<int32, ClassicWord::Battles> Meant{1, 3, 2, 4, 0};
		/** Each was fought by the one it was meant for. */
		PSYPHERCORE_API bool AreSentInOrder() const;
		/** The same as the scripts ask it, which is remembered for good. */
		PSYPHERCORE_API bool TellRightOrder();
		/** Every scene of the last battles and the endings has been seen, once and for all. */
		PSYPHERCORE_API bool TellAllSeen();
		/** The texts that have been found. */
		PSYPHERCORE_API int32 CountTexts() const;
		bool HasAllTexts() const { return CountTexts() == ClassicBit::Texts; }

		/** All but the options as they were kept. */
		PSYPHERCORE_API void PutBack(const FClassicFlags& Kept);

		PSYPHERCORE_API void Exchange(FSaveArchive& Archive);

	private:
		static constexpr std::size_t WordCount = 0x200, BitCount = 0x1000;

		std::array<int32, WordCount> Words{};
		std::bitset<BitCount> Bits;
	};
}

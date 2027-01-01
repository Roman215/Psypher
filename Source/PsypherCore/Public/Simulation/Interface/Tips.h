#pragma once

#include "Simulation/TaskSequence.h"

#include <array>
#include <bitset>
#include <deque>
#include <functional>

namespace Psypher
{
	class FRefinedObjects;
	struct FInventoryProgress;

	/** The tips, by the game's numbers. */
	namespace Tip
	{
		/** Save before the boss ahead; how much her bag holds; equipment got. */
		constexpr int32 SaveFirst = 0, BagSize = 1, Equipment = 2;
		/** The statuses she is first put under: poison, burn, freeze, dizziness, the frog, the dwarf. */
		constexpr int32 Poison = 3, Burn = 4, Freeze = 5, Dizzy = 6, Frog = 7, Dwarf = 8;
		/** Ghostly enemies, a battle's score and rank, her first knockout. */
		constexpr int32 Ghosts = 9, ScoreRank = 10, Knockouts = 11;
		/** What she first comes upon: an item box, a butterfly, a wild rosemile, an enemy's guard. */
		constexpr int32 ItemBox = 12, Butterflies = 13, Rosemiles = 14, GuardBreaks = 15;
		/** A skill that costs POW; the way to the Pooka village; its restaurants. */
		constexpr int32 Pow = 16, VillageWay = 17, Restaurants = 18;
		/** The chapter's aim, aside as a round begins; a stage worth fighting over and over; the battleship's missiles; the
		 * last round's rift. */
		constexpr int32 ChapterAim = 21, StageInformation = 26, BattleshipMissiles = 27, Rift = 28;
	}

	/**
	 * The tips: each tells a thing once, the first time it is met, and is never told again once the save has it. One asked
	 * while another is told, or while none can be, waits its turn behind the others; when its turn comes most wait a
	 * moment more, and one that still cannot be told then is let go, to be asked again. Each tells its pages in a message
	 * the player closes, the stage standing still under it; the chapter's aim alone comes aside, letter by letter, the
	 * stage playing on, and goes by itself.
	 */
	class PSYPHERCORE_API FTips
	{
	public:
		/** Where an aside's reveal ends for a message, as its layout gives it (none: at once). */
		std::function<float(int32 Message)> RevealEnd;

		/**
		 * A tip asked, told at once or put to wait its turn: true then, and when the save has it told already; false while
		 * it waits already, and while one asked for again and again has not been asked enough. Asked while the
		 * chapter's aim is told, the aim and every tip waiting are let go first.
		 */
		bool Ask(FRefinedObjects& Objects, int32 Number);
		/** The save has it told. */
		bool Told(const FRefinedObjects& Objects, int32 Number) const;
		/** Every tip let go: the one told closed, those waiting forgotten. */
		void Cancel(FRefinedObjects& Objects);
		/** A round's first stage: its chapter's aim told anew (and the rift's tip in the last round), once play is under
		 * way. A round changed for a lesson, into its round or back, leaves the aim told as it was. */
		void BeginRound(FRefinedObjects& Objects, bool bAimAnew = true);
		/** One frame, after the interface's screens. */
		void Logic(FRefinedObjects& Objects);
		/** No tip is told, and none waits. */
		bool Idle() const { return Sequence.Steps()[0] == Waiting && Queue.empty(); }
		/** The tip being told or waited on, or -1. */
		int32 Current() const { return Now; }

	private:
		/** Its steps: waiting for a tip, a tip's turn come, a tip told. */
		static constexpr uint16 Waiting = 0;
		static constexpr uint16 Turn = 1;
		static constexpr uint16 Telling = 2;
		enum class EMade : uint8 { Shown, Refused, Waits };

		/** The tip's message made, if it can be now. */
		EMade Make(FRefinedObjects& Objects, int32 Number);
		/** Its message, made for it, is up still. */
		bool DialogUp(const FRefinedObjects& Objects) const;

		FTaskSequence Sequence;
		int32 Now = -1;
		std::deque<int32> Queue;
		std::bitset<32> Asked;
		/** How often each has been asked while untold, counted to 100. */
		std::array<uint8, 32> Counts{};
		/** The count of messages made when its own was. */
		uint32 Dialog = 0;
	};
}

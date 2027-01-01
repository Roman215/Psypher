#pragma once

#include "Simulation/Story/Story.h"

#include <array>
#include <bitset>
#include <span>

namespace Psypher
{
	/** A scene in the archive's table of the story: where it stands, its book, its chapter, act and part as one number, the
	 * line that names it and its picture. */
	struct FArchiveCell
	{
		uint8 Row = 0, Column = 0, Book = 0;
		int16 Part = 0, Name = -1, Picture = 0;
		/** The game's flag that opens it (-1: its book's story does). */
		int8 Flag = -1;
		/** A line leads on to the cell under it; what is played on from a scene before it ends with it. */
		bool bLeadsOn = false, bEnds = false;

		int32 Chapter() const { return Part / 100; }
		int32 Act() const { return Part / 10 % 10; }
	};

	/**
	 * The archive of the story: all its scenes in a table, each book in a column of its own or all of them in the
	 * order of time, gone over with a cursor and a view that moves under it. One that has been told may be seen again, by
	 * itself or on to the end. Its place is kept from one opening to the next.
	 */
	class FStoryArchive
	{
	public:
		static constexpr int32 Columns = 5;
		/** How far apart the cells stand, and the rows the view shows. */
		static constexpr int32 Across = 54, Down = 30, RowsShown = 16;
		/** The picture of a cell that is not open, and the number by which the staff roll stands among the scenes. */
		static constexpr int32 LockedPicture = 0x262, StaffRoll = 822;

		FStoryArchive() = default;
		/** The Classic game's: the same scenes by the books, without the staff roll after them. */
		explicit FStoryArchive(bool bInClassic) : bClassic(bInClassic) {}

		/** How far each book has been told, the flags of the game, and everything open (for trying things out). */
		std::array<FStoryTold, Columns> Told{};
		std::bitset<512> Flags;
		bool bAllOpen = false;

		/** A scene has been chosen; from it on to the end. */
		bool bAsked = false, bToEnd = false;

		/** The cells of an order, row by row, and its rows. */
		PSYPHERCORE_API static std::span<const FArchiveCell> Cells(bool bByTime);
		PSYPHERCORE_API static int32 Rows(bool bByTime);
		/** The rows of the order shown. */
		PSYPHERCORE_API int32 RowsThere() const;

		/** The cell at a place of the order shown (none: empty), and the one under the cursor. */
		PSYPHERCORE_API const FArchiveCell* At(int32 Row, int32 InColumn) const;
		const FArchiveCell* Chosen() const { return At(Row(), Column); }
		PSYPHERCORE_API bool IsOpen(const FArchiveCell& Cell) const;

		bool ByTime() const { return bTime; }
		/** The order of time is there too, once the game has been played to its whole end. */
		PSYPHERCORE_API bool HasBothOrders() const;
		void ChangeOrder() { bTime = !bTime; }

		/** The cursor's column and its line in the view, the view's first row but two, and the row chosen. */
		int32 ChosenColumn() const { return Column; }
		int32 ChosenLine() const { return Line; }
		int32 ViewRow() const { return View; }
		int32 Row() const { return View + Line + 2; }

		/** The cursor moved by one, the view with it at its edges: whether it did. */
		PSYPHERCORE_API bool GoAcross(int32 Way);
		PSYPHERCORE_API bool GoDown();
		PSYPHERCORE_API bool GoUp();

		/** After a scene: on to the next in its column, when they are played to the end and it is open. */
		PSYPHERCORE_API bool GoOn();
		/** Back to the first cell, as it is closed without a scene chosen; the order stays. */
		PSYPHERCORE_API void PutBack();

		/** Where the cursor and the view are shown, in pixels: they follow in a frame's step. */
		struct FSlid
		{
			int32 Across = 0, Down = 0, View = -2 * FStoryArchive::Down;
		};
		const FSlid& Shown() const { return Slid; }
		PSYPHERCORE_API void Slide();

	private:
		int32 Column = 0, Line = 0, View = -2;
		bool bTime = false, bClassic = false;
		FSlid Slid;
	};
}

#include "Simulation/Story/StoryArchive.h"

#include "Simulation/Data/StoryArchiveData.h"
#include "Simulation/Story/GameSave.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The view stops so many rows before the table's end. */
		constexpr int32 RowsAtEnd = 13;
		constexpr int32 ClassicRows = 120;
		/** The lines at which the cursor stays while the view moves under it: far enough from the edge, and at the edge itself
		 * once the view has come to its end. */
		constexpr int32 StaysUpper = 3, StaysLower = 9, LastLine = 12, FirstView = -2;

		/** A place half the way nearer to where it is to be, by at least one. */
		int32 Nearer(int32 Place, int32 Aim)
		{
			constexpr int32 Most = 100;
			const int32 Step = (Aim - Place) / 2;
			if (1 < std::abs(Step))
			{
				return Place + std::clamp(Step, -Most, Most);
			}
			return Place + std::clamp(Aim - Place, -1, 1);
		}
	}

	std::span<const FArchiveCell> FStoryArchive::Cells(bool bByTime)
	{
		return bByTime ? std::span<const FArchiveCell>(StoryArchiveData::ByTime) : std::span<const FArchiveCell>(StoryArchiveData::ByBooks);
	}

	int32 FStoryArchive::Rows(bool bByTime) { return bByTime ? StoryArchiveData::RowsByTime : StoryArchiveData::RowsByBooks; }

	int32 FStoryArchive::RowsThere() const { return bClassic ? ClassicRows : Rows(bTime); }

	const FArchiveCell* FStoryArchive::At(int32 Row, int32 InColumn) const
	{
		if (RowsThere() <= Row) { return nullptr; }
		const std::span<const FArchiveCell> All = Cells(bTime);
		const auto Place = [](const FArchiveCell& Cell) { return Cell.Row * Columns + Cell.Column; };
		const auto Found = std::ranges::lower_bound(All, Row * Columns + InColumn, {}, Place);
		return Found != All.end() && Found->Row == Row && Found->Column == InColumn ? &*Found : nullptr;
	}

	bool FStoryArchive::IsOpen(const FArchiveCell& Cell) const
	{
		if (bAllOpen || bTime)
		{
			return true;
		}
		if (0 <= Cell.Flag)
		{
			return Flags.test(static_cast<std::size_t>(Cell.Flag));
		}
		return FStoryTold{Cell.Chapter(), Cell.Act()} <= Told[Cell.Column];
	}

	bool FStoryArchive::HasBothOrders() const
	{
		return Flags.test(GameFlag::WholeRollSeen) && Flags.test(GameFlag::EndingScenes + GameFlag::EndingScenesCount - 1);
	}

	bool FStoryArchive::GoAcross(int32 Way)
	{
		const int32 Before = Column;
		Slid.Across = Column * Across;
		Column = std::clamp(Column + Way, 0, Columns - 1);
		return Column != Before;
	}

	bool FStoryArchive::GoDown()
	{
		const int32 Most = RowsThere() - RowsAtEnd;
		const int32 Stays = Most <= View ? LastLine : StaysLower;
		Slid.Down = Line * Down;
		if (Line < Stays)
		{
			++Line;
			return true;
		}
		Slid.View = View * Down;
		Line = Stays;
		const bool bMoved = View < Most;
		View = std::min(View + 1, Most);
		return bMoved;
	}

	bool FStoryArchive::GoUp()
	{
		const int32 Stays = 0 < View ? StaysUpper : 0;
		Slid.Down = Line * Down;
		if (Stays < Line)
		{
			--Line;
			return true;
		}
		Slid.View = View * Down;
		Line = Stays;
		const bool bMoved = FirstView < View;
		View = std::max(View - 1, FirstView);
		return bMoved;
	}

	bool FStoryArchive::GoOn()
	{
		const FArchiveCell* Cell = Chosen();
		if (Cell == nullptr || Cell->bEnds || !IsOpen(*Cell))
		{
			bToEnd = false;
		}
		if (!bToEnd)
		{
			return false;
		}
		do
		{
			if (!GoDown())
			{
				return false;
			}
			Cell = Chosen();
		}
		while (Cell == nullptr);
		return IsOpen(*Cell);
	}

	void FStoryArchive::PutBack()
	{
		Column = Line = 0;
		View = FirstView;
		Slid = {};
	}

	void FStoryArchive::Slide()
	{
		Slid.Across = Nearer(Slid.Across, Column * Across);
		Slid.Down = Nearer(Slid.Down, Line * Down);
		Slid.View = Nearer(Slid.View, View * Down);
	}
}

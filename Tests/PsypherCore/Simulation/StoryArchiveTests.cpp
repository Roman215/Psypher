#include "Simulation/Story/GameSave.h"
#include "Simulation/Story/StoryArchive.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <set>
#include <tuple>

using namespace Psypher;

namespace
{
	FStoryArchive AllOpen()
	{
		FStoryArchive Archive;
		Archive.bAllOpen = true;
		return Archive;
	}
}

TEST_CASE("The archive's table has each scene once by the books, and the same ones in the order of time", "[Simulation][Archive]")
{
	using FScene = std::tuple<int32, int32, int32, int32>;
	const auto Scenes = [](bool bByTime)
	{
		std::set<FScene> Seen;
		int32 Before = -1;
		for (const FArchiveCell& Cell : FStoryArchive::Cells(bByTime))
		{
			const int32 Place = Cell.Row * FStoryArchive::Columns + Cell.Column;
			INFO("row " << int32{Cell.Row} << ", column " << int32{Cell.Column});
			CHECK(Before < Place);
			Before = Place;
			CHECK(Cell.Row < FStoryArchive::Rows(bByTime));
			CHECK(Cell.Column < FStoryArchive::Columns);
			CHECK(Cell.Book <= 6);
			CHECK(0 <= Cell.Name);
			if (!bByTime && Cell.Book < 5) { CHECK(Cell.Book == Cell.Column); }
			if (bByTime) { CHECK(Cell.Flag == -1); }
			Seen.insert({Cell.Book, Cell.Part, Cell.Name, Cell.Picture});
		}
		return Seen;
	};
	const std::set<FScene> ByBooks = Scenes(false), ByTime = Scenes(true);
	CHECK(std::ranges::includes(ByBooks, ByTime));
	CHECK(FStoryArchive::Cells(false).size() == 210);
	CHECK(FStoryArchive::Cells(true).size() == 168);
}

TEST_CASE("A scene of a book is open once its story has been told so far, one past the stories by the game's flag", "[Simulation][Archive]")
{
	FStoryArchive Archive;
	const auto Open = [&]
	{
		return std::ranges::count_if(FStoryArchive::Cells(false), [&](const FArchiveCell& Cell) { return Archive.IsOpen(Cell); });
	};
	CHECK(Open() == 0);
	const FArchiveCell* First = Archive.At(0, 0);
	for (int32 Row = 1; First == nullptr; ++Row) { First = Archive.At(Row, 0); }
	Archive.Told[0] = {First->Chapter(), First->Act() - 1};
	CHECK_FALSE(Archive.IsOpen(*First));
	Archive.Told[0] = {First->Chapter(), First->Act()};
	CHECK(Archive.IsOpen(*First));
	for (const FArchiveCell& Cell : FStoryArchive::Cells(false))
	{
		CHECK(Archive.IsOpen(Cell) == (Cell.Flag < 0 && Cell.Column == 0 && Cell.Chapter() == First->Chapter() && Cell.Act() <= First->Act()));
	}
	// Each book through its last chapter: what is left is past the stories.
	Archive.Told.fill({7, 6});
	const auto Late = std::ranges::count_if(FStoryArchive::Cells(false), [](const FArchiveCell& Cell) { return 0 <= Cell.Flag; });
	CHECK(0 < Late);
	CHECK(Open() == 210 - Late);
	for (const FArchiveCell& Cell : FStoryArchive::Cells(false))
	{
		if (0 <= Cell.Flag)
		{
			Archive.Flags.set(static_cast<std::size_t>(Cell.Flag));
			CHECK(Archive.IsOpen(Cell));
		}
	}
	CHECK(Open() == 210);
	// Those flags are the whole roll's, the last battles' scenes and the endings'; with them both orders are there.
	CHECK(Archive.HasBothOrders());
	Archive.Flags.reset(GameFlag::WholeRollSeen);
	CHECK_FALSE(Archive.HasBothOrders());
}

TEST_CASE("The archive's cursor goes down to its line and the view under it, and stands closer to the edges at the table's ends", "[Simulation][Archive]")
{
	FStoryArchive Archive = AllOpen();
	CHECK(Archive.Row() == 0);
	CHECK_FALSE(Archive.GoUp());
	CHECK_FALSE(Archive.GoAcross(-1));
	for (int32 Moves = 1; Moves <= 9; ++Moves)
	{
		CHECK(Archive.GoDown());
		CHECK(Archive.ChosenLine() == Moves);
		CHECK(Archive.ViewRow() == -2);
	}
	CHECK(Archive.GoDown());
	CHECK(Archive.ChosenLine() == 9);
	CHECK(Archive.ViewRow() == -1);
	CHECK(Archive.Row() == 10);
	// The view is shown on its way there, half of what is left at a time.
	CHECK(Archive.Shown().View == -60);
	Archive.Slide();
	CHECK(Archive.Shown().View == -45);
	Archive.Slide();
	CHECK(Archive.Shown().View == -38);
	for (int32 Frames = 0; Frames < 12; ++Frames) { Archive.Slide(); }
	CHECK(Archive.Shown().View == -30);
	CHECK(Archive.Shown().Down == 270);

	while (Archive.GoDown()) {}
	CHECK(Archive.ViewRow() == FStoryArchive::Rows(false) - 13);
	CHECK(Archive.ChosenLine() == 12);
	// Up again to the third line, then the view with it; at the top to the first.
	for (int32 Up = 11; 3 <= Up; --Up)
	{
		CHECK(Archive.GoUp());
		CHECK(Archive.ChosenLine() == Up);
	}
	const int32 View = Archive.ViewRow();
	CHECK(Archive.GoUp());
	CHECK(Archive.ChosenLine() == 3);
	CHECK(Archive.ViewRow() == View - 1);
	while (Archive.GoUp()) {}
	CHECK(Archive.Row() == 0);

	for (int32 Column = 1; Column < FStoryArchive::Columns; ++Column)
	{
		CHECK(Archive.GoAcross(1));
		CHECK(Archive.ChosenColumn() == Column);
	}
	CHECK_FALSE(Archive.GoAcross(1));
	// The order may change without the place, and closed without a scene it begins anew.
	Archive.ChangeOrder();
	CHECK(Archive.ChosenColumn() == 4);
	Archive.PutBack();
	CHECK(Archive.ChosenColumn() == 0);
	CHECK(Archive.ByTime());
	CHECK(Archive.Shown().View == -60);
}

TEST_CASE("Played to the end a book goes on from scene to scene, down its column to the last that is open", "[Simulation][Archive]")
{
	for (const bool bByTime : {false, true})
	{
		for (int32 Column = 0; Column < FStoryArchive::Columns; ++Column)
		{
			FStoryArchive Archive = AllOpen();
			if (bByTime) { Archive.ChangeOrder(); }
			for (int32 Moves = 0; Moves < Column; ++Moves) { Archive.GoAcross(1); }
			while (Archive.Chosen() == nullptr && Archive.GoDown()) {}
			if (Archive.Chosen() == nullptr) { continue; }
			INFO((bByTime ? "by time, column " : "by the books, column ") << Column);
			Archive.bToEnd = true;
			int32 Scenes = 1;
			while (Archive.GoOn())
			{
				++Scenes;
				REQUIRE(Archive.Chosen() != nullptr);
				CHECK(Archive.Chosen()->Part != FStoryArchive::StaffRoll);
			}
			// It stands on the last one, which ends it.
			REQUIRE(Archive.Chosen() != nullptr);
			CHECK(Archive.Chosen()->bEnds);
			CHECK_FALSE(Archive.bToEnd);
			CHECK(10 < Scenes);
		}
	}
	// Up to where the story has been told.
	FStoryArchive Archive;
	Archive.Told[2] = {2, 3};
	Archive.GoAcross(1);
	Archive.GoAcross(1);
	while (Archive.Chosen() == nullptr) { REQUIRE(Archive.GoDown()); }
	Archive.bToEnd = true;
	const FArchiveCell* Last = Archive.Chosen();
	while (Archive.GoOn()) { Last = Archive.Chosen(); }
	CHECK(FStoryTold{Last->Chapter(), Last->Act()} <= Archive.Told[2]);
	CHECK(Archive.Told[2] < FStoryTold{Archive.Chosen()->Chapter(), Archive.Chosen()->Act()});
	// One scene alone goes nowhere.
	Archive.bToEnd = false;
	const int32 Row = Archive.Row();
	CHECK_FALSE(Archive.GoOn());
	CHECK(Archive.Row() == Row);
}

TEST_CASE("A book is told on by its scenes and never back", "[Simulation][Archive]")
{
	FStory Story;
	CHECK(Story.Told() == FStoryTold{});
	Story.Tell({0, 4});
	CHECK(Story.Told() == FStoryTold{0, 4});
	Story.Tell({1, 1});
	CHECK(Story.Told() == FStoryTold{1, 1});
	Story.Tell({1, 5});
	Story.Tell({1, 3});
	CHECK(Story.Told() == FStoryTold{1, 5});
	Story.Tell({0, 2});
	CHECK(Story.Told() == FStoryTold{1, 5});
}

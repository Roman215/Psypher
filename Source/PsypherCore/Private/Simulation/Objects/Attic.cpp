#include "Simulation/Objects/Attic.h"

#include <algorithm>
#include <iterator>

namespace Psypher
{
	int32 PlaceLine(int32 StageNumber)
	{
		struct FRun
		{
			int32 First, Last, Line;
		};
		// The four of a round's, their dark or burnt forms, the towns and the castles.
		constexpr FRun Runs[] = {{1, 4, 0x3AC}, {5, 8, 0x3B1}, {10, 19, 0x3B5}, {20, 20, 0x3C9}, {31, 31, 0x3BF}, {33, 33, 0x3C0},
			{36, 36, 0x3C1}, {37, 37, 0x3C2}, {40, 45, 0x3C3}, {51, 54, 0x3AC}, {55, 58, 0x3B1}, {100, 100, 0x3CA}, {101, 101, 0x3B0}};
		const FRun* Run = std::ranges::find_if(Runs,
			[StageNumber](const FRun& Each) { return Each.First <= StageNumber && StageNumber <= Each.Last; });
		return Run != std::end(Runs) ? Run->Line + StageNumber - Run->First : -1;
	}

	std::vector<float> MakeRoom(std::span<const FLyingBook> Row, std::size_t PutDown, float Left, float Right)
	{
		const FLyingBook& Put = Row[PutDown];
		const int32 Count = static_cast<int32>(Row.size()), Own = static_cast<int32>(PutDown);
		std::vector<float> Places;
		// Those from one on down pushed to the left, and those from another on up to the right.
		const auto Push = [&](int32 Below, int32 Above)
		{
			Places.clear();
			for (const FLyingBook& Book : Row)
			{
				Places.push_back(Book.Across);
			}
			float Edge = Put.Across - Put.Leftward();
			for (int32 At = Below; 0 <= At; --At)
			{
				if (At != Own)
				{
					const FLyingBook& Book = Row[static_cast<std::size_t>(At)];
					float& Place = Places[static_cast<std::size_t>(At)];
					Edge -= Book.Rightward();
					Place = std::min(Place, Edge);
					Edge -= Book.Leftward();
				}
			}
			Edge = Put.Across + Put.Rightward();
			for (int32 At = Above; 0 <= At && At < Count; ++At)
			{
				if (At != Own)
				{
					const FLyingBook& Book = Row[static_cast<std::size_t>(At)];
					float& Place = Places[static_cast<std::size_t>(At)];
					Edge += Book.Leftward();
					Place = std::max(Place, Edge);
					Edge += Book.Rightward();
				}
			}
		};
		Push(Own - 1, Own + 1);
		// Past a side of the floor, the neighbour on that side goes over to the other.
		if (Places.front() - Row.front().Leftward() < Left)
		{
			Push(Own - 2, Own - 1);
		}
		if (Right < Places.back() + Row.back().Rightward())
		{
			Push(Own + 1, Own + 2);
		}
		return Places;
	}

	bool FAttic::InOrder(int32 Book) const { return std::ranges::find(Order, Book) != Order.end(); }
}

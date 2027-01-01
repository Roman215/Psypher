#include "Simulation/Interface/ScreenWipe.h"

#include <array>

namespace Psypher
{
	void FScreenWipe::Clear()
	{
		Picture.Restart(-1, 1.0f);
		Asked = Way = EWay::None;
	}

	void FScreenWipe::Step()
	{
		constexpr std::array<int32, 7> Pictures{-1, 934, 935, 934, 935, 936, 937};
		if (Way == EWay::None)
		{
			if (Asked == EWay::None)
			{
				return;
			}
			bOver = false;
			Way = Asked;
			Picture.Restart(Pictures[static_cast<std::size_t>(Way)], 1.0f);
			bMirrored = Way == EWay::InByRight || Way == EWay::OutByRight;
		}
		if (Picture.Marked())
		{
			bOver = true;
			Asked = Way = EWay::None;
		}
	}
}

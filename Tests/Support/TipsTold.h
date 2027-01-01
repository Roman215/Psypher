#pragma once

#include "Simulation/Player/RefinedPlayer.h"

#include <cstddef>

namespace Psypher::Tests
{
	/** The save's bit of tip 0; the lessons' come before. */
	constexpr std::size_t FirstTipTold = 32;

	/** A save that has met every tip, as a walk that is not about them needs: on a new save the first rosemile, butterfly,
	 * status or knockout holds the stage under its tip until it is closed. The chapter's aim is still told each round. */
	inline void TellEveryTip(FRefinedPlayer& Player)
	{
		constexpr std::size_t Tips = 32;
		for (std::size_t Bit = FirstTipTold; Bit < FirstTipTold + Tips; ++Bit)
		{
			Player.Progress.TutorialsDone.set(Bit);
		}
	}

	/** One tip as not yet met. */
	inline void ForgetTip(FRefinedPlayer& Player, int32 Number)
	{
		Player.Progress.TutorialsDone.reset(FirstTipTold + static_cast<std::size_t>(Number));
	}

	inline bool ToldTip(const FRefinedPlayer& Player, int32 Number)
	{
		return Player.Progress.TutorialsDone.test(FirstTipTold + static_cast<std::size_t>(Number));
	}
}

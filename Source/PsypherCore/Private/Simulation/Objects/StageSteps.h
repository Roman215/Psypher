#pragma once

#include "Foundation/Types.h"

/** The stage manager's steps: the stage played, an exit's question up, the round changed, the stage changed, a menu up. */
namespace Psypher::StageStep
{
	constexpr uint16 Play = 2, Question = 3, RoundChange = 4, StageChange = 5, MenuUp = 6;
	/** A change's own: the screen closing over the stage, closed. */
	constexpr uint16 Closing = 0, Dark = 1;
}

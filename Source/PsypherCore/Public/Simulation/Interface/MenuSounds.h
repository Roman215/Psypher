#pragma once

#include "Foundation/Types.h"

/** The sounds the interface plays of itself, beside those of its pictures' own timelines. */
namespace Psypher::MenuSound
{
	/** A cursor moved, a choice taken, a step back, and what may not be done. */
	constexpr int32 Cursor = 333, Decided = 334, Cancelled = 335, Refused = 337;
	/** The item ring turned by one; another ring, or another page of the bag, brought up. */
	constexpr int32 RingTurns = 336, RingChanges = 340;
	/** Gold handed over, either way. */
	constexpr int32 Paid = 346;
	/** The main gauge's alarm while few hit points are left. */
	constexpr int32 FewHitPoints = 352;
	/** The next of her item boxes shown; the cursor over to the box, or back to the bag. */
	constexpr int32 NextBox = 100807, CrossesOver = 100823;
	/** The mixing's panel open. */
	constexpr int32 MixingOpens = 100827;
	/** Two worn accessories about to change places; the story's archive shown in its other order. */
	constexpr int32 ChangesPlaces = 100857;
	/** An exit with a light at it taken. */
	constexpr int32 LitExit = 100858;
	/** The map of the check points brought up. */
	constexpr int32 CheckPointsOpen = 100805;
	/** Another chapter chosen on the world map. */
	constexpr int32 ChapterChosen = 100723;
	/** The skill menu brought up; an entry of it held apart to be sorted, or a saved game about to be deleted. */
	constexpr int32 SkillMenuOpens = 100693, HeldApart = 357;
}

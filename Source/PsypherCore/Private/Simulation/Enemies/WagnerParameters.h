#pragma once

#include <cstddef>

namespace Psypher::WagnerParameter
{
	/** Wagner, the fire dragon: its parameters. */
	constexpr std::size_t IdleFrames = 0x1431;
	constexpr std::size_t MoveSpeed = 0x1432, MoveGain = 0x1433, MoveSlowing = 0x1434;
	/** Its short step's speed; its bite's speed; its upper's speed and slowing. */
	constexpr std::size_t ShortStepSpeed = 0x1435, BiteSpeed = 0x1436, UpperSpeed = 0x1437, UpperSlowing = 0x1438;
	/** Its tackle: its speed setting off, and as it skims the ground. */
	constexpr std::size_t TackleStartSpeed = 0x143B, TackleStaySpeed = 0x143C;
	/** Its combo's animation pace. */
	constexpr std::size_t ComboPace = 0x143D;
	/** Its fire breath: its speed and gain, its least and most frames, the frames between its flames and between the
	 * elementals it breathes out. */
	constexpr std::size_t BreathSpeed = 0x143E, BreathGain = 0x143F, BreathLeast = 0x1440, BreathMost = 0x1441,
		BreathFlameEvery = 0x1442, BreathElementalEvery = 0x1443;
	/** The frames between its fire rain's drops. */
	constexpr std::size_t FireRainEvery = 0x1444;
	/** The frames between the elementals its tornado sends out, and its row of tornadoes'. */
	constexpr std::size_t TornadoElementalEvery = 0x1445, RowElementalEvery = 0x1446;
	/** Its fireballs: their count, how far ahead the first falls, and the gap to each next (least, most). */
	constexpr std::size_t FireballCount = 0x1447, FireballAhead = 0x1448, FireballLeastApart = 0x1449,
		FireballMostApart = 0x144A;
	/** Its tackle about the stage: its speed and gain, its slowing as it turns, and how near its target it dives in. */
	constexpr std::size_t CirclingSpeed = 0x144B, CirclingGain = 0x144C, CirclingTurnSlowing = 0x144D,
		CirclingDiveFrom = 0x144E;
	constexpr std::size_t RangeNearest = 0x144F, RangeShort = 0x1450, RangeMiddle = 0x1451, RangeLong = 0x1452;
	/** The height it flies at. */
	constexpr std::size_t FlyHeight = 0x1455;
	/** Its row of tornadoes: how many pairs, and how far apart. */
	constexpr std::size_t RowPairs = 0x1456, RowApart = 0x1457;
}

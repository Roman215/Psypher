#pragma once

#include <cstddef>

namespace Psypher::BeastParameter
{
	/** The frames it waits after an action, and its nearest, short, middle and long ranges. */
	constexpr std::size_t IdleFrames = 0x1556, Ranges = 0x1557;
	/** The same of its heads. */
	constexpr std::size_t HeadIdleFrames = 0x155B, HeadRanges = 0x155C;
	/** How far above it a target stands over its heads. */
	constexpr std::size_t OverHeads = 0x1560;
	/** A head's fall: the seconds before it, and its gravity. */
	constexpr std::size_t HeadFallWait = 0x1561, HeadFallGravity = 0x1562;
	/** Its left hand: the pace it is raised at; the dust where it (or the Beast) comes down: its wait, its width. */
	constexpr std::size_t LeftHandPace = 0x1563, DustWait = 0x1564, DustWidth = 0x1565;
	/** Its right hand: the pace it is raised at; its whirlwind: how far ahead, its height. */
	constexpr std::size_t RightHandPace = 0x1566, WhirlwindAhead = 0x1567, WhirlwindHeight = 0x1568;
	/** Its leap: its frames, its gravity, the frames before another. */
	constexpr std::size_t LeapFrames = 0x1569, LeapGravity = 0x156B, LeapWait = 0x156E;
	/** Its great blow: the frames of its pose the view shakes at and its end comes at, the frames before another. */
	constexpr std::size_t BlowShakesAt = 0x1571, BlowEndsAt = 0x1572, BlowWait = 0x1574;
	/** A fireball's speed in flight, and along the ground. */
	constexpr std::size_t FireballSpeed = 0x1575, FireballRolls = 0x1576;
	/** The frame of its mouth's a second shot leaves it at: a fireball, a ring of fire, a block of ice. */
	constexpr std::size_t SecondFireball = 0x1577, SecondRing = 0x1579, SecondBlock = 0x157D;
	/** How far past where the head looks its great fireball burns. */
	constexpr std::size_t GreatFireAhead = 0x1578;
	/** A block of ice's shards: their speeds (back, on) and their gravity. */
	constexpr std::size_t ShardBack = 0x157A, ShardOn = 0x157B, ShardGravity = 0x157C;
	/** Its mines: the frames they take, how far apart, the frames between them, and how many (its gauge spent: the last). */
	constexpr std::size_t MineFrames = 0x157E, MinesApart = 0x157F, MineWait = 0x1580, Mines = 0x1581, LastMines = 0x1582;
	/** The frames its pillar of ice takes, and its breath of poison. */
	constexpr std::size_t PillarFrames = 0x1583, PoisonBreathFrames = 0x1584;
	/** Its stream of poison: the frames it holds still (its gauge spent: the last), the degrees it turns back by, and how
	 * fast it turns (the same). */
	constexpr std::size_t StreamFrames = 0x1585, LastStreamFrames = 0x1586, StreamTurn = 0x1587;
	constexpr std::size_t StreamRate = 0x1588, LastStreamRate = 0x1589;
	/** How high its blow's mist hangs. */
	constexpr std::size_t MistHeight = 0x158A;
	/** The frames before its needles come out. */
	constexpr std::size_t NeedlesWait = 0x158B;
}

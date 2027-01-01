#pragma once

#include <cstddef>

namespace Psypher::MageParameter
{
	/** SORCERER.*: the mages' ranges, the mage's (M) and the sorsal's (S) idle, their paces, their flying height. */
	constexpr std::size_t RangeNearest = 0xE85, RangeShort = 0xE86, RangeMiddle = 0xE87, RangeLong = 0xE88;
	constexpr std::size_t MageIdle = 0xE8B, SorsalIdle = 0xE8C;
	constexpr std::size_t MoveSpeed = 0xE8D, MoveGain = 0xE8E, MoveSlowing = 0xE8F;
	constexpr std::size_t DashSpeed = 0xE90, DashGain = 0xE91, DashSlowing = 0xE92, DashFrom = 0xE93;
	constexpr std::size_t FlyHeight = 0xE94, FlyHeightSpread = 0xE95;
	/** The frames a sword waits at its point, and how far across it looks for a target. */
	constexpr std::size_t SwordWait = 0xE96, SwordSearchRange = 0xE97;
	/** The sorsal's spells: their frames, chant frames, pairs and angles; the swords' distance and interval. */
	constexpr std::size_t SorsalFireFrames = 0xE98, SorsalFireChant = 0xE99, SorsalFirePairs = 0xE9A;
	constexpr std::size_t SorsalFireAngle = 0xE9B;
	constexpr std::size_t SorsalIceFrames = 0xE9C, SorsalIceChant = 0xE9D, SorsalIcePairs = 0xE9E;
	constexpr std::size_t SorsalIceAngle = 0xE9F;
	constexpr std::size_t SwordFrames = 0xEA0, SwordChant = 0xEA1, SwordDistance = 0xEA2, SwordPairs = 0xEA3;
	constexpr std::size_t SwordAngle = 0xEA4, SwordInterval = 0xEA5;
	/** The mage's spells. */
	constexpr std::size_t MageFireFrames = 0xEA6, MageFireChant = 0xEA7, MageFirePairs = 0xEA8;
	constexpr std::size_t MageFireAngle = 0xEA9;
	constexpr std::size_t MageIceFrames = 0xEAA, MageIcePairs = 0xEAC, MageIceAngle = 0xEAD;
	/** The frog curse: how far ahead it is loosed, its frames. */
	constexpr std::size_t CurseAhead = 0xEAE, CurseFrames = 0xEAF;
	/** The poison blast: its frames, how far ahead its row starts, its bursts, the frames and distance between them, the
	 * most a floor may step between them, and their first scale and its growth. */
	constexpr std::size_t BlastFrames = 0xEB0, BlastAhead = 0xEB1, BlastCount = 0xEB2, BlastEvery = 0xEB3;
	constexpr std::size_t BlastApart = 0xEB4, BlastStep = 0xEB5, BlastScale = 0xEB6, BlastGrowth = 0xEB7;
}

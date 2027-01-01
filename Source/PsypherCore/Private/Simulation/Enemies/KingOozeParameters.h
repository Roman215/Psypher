#pragma once

#include <cstddef>

namespace Psypher::KingOozeParameter
{
	/** The King Ooze's parameters (a value for each size in a row where it names three). */
	constexpr std::size_t IdleFrames = 0xD19;
	constexpr std::size_t MoveSpeed = 0xD1C;
	constexpr std::size_t LeapAhead = 0xD1D, LeapFrames = 0xD1E, LeapGravity = 0xD21;
	constexpr std::size_t BoundGravity = 0xD22, BoundSpeeds = 0xD25, BoundCount = 0xD2B;
	constexpr std::size_t RollSpeed = 0xD2E, RollGain = 0xD2F, BiteSpeed = 0xD30, BiteSlowing = 0xD31;
	constexpr std::size_t BiteRollLeast = 0xD32, BiteRollMost = 0xD33, SwallowRollLeast = 0xD3A, SwallowRollMost = 0xD3B;
	constexpr std::size_t SplashStep = 0xD38, HoldFrames = 0xD39;
	constexpr std::size_t DivideShare = 0xD3D, OozesMost = 0xD3E, AbsorbMost = 0xD3F, HealShare = 0xD41;
	constexpr std::size_t RushSpeed = 0xD42, RushSlowing = 0xD43, GrabRate = 0xD44, PunchRate = 0xD45;
	constexpr std::size_t ReboundSpeed = 0xD46, ReboundDrag = 0xD48, ReboundCount = 0xD49, ReboundShare = 0xD4A,
		ReboundGravity = 0xD4B;
	constexpr std::size_t RangeNearest = 0xD4E, RangeShort = 0xD4F, RangeMiddle = 0xD50, RangeLong = 0xD51;
	constexpr std::size_t FarHeight = 0xD52, LimitHeight = 0xD53;
}

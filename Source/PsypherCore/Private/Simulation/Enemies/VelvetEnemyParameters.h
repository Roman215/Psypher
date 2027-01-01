#pragma once

#include <cstddef>

namespace Psypher::VelvetEnemyParameter
{
	/** Velvet fought as an enemy: her parameters. */
	constexpr std::size_t IdleFrames = 0x11D9, LongIdleFrames = 0x11DA;
	constexpr std::size_t MoveSpeed = 0x11DB, MoveGain = 0x11DC, MoveSlowing = 0x11DD;
	constexpr std::size_t DashSpeed = 0x11DE, DashSlowing = 0x11DF;
	constexpr std::size_t ItemShare = 0x11E0;
	constexpr std::size_t AbsorbStartCount = 0x11E2, AbsorbStayCount = 0x11E3;
	constexpr std::size_t ChainJumpPace = 0x11E4, ChainJumpShare = 0x11E5, ChainJumpInterval = 0x11E6,
		ChainJumpMost = 0x11E7, LeapAcross = 0x11E8, LeapUp = 0x11E9, AirLeapAcross = 0x11EA, AirLeapUp = 0x11EB,
		ChainSwing = 0x11EC, ChainEndAcross = 0x11ED, ChainEndUp = 0x11EE;
	constexpr std::size_t SecondSpeed = 0x11EF, SecondSlowing = 0x11F0, ThirdSpeed = 0x11F1, ThirdSlowing = 0x11F2;
	/** The four strikes in the air: each a speed and its slowing. */
	constexpr std::size_t AirStrikes = 0x11F3;
	constexpr std::size_t DashStartSlowing = 0x11FB, DashWait = 0x11FC, DashStrikeSpeed = 0x11FD,
		DashStrikeSlowing = 0x11FE, DashEndAcross = 0x11FF, DashEndUp = 0x1200, DashEndSlowing = 0x1201;
	constexpr std::size_t UpperAcross = 0x1202, UpperUp = 0x1203;
	constexpr std::size_t SlideSpeed = 0x1204, SlideSlowing = 0x1205;
	constexpr std::size_t HoldStart = 0x1206, HoldStrikes = 0x1207, HoldPace = 0x1208, HoldPause = 0x1209;
	constexpr std::size_t ChargeFrames = 0x120A;
	constexpr std::size_t SkillShare = 0x120B, SkillIntervalShort = 0x120C, SkillIntervalLong = 0x120D;
	constexpr std::size_t TornadoCost = 0x120E, TornadoRise = 0x120F;
	constexpr std::size_t DrillCost = 0x1210, DrillPreSpeed = 0x1211, DrillSpeed = 0x1212, DrillFrames = 0x1213,
		DrillSlowing = 0x1214;
	constexpr std::size_t RoadCost = 0x1215, RoadHalf = 0x1216, RoadEvery = 0x1217, RoadApart = 0x1218,
		RoadStep = 0x1219;
	constexpr std::size_t PillarCost = 0x121A, PillarBaseStep = 0x121B, PillarAirRise = 0x121C, PillarAirHalf = 0x121D,
		PillarAirEvery = 0x121E, PillarCount = 0x121F, PillarEvery = 0x1220, PillarApart = 0x1221, PillarStep = 0x1222;
	constexpr std::size_t CircleSmallCost = 0x1223, CircleLargeCost = 0x1224, CircleLargeChant = 0x1225;
	constexpr std::size_t LostArtsCost = 0x1226, LostArtsChant = 0x1227;
	constexpr std::size_t GroundChainCost = 0x1228, GroundChainChant = 0x1229, GroundChainFrames = 0x122A,
		GroundChainHalf = 0x122B, GroundChainEvery = 0x122C, GroundChainApart = 0x122D, GroundChainStep = 0x122E;
	constexpr std::size_t RangeNearest = 0x122F, RangeShort = 0x1230, RangeMiddle = 0x1231, RangeLong = 0x1232;
	constexpr std::size_t FarHeight = 0x1233, LimitHeight = 0x1234;
}

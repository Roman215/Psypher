#pragma once

#include <cstddef>

namespace Psypher::BoltergeistParameter
{
	/** The boltergeist's parameters, its ring's among them (a row by the ring's kind where it names five). */
	constexpr std::size_t IdleFrames = 0x1260;
	constexpr std::size_t MoveSpeed = 0x1261, MoveGain = 0x1262, MoveSlowing = 0x1263, FlyHeight = 0x1264;
	constexpr std::size_t CreepsMost = 0x1265;
	constexpr std::size_t UpperTentacleFrames = 0x1266, SideTentacleFrames = 0x1267, LowerTentacleFrames = 0x1268,
		FrontTentacleFrames = 0x1269;
	constexpr std::size_t MaggotShare = 0x126A, MaggotInterval = 0x126B, MaggotFrames = 0x126C, MaggotEvery = 0x126D;
	constexpr std::size_t WarpWait = 0x126E;
	constexpr std::size_t RangeNearest = 0x126F, RangeShort = 0x1270, RangeMiddle = 0x1271, RangeLong = 0x1272;
	constexpr std::size_t FarHeight = 0x1273, LimitHeight = 0x1274;
	constexpr std::size_t RingShare = 0x1275, RingDamageRate = 0x1276;
	constexpr std::size_t GhoulCount = 0x1277, GhoulInterval = 0x1278, GhoulLife = 0x1279, GhoulShotWait = 0x127A,
		GhoulShotEvery = 0x127B;
	constexpr std::size_t SickleCount = 0x127C, SickleInterval = 0x127D, SickleLife = 0x127E, SickleShotWait = 0x127F,
		SickleShotEvery = 0x1280, SickleBounces = 0x1281, SickleBounceAcross = 0x1282, SickleBounceUp = 0x1283;
	constexpr std::size_t DragonShare = 0x1284, DragonCount = 0x1285, DragonInterval = 0x1286, DragonLife = 0x1287,
		DragonShotWait = 0x1288, DragonShotEvery = 0x1289;
	constexpr std::size_t SpearShare = 0x128A, SpearCount = 0x128B, SpearInterval = 0x128C, SpearLife = 0x128D,
		SpearShotWait = 0x128E, SpearShotEvery = 0x128F, SpearRoofWait = 0x1290, SpearSpread = 0x1291;
	constexpr std::size_t CandleShare = 0x1292, CandleCount = 0x1293, CandleInterval = 0x1294, CandleLife = 0x1295,
		CandleShotWait = 0x1296, CandleShotFrames = 0x1297, CandleShotLeast = 0x1298, CandleShotMost = 0x1299;
	constexpr std::size_t AppearRadius = 0x129A, IdleRadius = 0x129B, IdleTurn = 0x129C, RadiusStep = 0x129D;
	constexpr std::size_t SmallFrames = 0x129E, SmallRadius = 0x129F, SmallTurn = 0x12A0;
	constexpr std::size_t MiddleFrames = 0x12A1, MiddleTurn = 0x12A2, MiddleRadius = 0x12A3;
	constexpr std::size_t LargeFrames = 0x12A4, LargeRadius = 0x12A5, LargeTurn = 0x12A6;
	constexpr std::size_t SpecialFramesSmall = 0x12A7, SpecialFramesLarge = 0x12A8, AnchorFramesSmall = 0x12A9,
		AnchorFramesLarge = 0x12AA;
	constexpr std::size_t SmallActWait = 0x12AB, MiddleActWait = 0x12AC, LargeActWait = 0x12AD,
		SmallAnchorWait = 0x12AE, LargeAnchorWait = 0x12AF;
	constexpr std::size_t Perspective = 0x12B0;
}

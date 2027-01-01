#pragma once

#include <cstddef>

namespace Psypher::MercedesEnemyParameter
{
	/** Mercedes fought as an enemy: her parameters (on the ground, and aloft as F_). */
	constexpr std::size_t IdleFrames = 0x1351, AloftIdleFrames = 0x1352;
	constexpr std::size_t MoveSpeed = 0x1353, MoveGain = 0x1354, MoveSlowing = 0x1355;
	constexpr std::size_t DashSpeed = 0x1356, DashSlowing = 0x1357;
	constexpr std::size_t AbsorbStartCount = 0x1359, AbsorbStayCount = 0x135A;
	/** Her skills' wait after and phozons spent, the small ones' and the large ones'. */
	constexpr std::size_t SkillIntervalSmall = 0x135B, SkillIntervalLarge = 0x135C, SkillCostSmall = 0x135D,
		SkillCostLarge = 0x135E;
	constexpr std::size_t SlideSpeed = 0x135F, SlideSlowing = 0x1360;
	constexpr std::size_t BoltEnergy = 0x1361, BoltPace = 0x1362, BoltFrames = 0x1363, BoltScatter = 0x1364;
	constexpr std::size_t PowerEnergy = 0x1365, PowerDrawPace = 0x1366, PowerKick = 0x1367, PowerKickSlowing = 0x1368;
	constexpr std::size_t SpreadEnergy = 0x1369, SpreadDrawPace = 0x136A, SpreadPairs = 0x136B, SpreadAngle = 0x136C,
		SpreadEvery = 0x136D;
	constexpr std::size_t BurstEnergy = 0x136E, BurstDrawPace = 0x136F, BurstKick = 0x1370, BurstKickSlowing = 0x1371,
		BurstShards = 0x1372, BurstShardScale = 0x1373;
	constexpr std::size_t HunterEnergy = 0x1374, HunterDrawPace = 0x1375, HunterPairs = 0x1376, HunterAngle = 0x1377,
		HunterEvery = 0x1378, HunterWait = 0x1379, HunterTurn = 0x137A;
	constexpr std::size_t BigHunterEnergy = 0x137B, BigHunterDrawPace = 0x137C, BigHunterKick = 0x137D,
		BigHunterKickSlowing = 0x137E, BigHunterWait = 0x137F, BigHunterTurn = 0x1380;
	constexpr std::size_t StreamEnergy = 0x1381, StreamDrawPace = 0x1382, StreamFlames = 0x1383, StreamTurnsFrom = 0x1384,
		StreamEvery = 0x1385, StreamApart = 0x1386, StreamScale = 0x1387, StreamGrowth = 0x1388, StreamTurn = 0x1389;
	constexpr std::size_t BlazeEnergy = 0x138A, BlazeDrawPace = 0x138B, BlazePace = 0x138C, BlazeFrames = 0x138D,
		BlazeFlames = 0x138E, BlazeApart = 0x1390, BlazeScale = 0x1391, BlazeGrowth = 0x1392;
	constexpr std::size_t LaserEnergy = 0x1393, LaserDrawPace = 0x1394, BigLaserEnergy = 0x1395,
		BigLaserDrawPace = 0x1396;
	/** The small grenade's and the large one's: its energy, the draw's pace, its scale, her kick back, and its
	 * explosions (their count, the frames and distance between them, the floor's step, their first scale and what each
	 * loses). */
	constexpr std::size_t GrenadeEnergy = 0x1397, GrenadeDrawPace = 0x1398, GrenadeScale = 0x1399, GrenadeKick = 0x139A,
		GrenadeKickSlowing = 0x139B, GrenadeBlasts = 0x139C, GrenadeBlastEvery = 0x139D, GrenadeBlastApart = 0x139E,
		GrenadeBlastStep = 0x139F, GrenadeBlastScale = 0x13A0, GrenadeBlastShrink = 0x13A1;
	constexpr std::size_t BigGrenadeEnergy = 0x13A2, BigGrenadePace = 0x13A4, BigGrenadeScale = 0x13A5,
		BigGrenadeKick = 0x13A6, BigGrenadeKickSlowing = 0x13A7, BigGrenadeBlasts = 0x13A8, BigGrenadeBlastEvery = 0x13A9,
		BigGrenadeBlastApart = 0x13AA, BigGrenadeBlastStep = 0x13AB, BigGrenadeBlastScale = 0x13AC,
		BigGrenadeBlastShrink = 0x13AD;
	constexpr std::size_t CallFrom = 0x13AE, CallEvery = 0x13AF, CallMost = 0x13B0;
	constexpr std::size_t RangeNearest = 0x13B1, RangeShort = 0x13B2, RangeMiddle = 0x13B3, RangeLong = 0x13B4;
	constexpr std::size_t FarHeight = 0x13B5, LimitHeight = 0x13B6;
	constexpr std::size_t FlightHeight = 0x13B7, AloftMoveSpeed = 0x13B8, AloftMoveGain = 0x13B9,
		AloftMoveSlowing = 0x13BA, AloftRunSpeed = 0x13BB, AloftRunGain = 0x13BC, AloftRunSlowing = 0x13BD,
		PowderEvery = 0x13BE;
}

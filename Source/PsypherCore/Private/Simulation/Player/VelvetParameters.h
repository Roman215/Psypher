#pragma once

#include <cstddef>

/** The Refined parameters Velvet's class reads (the data's `VELBET.*`), by their index in the game's table. */
namespace Psypher::VelvetParameter
{
	/** The up attack: the frames before it may dive; its gravity rising; its launch across on the ground and in the air
	 * (toward the facing, and with the stick neutral or away); its steering's gain and its speed's limit across, rising
	 * and falling; its rise on the ground and in the air; the frames before its stronger strike; the frames it homes. */
	constexpr std::size_t UpperDiveWait = 1369, UpperRiseGravity = 1370, UpperLaunch = 1371, UpperLaunchAir = 1372,
		UpperLaunchNeutral = 1373, UpperLaunchNeutralAir = 1374, UpperSteer = 1375, UpperMostAcross = 1376,
		UpperMostAcrossFalling = 1377, UpperRise = 1378, UpperRiseAir = 1379, UpperCriticalTime = 1380,
		UpperHomingFrames = 1381;

	/** The air combo: each hit's launch toward the facing and with the stick neutral or away, and its slowing; the
	 * second's frames of launch; the finish's launch, slowing and steering. */
	constexpr std::size_t AirSpeed1 = 1382, AirSpeedNeutral1 = 1383, AirSlowing1 = 1384, AirSpeed2 = 1385,
		AirSpeedNeutral2 = 1386, AirSlowing2 = 1387, AirMoveFrames = 1388, AirSpeedFinish = 1389,
		AirSpeedNeutralFinish = 1390, AirSlowingFinish = 1391, AirSteerFinish = 1392;
	/** The finish's gravity, and the share of its fall it keeps a frame. */
	constexpr std::size_t AirFinishGravity = 1393, AirFinishKeep = 1394;

	/** Her chain's pull in the air (action 107): its end's speed across and up; the frames before it pulls, the most it
	 * pulls, the frames its speed eases into the pose's; the frames the slot stays shut after. */
	constexpr std::size_t ChainEndAcross = 1399, ChainEndRise = 1400, ChainStartFrames = 1401, ChainEndFrames = 1402,
		ChainEase = 1403, ChainLockFrames = 1404;

	/** The side attack: the frames before its camera eases ahead and back; the frames before it moves; the frames
	 * before it lets go; its slowing (out, landed, in the air); its speed across and up; its rise ending in the air. */
	constexpr std::size_t DashCameraTime = 1463, DashCameraBackTime = 1464, DashMoveTime = 1465, DashOutTime = 1466,
		DashOutKeep = 1467, DashOutKeep2 = 1468, DashOutKeep3 = 1469, DashMoveX = 1470, DashMoveY = 1471,
		DashAirEndRise = 1473;

	/** The ground combo: each hit's launch toward the facing and with the stick neutral or away, and its slowing; the
	 * third's frames of launch; the finish's launch and slowing. */
	constexpr std::size_t GroundSpeed1 = 1474, GroundSpeedNeutral1 = 1475, GroundSlowing1 = 1476, GroundSpeed2 = 1477,
		GroundSpeedNeutral2 = 1478, GroundSlowing2 = 1479, GroundMoveFrames = 1480, GroundSpeedFinish = 1481,
		GroundSlowingFinish = 1482;
	/** A strike's next hit taken early: on the ground after the first and second, in the air after the first and
	 * second; the third's whirl, its frames and the frames before them its next is kept. */
	constexpr std::size_t CancelLand1 = 1484, CancelLand2 = 1485, CancelAir1 = 1486, CancelAir2 = 1487,
		WhirlCancel = 1488, WhirlReserve = 1489;

	/** The grand chain (her charged attack's second level): the frames of its swing, of its slam; its links' first
	 * reach ahead, their pitch, every third's step back, how many, the frames between them. */
	constexpr std::size_t GrandChainTime = 1490, GrandChainTime2 = 1491, GrandChainStart = 1493,
		GrandChainPitch = 1494, GrandChainBackPitch = 1495, GrandChainCount = 1496, GrandChainInterval = 1497;

	/** The dive's chain: the frames a link stands, the frames the first stands once the chain has met the floor; her
	 * speed along it. */
	constexpr std::size_t DiveLinkFrames = 1519, DiveLandedFrames = 1520, DiveSpeed = 1521;

	/** The air combo's gravity rising and falling, and riding a struck body aloft (its gravity, the share of her speed
	 * kept rising and falling). */
	constexpr std::size_t AirComboRiseGravity = 1514, AirComboFallGravity = 1515, AirComboRideGravity = 1516,
		AirComboRideRising = 1517, AirComboRideFalling = 1518;

	/** The charge's levels. */
	constexpr std::size_t ChargeFirstTime = 1541, ChargeSecondTime = 1542;
	/** Square held through a combo's whirl quickens it, to a most. */
	constexpr std::size_t WhirlQuicken = 1553, WhirlMostRate = 1554;

	/** The tornados: on the ground her steering's gain and its most across, the frames before they go; in the air the
	 * frames before they go. */
	constexpr std::size_t TornadoSteer = 1406, TornadoMostAcross = 1407, TornadoTiming = 1408,
		TornadoAirTiming = 1410;
	/** The drill chain: the frames it slows before its lunge, its frames, its first speed back, its lunge's speed, the
	 * steering up and down and its most, whether it steers so, the shares of her speed it keeps across and down. */
	constexpr std::size_t DrillSlowFrames = 1411, DrillFrames = 1412, DrillBack = 1413, DrillLunge = 1415,
		DrillSteerUpDown = 1416, DrillMostUpDown = 1417, DrillSteers = 1418, DrillKeepAcross = 1419,
		DrillKeepDown = 1420;
	/** The swing whip: the frame its slam falls, the frames its catch may wait, the pull of a caught body, the throw
	 * it is let go with; its camera's ease out and back (frames, ease in, ease out) and the frames before it eases
	 * out; the frames it holds the caught body before swinging. */
	constexpr std::size_t WhipThrowFrame = 1421, WhipCatchWait = 1422, WhipPullAcross = 1423, WhipPullUp = 1424,
		WhipThrowAcross = 1425, WhipThrowUp = 1426, WhipCameraFrames = 1427, WhipCameraEaseIn = 1428,
		WhipCameraEaseOut = 1429, WhipCameraOutFrames = 1430, WhipCameraOutEaseIn = 1431,
		WhipCameraOutEaseOut = 1432, WhipCameraTiming = 1433, WhipHoldWait = 1461;
	/** The fire: its leap's gravity, rise, steering and most across; the frames before it fires; its recoil. */
	constexpr std::size_t FireLeapGravity = 1435, FireLeapRise = 1436, FireLeapSteer = 1437,
		FireLeapMostAcross = 1438, FireTiming = 1439, FireRecoil = 1440;
	/** The fire pillar: the frames before it rises, the frames before her leap slows; where it rises ahead, further
	 * with the stick ahead; her leap across and up, its gravity rising and falling; her steering and its most across;
	 * her rise into its wind-up in the air, the share of her speed the wind-up keeps, the wind-up's frames. */
	constexpr std::size_t PillarTiming = 1441, PillarSlowTiming = 1442, PillarAhead = 1443, PillarFurther = 1444,
		PillarLeapAcross = 1445, PillarLeapRise = 1446, PillarLeapGravity = 1447, PillarLeapGravity2 = 1448,
		PillarSteer = 1449, PillarMostAcross = 1450, PillarAirRise = 1451, PillarWindUpKeep = 1452,
		PillarWindUpFrames = 1453;
	/** The flame road: the frames before its fires rise; the first one's reach ahead and each next one's further;
	 * the frames between them, how many, their depth. */
	constexpr std::size_t RoadTiming = 1454, RoadAhead = 1455, RoadStep = 1456, RoadInterval = 1457,
		RoadCount = 1458, RoadDepth = 1459;
	/** The chain shot's frames of its wind-up. */
	constexpr std::size_t ChainShotWindUp = 1460;
	/** The circle chain: her steering's gain and most across, the frame she leaps, her gravity, her leap. */
	constexpr std::size_t CircleSteer = 1498, CircleMostAcross = 1499, CircleLeapFrame = 1500,
		CircleGravity = 1501, CircleLeap = 1502;
	/** The homing chains' frames of flight. */
	constexpr std::size_t HomingFlightFrames = 1522;
	/** How fast the links of her long chains run along them. */
	constexpr std::size_t ChainLinksPace = 1543;
	/** The lasso chain: the frames it weaves, the most it ever does, and the frames each strike adds. */
	constexpr std::size_t LassoFrames = 1546, LassoMostFrames = 1547, LassoStrikeFrames = 1548;
	/** The chain raid's leap: its gravity and its rise. */
	constexpr std::size_t RaidGravity = 1527, RaidRise = 1528;
	/** The decoy's leap back: on the ground and in the air its speed across and up, its gravity. */
	constexpr std::size_t DecoyLandAcross = 1530, DecoyLandRise = 1531, DecoyAirAcross = 1532, DecoyAirRise = 1533,
		DecoyLandGravity = 1534, DecoyAirGravity = 1535;
}

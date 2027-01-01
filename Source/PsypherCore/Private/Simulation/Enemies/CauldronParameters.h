#pragma once

#include <cstddef>

namespace Psypher
{
	/** CAULDRON.*: the Cauldron's. */
	namespace CauldronParameter
	{
		/** Its nearest, short, middle and long ranges; its eye's, the same. */
		constexpr std::size_t Ranges = 0x14F9;
		/** The share of its speed it keeps a frame as it breaks down. */
		constexpr std::size_t BreakdownKeeps = 0x14FE;
		/** Its core stays open for so many seconds only (0: until it is beaten). */
		constexpr std::size_t CoreCloses = 0x14FF, CoreSeconds = 0x1500;
		/** Its eye: the frames it idles, the seconds its vacuum lasts and its beams' charge takes, how many beams it looses
		 * and how many times its mad beam looses how many; its hit points' share as the last gauge breaks; its great
		 * shot's waits before it and after. */
		constexpr std::size_t EyeIdle = 0x1501, VacuumSeconds = 0x1502, ChargeSeconds = 0x1503, Beams = 0x1504;
		constexpr std::size_t MadBeams = 0x1505, MadBeamShots = 0x1506, LastStandShare = 0x1507;
		constexpr std::size_t GreatShotWait = 0x1508, GreatShotAfter = 0x1509;
		/** Its engines: the frames they idle, the seconds they ready and burn. */
		constexpr std::size_t EngineIdle = 0x150A, EngineReadies = 0x150B, EngineBurns = 0x150C;
		/** The seconds a tentacle idles before it whips; the frames an arm readies, and before the arms come again. */
		constexpr std::size_t TentacleWhips = 0x150D, ArmReadies = 0x150E, ArmsCome = 0x150F;
		/** Its dead eye's first speed up, and the gravity it falls by. */
		constexpr std::size_t DeadEyeRise = 0x1510, DeadEyeGravity = 0x1511;
		/** The drones and wizard eyes it sends out at once, the most about, and the most once its gauge has broken often. */
		constexpr std::size_t DronesAtOnce = 0x1512, MostDrones = 0x1513, MoreDrones = 0x1514;
		constexpr std::size_t EyesAtOnce = 0x1515, MostEyes = 0x1516, MoreEyes = 0x1517;
		/** How often its gauge has broken before its arms come out, its tentacles, its engines burn, its eye's mad beam, its
		 * great shot, the more drones and wizard eyes. */
		constexpr std::size_t ArmsFrom = 0x1518, TentaclesFrom = 0x1519, EnginesFrom = 0x151A, MadBeamFrom = 0x151B;
		constexpr std::size_t GreatShotFrom = 0x151C, MoreDronesFrom = 0x151D, MoreEyesFrom = 0x151E;
		/** Its sunken tentacles: the frames unseen before one strikes, its speed's gain and most, how far its target must be,
		 * and how far from that one comes. */
		constexpr std::size_t SunkenWait = 0x151F, SunkenGain = 0x1520, SunkenSpeed = 0x1521, SunkenReach = 0x1522;
		constexpr std::size_t SunkenComes = 0x1523;
	}

	/** CAULDRONDRONE.*: its drone's. */
	namespace CauldronDroneParameter
	{
		constexpr std::size_t IdleFrames = 0x1524;
		/** Its float: gain, most and loss, across and up. */
		constexpr std::size_t FloatGain = 0x1525, FloatMost = 0x1526, FloatLoss = 0x1527;
		constexpr std::size_t FloatUpGain = 0x1528, FloatUpLoss = 0x1529, FloatUpMost = 0x152A;
		/** How far ahead of its Cauldron it floats, or behind it; how high above the floor, by the Cauldron's stance: not
		 * up yet, standing, its core open; the room about the place, and how far off it may lie. */
		constexpr std::size_t AheadBy = 0x152B, BehindBy = 0x152C, SunkenHeight = 0x152D, StandingHeight = 0x1530;
		constexpr std::size_t CoreHeight = 0x1531, RoomAcross = 0x1532, RoomUp = 0x1533, AwayAcross = 0x1534, AwayUp = 0x1535;
		/** Its rush: the share of the way it covers a frame, the most, how near it ends, its slowing after. */
		constexpr std::size_t RushShare = 0x1536, RushSpeed = 0x1537, RushNear = 0x1538, RushSlowing = 0x1539;
		/** Its float to over its target first, and back up after. */
		constexpr std::size_t RushGain = 0x153A, RushMost = 0x153B, RushLoss = 0x153C;
		constexpr std::size_t RushUpGain = 0x153D, RushUpLoss = 0x153E, RushUpMost = 0x153F, RushRoom = 0x1540;
		constexpr std::size_t RushWait = 0x1541, RushRiseFrames = 0x1542, RushRise = 0x1543, RushRiseMost = 0x1544;
		/** A missile: the frames it may slow, those it flies straight first, its slowing, its turn meanwhile, the speed it
		 * slows to; then its gain, its most and its turn. */
		constexpr std::size_t MissileWait = 0x1545, MissileStraight = 0x1547, MissileSlowing = 0x1548;
		constexpr std::size_t MissileSlowTurn = 0x1549, MissileSlowest = 0x154A, MissileGain = 0x154B;
		constexpr std::size_t MissileSpeed = 0x154C, MissileTurn = 0x154D;
		/** How often it looses one, how many, and how wide their fan. */
		constexpr std::size_t MissileEvery = 0x154E, MissileCount = 0x154F, MissileFan = 0x1550;
	}
}

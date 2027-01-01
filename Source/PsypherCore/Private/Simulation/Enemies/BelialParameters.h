#pragma once

#include <cstddef>

namespace Psypher::BelialParameter
{
	/** Belial, the sand worm: its parameters. */
	constexpr std::size_t IdleFrames = 0x116E;
	constexpr std::size_t MoveSpeed = 0x116F, MoveGain = 0x1170, MoveSlowing = 0x1171;
	constexpr std::size_t DashSpeed = 0x1172, DashGain = 0x1173, DashSlowing = 0x1174, DashFrom = 0x1175;
	/** Its bites and tail strikes: each one's speed and slowing. */
	constexpr std::size_t SideBiteSpeed = 0x1176, SideBiteSlowing = 0x1177, DownBiteSpeed = 0x1178,
		DownBiteSlowing = 0x1179, UpperTailSpeed = 0x117A, UpperTailSlowing = 0x117B, DownTailSpeed = 0x117C,
		DownTailSlowing = 0x117D;
	/** Its dive: the share of its hit points it dives from, the dust it throws up (most, frames apart), and the frames
	 * between dives. */
	constexpr std::size_t DiveShare = 0x117E, DiveDust = 0x117F, DiveDustEvery = 0x1180, DiveInterval = 0x1181;
	/** Its swim under the sand: the frames it swims at most and at least, its speed, gain and slowing; the same of its
	 * attacking swim. */
	constexpr std::size_t SwimLimit = 0x1182, SwimLeast = 0x1183, SwimSpeed = 0x1184, SwimGain = 0x1185,
		SwimSlowing = 0x1186;
	constexpr std::size_t SwimAttackLimit = 0x1187, SwimAttackLeast = 0x1188, SwimAttackSpeed = 0x1189,
		SwimAttackGain = 0x118A, SwimAttackSlowing = 0x118B;
	/** The dust it throws out as it bounces up out of the sand. */
	constexpr std::size_t BounceOutDust = 0x118C;
	/** Its vacuum: the share of its hit points it draws from, its frames and its power. */
	constexpr std::size_t VacuumShare = 0x118D, VacuumFrames = 0x118E, VacuumPower = 0x118F;
	/** The dust it spews from a body it holds. */
	constexpr std::size_t HoldSpewDust = 0x1190;
	/** Its tackle: its animation's pace, speed, gain, slowing, and its least and most frames. */
	constexpr std::size_t TacklePace = 0x1191, TackleSpeed = 0x1192, TackleGain = 0x1193, TackleSlowing = 0x1194,
		TackleLeast = 0x1195, TackleMost = 0x1196;
	/** Its spewed dust: the share of its hit points it spews from, the spews in a row, the dust of each, their speed
	 * (and a struck dust's), its sonic waves (count, scale, distance and frames apart), and its spew's angles (aloft,
	 * on the ground, their spread). */
	constexpr std::size_t SpewShare = 0x1197, SpewCount = 0x1198, SpewDust = 0x1199, SpewDustSpeed = 0x119A,
		SpewStruckSpeed = 0x119B, SonicCount = 0x119C, SonicScale = 0x119D, SonicApart = 0x119E, SonicEvery = 0x119F,
		SpewAngleAloft = 0x11A0, SpewAngleLow = 0x11A1, SpewSpread = 0x11A2;
	/** Its dust: the heights of its bounce when drawn in, the stage's most, its first count eaten, its gravity, its
	 * bounces (count, speeds, their losses), a struck dust's speeds (least and most, across and up). */
	constexpr std::size_t DustDrawnLeast = 0x11A3, DustDrawnMost = 0x11A4, DustStageMost = 0x11A5,
		DustFirstEaten = 0x11A6, DustGravity = 0x11A7, DustBounces = 0x11A8, DustBounceAcross = 0x11A9,
		DustBounceUp = 0x11AA, DustLossAcross = 0x11AB, DustLossUp = 0x11AC, DustStruckLeastAcross = 0x11AD,
		DustStruckLeastUp = 0x11AE, DustStruckMostAcross = 0x11AF, DustStruckMostUp = 0x11B0;
	/** Its dust ball: the share of its hit points it throws one from, its gravity, bounces and their speeds, the dust it
	 * breaks into; struck, the ball it is turned into (its first speeds, bounces and their speeds, gravity, dust). */
	constexpr std::size_t BallShare = 0x11B2, BallGravity = 0x11B3, BallBounces = 0x11B4, BallBounceAcross = 0x11B6,
		BallBounceUp = 0x11B7, BallDust = 0x11B8, StruckBallAcross = 0x11B9, StruckBallUp = 0x11BA,
		StruckBallBounces = 0x11BB, StruckBallBounceAcross = 0x11BC, StruckBallBounceUp = 0x11BD,
		StruckBallGravity = 0x11BE, StruckBallDust = 0x11BF;
	/** Its sand blast: the share of its hit points it blasts from and the frames before it may. */
	constexpr std::size_t BlastShare = 0x11C0, BlastWait = 0x11C1;
	constexpr std::size_t RangeNearest = 0x11C6, RangeShort = 0x11C7, RangeMiddle = 0x11C8, RangeLong = 0x11C9;
	/** The blocks that fall in the eighth area: their count a side, the frames before each (least and most), how far
	 * apart they fall and from how high. */
	constexpr std::size_t BlockCount = 0x11CC, BlockLeast = 0x11CD, BlockMost = 0x11CE, BlockApart = 0x11CF,
		BlockFrom = 0x11D0;
	/** Its smash's waves: their count, the frames and distance between them, and the floor's step they cross. */
	constexpr std::size_t SmashWaves = 0x11D1, SmashWaveEvery = 0x11D2, SmashWaveApart = 0x11D3,
		SmashWaveStep = 0x11D4;
	/** A dust struck by its tackle: its speeds. */
	constexpr std::size_t TackleDustAcross = 0x11D5, TackleDustUp = 0x11D6;
	/** The share of the hold's throw it lets a held body go at. */
	constexpr std::size_t ReleaseRate = 0x11D7;
}

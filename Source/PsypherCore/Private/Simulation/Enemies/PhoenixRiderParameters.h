#pragma once

#include "Foundation/Types.h"

#include <cstddef>

namespace Psypher::PhoenixRiderParameter
{
	/** A count of frames as the class reads one from its parameters. */
	inline uint32 Frames(float Value)
	{
		return static_cast<uint32>(static_cast<int64>(Value));
	}

	constexpr std::size_t IdleWait = 0x1050;
	constexpr std::size_t WalkPace = 0x1051, WalkGain = 0x1052, WalkSlowing = 0x1053;
	constexpr std::size_t RunPace = 0x1054, RunGain = 0x1055, RunSlowing = 0x1056;
	constexpr std::size_t JumpAcross = 0x1057, JumpUp = 0x1058;
	constexpr std::size_t TackleWindUp = 0x1059, TackleSpeed = 0x105A, TackleSlowing = 0x105B;
	constexpr std::size_t TackleFireScale = 0x105C, TackleFireHeight = 0x105D, TackleFireLeast = 0x105E,
		TackleFireMost = 0x105F;
	constexpr std::size_t SwingDownWindUp = 0x1060, SmashScale = 0x1061, WaveScale = 0x1062, WaveShrink = 0x1063,
		WaveCount = 0x1064, WaveInterval = 0x1065, WaveApart = 0x1066, WaveStep = 0x1067;
	constexpr std::size_t VolcanicRest = 0x1068, VolcanicWindUp = 0x1069;
	constexpr std::size_t LavaAcross = 0x106A, LavaUp = 0x106B, LavaDelay = 0x106C, LavaFirst = 0x106D,
		LavaInterval = 0x106E, LavaCount = 0x106F;
	constexpr std::size_t ThrustReadyRate = 0x1070, ThrustReady = 0x1071, ThrustLeast = 0x1072, ThrustMost = 0x1073,
		ThrustSpeed = 0x1074, ThrustSlowing = 0x1075;
	constexpr std::size_t RollingFireWindUp = 0x1076, RollingFireFrames = 0x1077, RollingFireInterval = 0x1078;
	constexpr std::size_t BoltWait = 0x1079, BoltTurn = 0x107A;
	constexpr std::size_t WingRollSpeed = 0x107B, WingRollRise = 0x107C;
	constexpr std::size_t TornadoWait = 0x107D, TornadoGravity = 0x107E;
	constexpr std::size_t ElementalWait = 0x107F, ElementalCount = 0x1080;
	constexpr std::size_t PhoenixRest = 0x1081, PhoenixTime = 0x1082;
	constexpr std::size_t ImageEvery = 0x1083, ImageFrames = 0x1084, ImageFade = 0x1085;
	constexpr std::size_t PhoenixFireHeight = 0x1086, PhoenixFireLeast = 0x1087, PhoenixFireMost = 0x1088;
	constexpr std::size_t ImageAlpha = 0x1089;
	constexpr std::size_t PhoenixStartWait = 0x108A, PhoenixStartSpeed = 0x108B, PhoenixFlyLeast = 0x108C,
		PhoenixSpeed = 0x108D, PhoenixGain = 0x108E, PhoenixSlowing = 0x108F;
	constexpr std::size_t OutPace = 0x1090, OutMost = 0x1091;
	constexpr std::size_t RiseSlowing = 0x1092, RiseGain = 0x1093;
	constexpr std::size_t ReturnApart = 0x1094, ReturnDropLeast = 0x1095, ReturnDropMost = 0x1096, ReturnGain = 0x1097,
		ReturnSlowing = 0x1098;
	constexpr std::size_t DiveEndWait = 0x1099, DiveScale = 0x109A, DiveStart = 0x109B, DiveEnd = 0x109C,
		BounceOutScale = 0x109D;
	constexpr std::size_t PhoenixLavaCount = 0x109E, PhoenixLavaAcross = 0x109F, PhoenixLavaUp = 0x10A0,
		PhoenixLavaDelay = 0x10A1;
	constexpr std::size_t RangeNearest = 0x10A2, RangeShort = 0x10A3, RangeMiddle = 0x10A4, RangeLong = 0x10A5;
	constexpr std::size_t FarHeight = 0x10A6, LimitHeight = 0x10A7, FlyHeight = 0x10A8;
	constexpr std::size_t FlyWalkPace = 0x10A9, FlyWalkGain = 0x10AA, FlyWalkSlowing = 0x10AB;
	constexpr std::size_t FlyRunPace = 0x10AC, FlyRunGain = 0x10AD, FlyRunSlowing = 0x10AE;
	constexpr std::size_t FlyTackleSpeed = 0x10AF, FlyTackleSlowing = 0x10B0, FootlightHeight = 0x10B1;
}

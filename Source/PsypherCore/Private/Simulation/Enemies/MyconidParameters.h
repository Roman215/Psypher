#pragma once

#include <cstddef>

namespace Psypher::MyconidParameter
{
	/** The myconid's parameters, by its three forms where they part (N the plain, L the floating, G the giant). */
	constexpr std::size_t IdleFramesN = 0x12B2, IdleFramesL = 0x12B3, IdleFramesG = 0x12B4;
	constexpr std::size_t ChangeWaitN = 0x12B5, ChangeWaitL = 0x12B6, ChangeWaitG = 0x12B7, GiantInterval = 0x12B8;
	constexpr std::size_t ChangeShare = 0x12B9, GiantShare = 0x12BA;
	constexpr std::size_t MoveSpeedN = 0x12BB, MoveGainN = 0x12BC, MoveSlowingN = 0x12BD;
	constexpr std::size_t MoveSpeedL = 0x12BE, MoveGainL = 0x12BF, MoveSlowingL = 0x12C0;
	constexpr std::size_t DashSpeedL = 0x12C1, DashGainL = 0x12C2;
	constexpr std::size_t JumpSpeed = 0x12C5;
	constexpr std::size_t CounterDiveStart = 0x12C6, WhipCounterPace = 0x12D1;
	constexpr std::size_t RocketStart = 0x12C7, RocketSpeed = 0x12C8, RocketLeast = 0x12C9, RocketSlowing = 0x12CA;
	constexpr std::size_t SporeStart = 0x12CB, SporeFrames = 0x12CC, SporeEvery = 0x12CD, SporeScale = 0x12CE;
	constexpr std::size_t RiseSpeedL = 0x12CF, RiseSlowingL = 0x12D0;
	constexpr std::size_t MushroomStart = 0x12D2, MushroomEvery = 0x12D3;
	constexpr std::size_t SomersaultStartPace = 0x12D4, SomersaultStartAcross = 0x12D5, SomersaultStartDown = 0x12D6,
		SomersaultAcross = 0x12D7, SomersaultUp = 0x12D8, SomersaultSlowingAcross = 0x12D9,
		SomersaultSlowingDown = 0x12DA, SomersaultEndSlowingAcross = 0x12DB, SomersaultEndSlowingDown = 0x12DC;
	constexpr std::size_t HeelStart = 0x12DD, HeelStartPace = 0x12DE, HeelStartAcross = 0x12DF, HeelStartUp = 0x12E0,
		HeelStartSlowingAcross = 0x12E1, HeelStartSlowingDown = 0x12E2, HeelAcross = 0x12E3, HeelDown = 0x12E4,
		HeelSlowingAcross = 0x12E5, HeelSlowingDown = 0x12E6;
	constexpr std::size_t KickStart = 0x12E7, KickStartAcross = 0x12E8, KickStartUp = 0x12E9,
		KickStartSlowingAcross = 0x12EA, KickStartSlowingDown = 0x12EB, KickSpeed = 0x12EC, KickSlowing = 0x12ED;
	constexpr std::size_t WhipSpeed1 = 0x12EE, WhipSlowing1 = 0x12EF, WhipSpeed2 = 0x12F0, WhipSlowing2 = 0x12F1,
		WhipPace3 = 0x12F2, WhipSpeed3 = 0x12F3, WhipSlowing3 = 0x12F4, WhipSpeed4 = 0x12F5, WhipSlowing4 = 0x12F6;
	constexpr std::size_t HeartScale = 0x12F7, HeartHomingWait = 0x12F8, HeartHomingTurn = 0x12F9;
	constexpr std::size_t BackstepAcrossG = 0x12FA, BackstepUpG = 0x12FB;
	constexpr std::size_t PunchStart = 0x12FC, PunchCount = 0x12FD, PunchEnd = 0x12FE;
	constexpr std::size_t ChargedPunchStart = 0x12FF, ChargedPunchEnd = 0x1300;
	constexpr std::size_t UpperStart = 0x1301, ChargedUpperStart = 0x1302, ChargedUpperEnd = 0x1303;
	constexpr std::size_t MushroomInterval = 0x1304, MushroomPunchStart = 0x1305, PunchMushrooms = 0x1306,
		PunchMushroomEvery = 0x1307, PunchMushroomApart = 0x1308, PunchMushroomStep = 0x1309;
	constexpr std::size_t MushroomStampStart = 0x130A;
	constexpr std::size_t StampStart = 0x130B, StampCount = 0x130C, StampFinishPace = 0x130D, StampEnd = 0x130E,
		StampWaves = 0x130F, StampWavesFinish = 0x1310, StampWaveEvery = 0x1311, StampWaveApart = 0x1312,
		StampWaveStep = 0x1313, StampWaveScale = 0x1314, StampWaveShrink = 0x1315;
	constexpr std::size_t RollStart = 0x1316, RollAcross = 0x1317, RollUp = 0x1318, RollLeast = 0x1319,
		RollMost = 0x131A, RollSlowing = 0x131B;
	constexpr std::size_t BlownSlowingG = 0x131C;
	/** Each form's ranges (nearest, short, middle, long) and heights (far, limit), N's first, six apart. */
	constexpr std::size_t RangesN = 0x131D;
	constexpr std::size_t FormStride = 6;
	constexpr std::size_t FarHeightOffset = 4, LimitHeightOffset = 5;
}

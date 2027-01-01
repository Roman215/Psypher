#pragma once

#include <cstddef>

namespace Psypher::BrigandParameter
{
	/** The brigand's parameters: its idles; its shields' cut; its drink; its carriers' calls. */
	constexpr std::size_t IdleFrames = 0x111F, DrunkIdleFrames = 0x1120;
	constexpr std::size_t ShieldCut = 0x1121;
	constexpr std::size_t DrunkFrames = 0x1122, DrinkWait = 0x1123;
	constexpr std::size_t CallWait = 0x1124, MostPots = 0x1125, PotWait = 0x1126, ShieldWait = 0x1128,
		FirstShieldWait = 0x1129;
	constexpr std::size_t MostLiqueur = 0x112A, PotShare = 0x112B, DrinkFromShare = 0x112C, MostDrunk = 0x112D,
		SipEvery = 0x112E;
	/** Its attacks' figures. */
	constexpr std::size_t BlowRate = 0x112F, BlowWindUp = 0x1130;
	constexpr std::size_t SmashRate = 0x1131, SmashWindUp = 0x1132, SmashHold = 0x1133, SmashWaves = 0x1134,
		SmashWaveDelay = 0x1135, SmashWaveSpacing = 0x1136, SmashWaveStep = 0x1137;
	constexpr std::size_t CupRate = 0x1138;
	constexpr std::size_t HammerWait = 0x1139, HammerWindUp = 0x113A, HammerHold = 0x113B, HammerBounces = 0x113C,
		HammerBounceAcross = 0x113D, HammerBounceUp = 0x113E;
	constexpr std::size_t TackleRate = 0x113F, TackleSpeed = 0x1140, TackleSlowing = 0x1141;
	constexpr std::size_t StampWindUp = 0x1142, StampWaves = 0x1143, StampWaveDelay = 0x1144,
		StampWaveSpacing = 0x1145, StampWaveStep = 0x1146;
	constexpr std::size_t LeapPace = 0x1147;
	constexpr std::size_t FireFromShare = 0x1148, FireDrinkFrames = 0x1149, FireFrames = 0x114A, FireEvery = 0x114B;
	constexpr std::size_t ThrowFromShare = 0x114C, ThrowRate = 0x114D, ThrowWait = 0x114E;
	constexpr std::size_t CatchRate = 0x114F, CatchSpeed = 0x1150, CatchSlowing = 0x1151;
	constexpr std::size_t ThrowAcross = 0x1152, ThrowUp = 0x1153, HeldDrinkFromShare = 0x1154;
	constexpr std::size_t SitWait = 0x1155;
	constexpr std::size_t DrunkStampHold = 0x1156;
	constexpr std::size_t DashSpeed = 0x1157, DashGain = 0x1158, DashSlowing = 0x1159,
		DashLimit = 0x115A;
	constexpr std::size_t DrunkTackleAcross = 0x115B, DrunkTackleUp = 0x115C, DrunkTackleWait = 0x115D;
	constexpr std::size_t PressSpeed = 0x115E, PressWait = 0x115F, PressWaves = 0x1160, PressWaveDelay = 0x1161,
		PressWaveSpacing = 0x1162, PressWaveStep = 0x1163;
	constexpr std::size_t RangeNearest = 0x1164, RangeShort = 0x1165, RangeMiddle = 0x1166, RangeLong = 0x1167,
		FarHeight = 0x1168, LimitHeight = 0x1169;
	constexpr std::size_t SupportRange = 0x116A, ShieldBreak = 0x116B, ShieldTimeOut = 0x116C;
}

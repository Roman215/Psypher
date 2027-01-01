#pragma once

#include "Foundation/Types.h"

/** The travelling cook's animations. */
namespace Psypher::CookPose
{
	constexpr int32 Standing = 0, IntoGesture = 1, IntoBow = 2, StandingStraight = 3;
	constexpr int32 OutOfGesture = 5, OutOfBow = 7, Speaking = 8, SpeakingStraight = 9;
	constexpr int32 Gesturing = 10, Bowing = 11;
	/** Standing and speaking with the tray in his hands; his way off with it left behind. */
	constexpr int32 TrayStanding = 0x15, TraySpeakingStraight = 0x16, PutsTrayAway = 0x14;
	/** He sets his kitchen up. */
	constexpr int32 SettingUp = 0x22;

	/** The poses he only stands or speaks in, which run on from one another at the same key. */
	constexpr bool IsStance(int32 Pose)
	{
		return Pose == Standing || Pose == StandingStraight || Pose == Speaking || Pose == SpeakingStraight;
	}
}

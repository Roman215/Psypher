#pragma once

#include "Foundation/Types.h"

namespace Psypher::NpcPose
{
	/** The poses every speaker's set is asked by, before its own map. Standing, setting out, walking, stopping, turning. */
	constexpr int32 Standing = 192, SettingOut = 193, Walking = 194, Stopping = 195, Turning = 196;
	/** The first of each run by the head's slot (none for standing straight): held, taken up, left. */
	constexpr int32 HeadHeld = 197, HeadTakenUp = 201, HeadLeft = 205;
	/** By the slot from 0: speaking, falling silent, its mouth speaking, beginning to speak. */
	constexpr int32 Speaking = 209, FallingSilent = 214, MouthSpeaking = 219, BeginningToSpeak = 224;
	constexpr int32 Slots = 5;

	/** A run's pose for a slot of the head: straight, it stands. */
	constexpr int32 OfHead(int32 First, int8 Slot) { return Slot == 0 ? Standing : First + Slot - 1; }
}

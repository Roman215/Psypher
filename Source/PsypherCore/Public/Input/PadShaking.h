#pragma once

#include "Foundation/Types.h"

#include <vector>

namespace Psypher
{
	/** The reports that turn a gamepad's large motor, for those the port reads by itself: how strongly, of 255. Each says it whole,
	 * so that 0 ends it. */
	PSYPHERCORE_API std::vector<uint8> DualShock4Shaking(uint8 Strength, bool bBluetooth);
	/** `Number`: that of the report among those sent. */
	PSYPHERCORE_API std::vector<uint8> DualSenseShaking(uint8 Strength, bool bBluetooth, uint8 Number);
	/** A Switch gamepad has no motors but coils, told what to hum and how loudly; it falls silent a while after the last report. */
	PSYPHERCORE_API std::vector<uint8> SwitchShaking(uint8 Strength, uint8 Number);
}

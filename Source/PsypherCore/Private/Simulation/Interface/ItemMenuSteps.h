#pragma once

#include "Foundation/Types.h"

/** The item menu's own steps, past those of every screen. */
namespace Psypher::ItemMenuSteps
{
	constexpr uint16 Swapping = 5, ChangingBox = 6, MixingWith = 7, LayingSeeds = 8, LayingFood = 9, Selling = 10,
		Equipping = 11, Wearing = 12, Cancelling = 13;
}

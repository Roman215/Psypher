#pragma once

#include "Foundation/Types.h"

#include <compare>

namespace Psypher
{
	/** When a game was saved, by the clock on the wall. */
	struct FSaveDate
	{
		int32 Year = 0, Month = 0, Day = 0, Hour = 0, Minute = 0, Second = 0;

		auto operator<=>(const FSaveDate&) const = default;
	};
}

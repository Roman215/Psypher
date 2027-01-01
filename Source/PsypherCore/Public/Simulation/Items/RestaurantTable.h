#pragma once

#include "Foundation/Types.h"

namespace Psypher::Restaurant
{
	/** The tables a dish is had at: the travelling cook's, paid in ingredients; a town's kitchen and its café, paid in
	 * coins. */
	enum class ETable : int32 { Travelling = 0, Kitchen = 1, Cafe = 2 };
}

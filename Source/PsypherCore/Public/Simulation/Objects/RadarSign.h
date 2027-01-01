#pragma once

#include "Foundation/Types.h"

namespace Psypher
{
	/**
	 * What stands for a body on the stage's radar: its own shape; the plain mark the things lying about show (and a beam,
	 * and nothing at all for what hides in the ground); or its shape without the shell it has lost.
	 */
	enum class ERadarSign : uint8 { Shape, Mark, Broken };
}

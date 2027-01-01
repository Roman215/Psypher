#pragma once

#include "Platforms/PlayStation3/SystemResource.h"

#include <memory>

namespace Psypher
{
	/** The bell of a trophy's notice in plain dress, the port's own: three notes struck upward, unlike any sound of the game's,
	 * most of which ring out on the same screens. */
	PSYPHERCORE_API std::shared_ptr<const PlayStation3::FSystemSound> PlainTrophyChime();
}

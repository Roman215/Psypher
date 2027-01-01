#pragma once

#include "Simulation/Classic/ClassicActor.h"

#include <memory>

namespace Psypher::Simulation
{
	/** Those of the cast whose commands move them: they walk, jump, strike and are thrown (none: null). */
	std::unique_ptr<FClassicActor> MakeClassicMover(FClassicWorld& World, const FClassicCastEntry& Entry, const FClassicArt& Art);
	/** Those of the cast that carry sprites beside their own, sway, change colour or go with something (none: null). */
	std::unique_ptr<FClassicActor> MakeClassicBearer(FClassicWorld& World, const FClassicCastEntry& Entry, const FClassicArt& Art,
		int32 Variant);
}

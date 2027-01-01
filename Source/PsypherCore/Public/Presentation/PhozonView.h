#pragma once

#include "Presentation/DisplayList.h"

#include <optional>

namespace Psypher
{
	class FLightTrail;
	class FRefinedObjects;
}

namespace Psypher::Presentation
{
	/** A trail of light as two bands that fade to their edges, its own colour's and a white one within it, rounded off at
	 * both ends; added to the stage's view. */
	PSYPHERCORE_API void QueueLightTrail(FDisplayList& List, uint32 View, const FLightTrail& Trail,
		const FRefinedObjects& Objects);

	/**
	 * The stage's phozons as a frame shows them: each one's glow (the first picture of a set, when there is one) and
	 * every trail of light about, in the stage's view; then the sparkles where phozons are taken, rings that draw
	 * the picture behind them in.
	 */
	PSYPHERCORE_API void QueuePhozons(FDisplayList& List, uint32 View, const FRefinedObjects& Objects,
		std::optional<uint32> Glow);
}

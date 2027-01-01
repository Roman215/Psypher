#pragma once

#include "Presentation/DisplayList.h"

namespace Psypher
{
	class FRefinedObjects;
	struct FThrownChain;
}

namespace Psypher::Presentation
{
	/** A thrown chain's links, from the shot back to where it was thrown, of a set's first picture. */
	PSYPHERCORE_API void QueueChain(FDisplayList& List, uint32 View, const FThrownChain& Chain,
		const FRefinedObjects& Objects, uint32 Picture);
}

#pragma once

#include "Foundation/Types.h"

#include <algorithm>

namespace Psypher
{
	/** How a game was saved: on its own, as she went; at once, when the player asked for it; or in one of the places. */
	enum class ESavedAs : uint8 { OnItsOwn, AtOnce, InPlace };

	/** A game to go on with, and its number among those saved the same way. */
	template <typename TGame>
	struct TSavedGame
	{
		ESavedAs As = ESavedAs::InPlace;
		int32 Number = 0;
		/** Never null. */
		const TGame* Game = nullptr;
	};

	/** How many of a mode's places a list shows: as many as the original has, or up to the last that is used; and to save to, an empty
	 * one behind that. */
	template <typename TPlaces>
	int32 PlacesListed(const TPlaces& Places, int32 OfOriginal, int32 Most, bool bToSave)
	{
		int32 Used = Most;
		while (0 < Used && Places.At(Used - 1) == nullptr && !Places.IsBroken(Used - 1)) { --Used; }
		return std::clamp(Used + (bToSave ? 1 : 0), OfOriginal, Most);
	}
}

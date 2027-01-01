#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Psypher
{
	class FRefinedObject;

	/**
	 * An item as it is used: its number and grade, where it is and the way it faces there, the body holding it (none:
	 * its user), and the item lying on the stage it is (none for one used straight from a bag), which a use that acts on
	 * the stage's items passes over and a planted seed takes away.
	 */
	struct FUsedItem
	{
		int32 Item = 0;
		int8 Grade = 0;
		std::array<float, 2> Place{};
		float Facing = 0.0f;
		FRefinedObject* Holder = nullptr;
		FRefinedObject* Lying = nullptr;
	};

	/** The items whose use follows a rule of its own, by the game's numbers. */
	namespace UsedItem
	{
		/** The seeds, planted where they are used (the last a seed of its own kind). */
		constexpr int32 FirstSeed = 229, LastSeed = 235;
		/** The mandragoras' fruits: experience and hit points by her level and her most. */
		constexpr int32 FirstFruit = 245, LastFruit = 249;
		/** The potions, each by its record's three values at its grade. */
		constexpr int32 FirstPotion = 375, LastPotion = 404;
	}

	/** How many times more a food of several portions may be eaten from, this time among them. */
	PSYPHERCORE_API int32 PortionsLeft(int32 Item);
	/** The phozons a seed takes to grow (its plant's seven phases'); any other item, none. */
	PSYPHERCORE_API int32 SeedNeed(int32 Item);
}

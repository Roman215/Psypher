#pragma once

#include "Foundation/Types.h"

namespace Psypher::ObjectGroups
{
	/**
	 * Whether bodies of the second group are hostile to those of the first: group 3 is hostile to every group, group 2
	 * to none (but to the player's group 1 when strictness is off), groups 0 and 1 to each other, and -1 and 2 have no
	 * foes.
	 */
	inline bool Hostile(int32 Group, int32 Other, bool bStrict = true)
	{
		if (Other == 3)
		{
			return true;
		}
		if (Other == 2)
		{
			return Group == 1 && !bStrict;
		}
		switch (Group)
		{
		case 0:
		case 1:
			return Group != Other;
		case -1:
		case 2:
			return false;
		default:
			return true;
		}
	}

	/** Whether bodies of the second group are friends of those of the first: neither of groups 2 and 3, and the same
	 * side for groups 0 and 1. */
	inline bool Friendly(int32 Group, int32 Other)
	{
		if (static_cast<uint32>(Other) - 2u < 2u || static_cast<uint32>(Group) - 2u < 2u)
		{
			return false;
		}
		return !(static_cast<uint32>(Group) < 2u && Group != Other);
	}
}

#pragma once

#include "Foundation/Types.h"

#include <utility>

namespace Psypher
{
	/** The animations the elf soldiers that float (the hunter, the caster) play at each request: their maps are one. */
	inline int32 FloatingElfAnimation(int32 Request)
	{
		constexpr std::pair<int32, int32> Animations[] = {
			{10000, 1}, {10001, 11}, {10002, 4}, {10003, 3}, {10004, 5}, {10005, 6}, {10007, 8}, {10008, 7},
			{10009, 9}, {10010, 10}, {10012, 4}, {10013, 3}, {10014, 5}, {10015, 6}, {10021, 12}, {10022, 13},
			{10023, 14}, {10027, 15}, {10028, 19}, {10029, 20}, {10050, 21}, {10051, 22}, {10052, 17}, {10053, 18},
			{10054, 18}, {10055, 17}, {10056, 18}, {10057, 18}, {10058, 23}, {10059, 24}, {10060, 25}, {10061, 21},
			{10062, 2},
		};
		for (const auto& [Asked, Index] : Animations)
		{
			if (Asked == Request)
			{
				return Index;
			}
		}
		return -1;
	}
}

#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <vector>

namespace Psypher::PlayStation4
{
	/**
	 * A PS4 game's program ("eboot.bin") as data: its segments, each at the address the program itself counts from, with the pointers
	 * between them filled in as the system fills them in when it loads one. Of a dumped copy, whose segments are stored plainly.
	 */
	class FProgram
	{
	public:
		struct FSegment
		{
			uint64 Address = 0;
			std::vector<uint8> Bytes;
		};

		/** Reads one, with the signed wrapper about it or without. */
		PSYPHERCORE_API static TResult<FProgram> Read(std::span<const uint8> File);

		const std::vector<FSegment>& Segments() const { return Parts; }
		/** The bytes at an address; none where the program has not got so many there. */
		PSYPHERCORE_API std::span<const uint8> At(uint64 Address, std::size_t Size) const;

	private:
		std::vector<FSegment> Parts;
	};
}

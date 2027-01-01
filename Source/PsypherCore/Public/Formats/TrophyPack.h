#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Games/GameId.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	enum class ETrophyGrade : uint8 { Platinum, Gold, Silver, Bronze };

	/** A trophy as the game's pack lists it. */
	struct FTrophy
	{
		ETrophyGrade Grade = ETrophyGrade::Bronze;
		/** It is not told of until it is earned. */
		bool bHidden = false;
		std::string Name, Detail;
		/** Its picture, a PNG. */
		std::vector<uint8> Picture;
	};

	/** The console a pack is made for, when it is one. */
	PSYPHERCORE_API std::optional<EPlatform> TrophyPackPlatform(std::span<const uint8> Pack);

	/**
	 * The game's trophies in their order, in a language (the pack's own when it has not that one), from the pack a release
	 * carries: the PS3's, whose texts are plain, or the PS4's, whose texts its console alone opens, with a key this one knows.
	 */
	PSYPHERCORE_API TResult<std::vector<FTrophy>> ReadTrophyPack(std::span<const uint8> Pack, ELanguage Language);
}

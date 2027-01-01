#pragma once

#include "Foundation/Types.h"

#include <algorithm>
#include <optional>
#include <vector>

namespace Psypher
{
	/** The machine a release was made for. */
	enum class EPlatform : uint8
	{
		PlayStation3,
		PlayStation4,
	};

	/** Every release the port recognizes. Any one alone holds everything the game needs. */
	enum class EReleaseId : uint8
	{
		PlayStation3America,
		PlayStation4Europe,
		PlayStation4Japan,
		PlayStation4America,
		PlayStation4HongKong,
	};

	inline constexpr int32 ReleaseCount = 5;

	/** The languages a release's text comes in. */
	enum class ELanguage : uint8
	{
		English,
		French,
		German,
		Italian,
		Spanish,
		Japanese,
		/** In the traditional characters. */
		Chinese,
	};

	inline constexpr int32 LanguageCount = 7;

	/** The languages the player's copies have their text in, and the one it is in now. */
	struct FTextLanguages
	{
		std::vector<ELanguage> Offered{ELanguage::English};
		ELanguage Now = ELanguage::English;

		/** The one that is chosen, where a copy has it (else that of now); and whether it is another than now. */
		ELanguage Of(const std::optional<ELanguage>& Chosen) const
		{
			return Chosen && std::ranges::find(Offered, *Chosen) != Offered.end() ? *Chosen : Now;
		}
		bool Changes(const std::optional<ELanguage>& Chosen) const { return Of(Chosen) != Now; }
	};

	/** What an archive holds: what both modes share, the Classic mode's files, or the Refined mode's. */
	enum class EArchiveSet : uint8
	{
		Shared,
		Classic,
		Refined,
	};
}

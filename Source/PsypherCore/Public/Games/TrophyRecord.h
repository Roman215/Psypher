#pragma once

#include "Formats/TrophyPack.h"
#include "Games/GameId.h"
#include "Simulation/Story/GameSave.h"
#include "Simulation/Trophies.h"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/** The trophies earned in any of the games, whether one that is saved tells of it or not, each with when it was. */
	class FTrophyRecord
	{
	public:
		/** When one was earned (none: not yet), and how many are. */
		const std::optional<FSaveDate>& When(int32 Number) const { return Earned[static_cast<std::size_t>(Number)]; }
		PSYPHERCORE_API int32 Count() const;

		/** Of those asked for, the ones not held yet are earned now, and with the last of the others the one for them all. */
		PSYPHERCORE_API std::vector<int32> Earn(const FTrophySet& Asked, const FSaveDate& Now);

		/** Those of another record are earned here too, each as early as either has it. */
		PSYPHERCORE_API void Join(const FTrophyRecord& Other);

		/** Its file's bytes; and a record of them (none that can be read: nothing has been earned). */
		PSYPHERCORE_API std::vector<uint8> Write() const;
		PSYPHERCORE_API static FTrophyRecord Read(std::span<const uint8> Bytes);

	private:
		std::array<std::optional<FSaveDate>, Trophy::Count> Earned;
	};

	/** The Classic mode's own trophies, by the numbers of the Refined mode's: each goes by the name of that one with the mode's behind it,
	 * and is for the same, but for the few that Classic has for something else. */
	PSYPHERCORE_API std::vector<FTrophy> TrophiesOfClassic(std::vector<FTrophy> Trophies, ELanguage Language);

	/** What the list of them says (`TrophyLine`): how many are earned, and of each its name, what it is for and when it was
	 * earned. Of one that is hidden nothing is told until it is. */
	PSYPHERCORE_API std::vector<std::string> LinesOfTrophies(std::span<const FTrophy> Trophies, const FTrophyRecord& Record,
		ELanguage Language);
}

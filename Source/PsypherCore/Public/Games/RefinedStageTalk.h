#pragma once

#include "Presentation/StageConversations.h"

#include <span>
#include <string>
#include <string_view>

namespace Psypher
{
	class FGameFiles;

	/** A scene a stage's speaker plays, by its path, and whether a merchant is who speaks in it. */
	struct FStageTalkScene
	{
		std::string Path;
		bool bMerchants = false;
	};

	/**
	 * What a stage's conversations are made of, of the bound Refined archives: the scenes given in the voices chosen, the
	 * stage's sheet of lines (none for an empty path) with its balloons' places, and the balloons' look. Merchants met all
	 * over the world speak by a sheet of their own, and so do those of a stage without one.
	 */
	PSYPHERCORE_API TResult<Presentation::FStageTalkFiles> LoadStageTalk(const FGameFiles& Files, EReleaseId Release,
		const FRefinedParameters& Parameters, std::string_view SheetPath, std::span<const FStageTalkScene> Scenes,
		bool bEnglishVoices, EWinterhornSpeech WinterhornSpeech = EWinterhornSpeech::RestoreTalkCommands);
}

#pragma once

#include "Games/GameId.h"
#include "Text/GameTables.h"

#include <span>
#include <string>

namespace Psypher::Presentation
{
	class FDisplayList;

	/** Words told on a black ground in place of a scene, their letters coming one after another. */
	class FClassicNarration
	{
	public:
		/** Its letters are drawn from the first font's picture; how fast they come is the language's. */
		PSYPHERCORE_API FClassicNarration(const FLettering& Letters, ELanguage Language, uint32 FontPicture);

		/** The words of a sheet, from their first letter on: its messages parted by empty lines. */
		PSYPHERCORE_API void Tell(std::span<const std::string> Messages);
		PSYPHERCORE_API void Draw(FDisplayList& List) const;
		/** A frame of its letters. */
		void Step() { Clock += Pace; }

	private:
		FLettering Letters;
		FTextSettings Settings;
		uint32 Font;
		float Pace;
		float Clock = 0.0f;
		FTextLayout Text;
	};
}

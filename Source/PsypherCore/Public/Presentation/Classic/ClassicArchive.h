#pragma once

#include "Presentation/Classic/ClassicPanels.h"
#include "Simulation/Classic/ClassicFade.h"
#include "Simulation/Story/StoryArchive.h"

#include <array>
#include <optional>
#include <vector>

namespace Psypher::Presentation
{
	/**
	 * The story's scenes as the Classic game shows them to be seen again: a table of their signs, each book in a column, gone over
	 * with a cursor. It comes out of the dark and goes back into it, with the scene that was taken or without.
	 */
	class FClassicArchive
	{
	public:
		/** `Story` keeps where the cursor is, and outlasts it; one taken is asked for there. `bInSounds`: it is heard as it is gone over,
		 * and not only what it asks. */
		PSYPHERCORE_API FClassicArchive(const FClassicPen& InPen, FStoryArchive& InStory, bool bInSounds);

		/** The number of the sound to be heard (none: 0). */
		PSYPHERCORE_API int32 Step(const Simulation::FClassicPad& Pad);
		PSYPHERCORE_API void Draw(FDisplayList& List);

		/** It is still up, or the dark it went into is; and that has gone as well. */
		bool IsOpen() const { return Phase < EPhase::Clears; }
		bool IsGone() const { return Phase == EPhase::Gone; }
		/** How the one taken is to be played, while that is asked (none: null). */
		const FClassicChoice* How() const { return Rows ? &Rows->Choice : nullptr; }
		bool CanChoose() const { return Phase == EPhase::Chooses; }
		/** The line that names the scene the cursor is on (0: none is open there). */
		int32 Told() const { return Name; }

	private:
		enum class EPhase : uint8 { Comes, Chooses, AsksHow, Goes, Clears, Gone };

		/** The sound of what was done. */
		int32 Choose(const Simulation::FClassicPad& Pad);
		void Tell();
		void DrawColumns(FDisplayList& List, float Off) const;
		void DrawDays(FDisplayList& List, float Off);
		void DrawCells(FDisplayList& List, float Off);

		FClassicPen Pen;
		FStoryArchive& Story;
		bool bSounds;
		EPhase Phase = EPhase::Comes;
		Simulation::FClassicFade Dark;
		Simulation::FSprite Ground, Over, Cursor, Paper;
		/** The sprites the digits and the scenes' signs are drawn with, posed anew for each; the first of the signs. */
		Simulation::FSprite Digit, Sign;
		int32 FirstSign = 0;
		int32 Name = 0;
		FClassicPen::FWords NameWords, Words;
		std::optional<FClassicToldChoice> Rows;
	};
}

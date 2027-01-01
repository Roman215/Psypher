#pragma once

#include "Presentation/Classic/ClassicPanels.h"

#include <array>
#include <vector>

namespace Psypher::Presentation
{
	/**
	 * What a lesson shows over the area besides its words: the screen darkened, a red mark at a part of the interface, or the
	 * pictures of a lesson one after another.
	 */
	class FClassicLessonPanel
	{
	public:
		/** Its kinds by their numbers: the dark; the marks 1 to 4; the pictures, and a kind that shows nothing. */
		static constexpr int32 Dark = 0, Pictures = 5, Kinds = 7;
		/** How dark it comes to be, of 128. */
		static constexpr int32 MostShade = 0x50;

		PSYPHERCORE_API FClassicLessonPanel(const FClassicPen& InPen, int32 InKind);

		/** The dark fades out before it is gone; any other is gone at once. */
		void Close() { bCloses = true; }
		PSYPHERCORE_API void Step();
		/** `bInterface`: what tells how she stands is up, with nothing over it; the marks are only shown with it, so far off their own
		 * places as it is off its own. */
		PSYPHERCORE_API void Draw(FDisplayList& List, bool bInterface, const std::array<float, 2>& Off = {});
		bool IsGone() const { return bGone; }
		int32 Kind() const { return Of; }
		int32 Shade() const { return Darkness; }
		/** The pictures shown. */
		int32 Shown() const { return Phase + 1; }

	private:
		FClassicPen Pen;
		int32 Of;
		std::vector<Simulation::FSprite> Sprites;
		int32 Darkness = 0;
		int32 Phase = 0;
		int32 Steps = 0;
		bool bFirst = true, bRisen = false, bCloses = false, bGone = false;
	};
}

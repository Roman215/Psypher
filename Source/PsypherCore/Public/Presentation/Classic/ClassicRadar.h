#pragma once

#include "Presentation/Classic/ClassicPanels.h"

#include <optional>

namespace Psypher::Simulation { class FClassicWorld; }

namespace Psypher::Presentation
{
	/** The area at a tenth of its size, in a corner of the screen: its ground and those in it, each by an icon, about what is seen. */
	class FClassicRadar
	{
	public:
		/** `InEdges`: the interface's picture that has the soft edges of its window. A blind one shows nothing but that it is. */
		PSYPHERCORE_API FClassicRadar(const FClassicPen& InPen, uint32 InEdges, bool bInBlind);

		/** The bodies as they have been drawn in this step; or, blind now (in the dark), that it is. On a wider screen its ground goes on so
		 * far past the original's, whose edge ends it there, and then fades out. */
		PSYPHERCORE_API void Draw(FDisplayList& List, const Simulation::FClassicWorld& World, float Zoom, bool bBlindNow = false, float Beside = 0.0f);

	private:
		/** Its ground, and nothing from a little under that on. */
		void DrawGround(FDisplayList& List, const Simulation::FClassicWorld& World, const FScreenMask& Mask, float Beside) const;

		FClassicPen Pen;
		uint32 Edges;
		/** What it shows when it is blind; and whether it always is. */
		Simulation::FSprite Blind;
		bool bBlind;
		Simulation::FSprite Sign;
	};
}

#pragma once

#include "Presentation/DisplayList.h"

namespace Psypher { enum class EHudArea : uint8; }

namespace Psypher::Presentation
{
	/** The screen the Refined mode draws for, in pixels: its views' viewports and the draws' culling are in its units. */
	inline constexpr float RefinedScreenWidth = FScreenSpan::Usual;
	inline constexpr float RefinedScreenHeight = 1080.0f;

	/**
	 * The framework's orthographic projection: x across `Width`, y down across `Height`, depth across 3000 units, each
	 * scale the reciprocal refined twice; centred on the origin, or with the origin at the top left.
	 */
	PSYPHERCORE_API Simulation::FMatrix44 RefinedProjection(float Width, float Height, bool TopLeft);

	/** How far across a window's screen goes: no less than the original's, and no more than two of them side by side. */
	PSYPHERCORE_API float ScreenWidthOf(float WidthOverHeight);

	/** How much farther out than on the original's picture the gauges at its sides stand, in units of which its half has 400. */
	PSYPHERCORE_API float GaugesBeside(float Shown, EHudArea Area);

	/**
	 * The views as the Refined mode sets them when it starts: views 0-70 cover the screen and sort each layer by
	 * ascending priority; most take the 800 x 448 gameplay projection, the interface's their own; the stage's lane
	 * views keep their cameras. Views 51-54 also return to the framework camera, which the port leaves as it was.
	 * On a wider screen every view goes as much farther to both sides, what is placed in it staying about the middle.
	 */
	PSYPHERCORE_API void SetupRefinedViews(FDisplayList& List, float ScreenWidth = RefinedScreenWidth);
}

#pragma once

#include "Formats/ItemTree.h"

namespace Psypher::Presentation
{
	struct FRoundPortalState
	{
		std::array<float,2> MapPosition{};
		int32 KeyState = -1;
		bool StageVisible = false, PortalVisible = false, StageMarked = false;
	};

	/** The round map draws the two portal icons at the same projected position. */
	struct FRoundPortalMarker
	{
		int32 BaseIcon = 23, OverlayIcon = 24;
		std::array<float,2> Position{};
		std::array<float,4> Bounds{};
		FItemColour OverlayTint{255,255,255,255};
		bool Visible = false, StartPortal = false, Highlight = false;
	};

	PSYPHERCORE_API FRoundPortalMarker MakeRoundPortalMarker(const FMapPortalFields& Portal,
		const FRoundPortalState& State);
}

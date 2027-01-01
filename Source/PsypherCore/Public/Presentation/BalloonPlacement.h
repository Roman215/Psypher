#pragma once

#include "Formats/BalloonLayouts.h"
#include "Formats/SceneScript.h"
#include "Simulation/Math/SingleFloat.h"

#include <string_view>

namespace Psypher::Presentation
{
	struct FBalloonMessagePlacement
	{
		int32 Width, Raise, Followers;
		int16 Across, Down;
	};

	/** Group lines by their ending ticks within each track. A sheet can serve several different pages. */
	PSYPHERCORE_API TResult<std::vector<FBalloonMessagePlacement>> PrepareBalloonPlacements(
		std::span<const FBalloonLayout> Sheet, const FScenePage& Page);

	/** Select the Refined layouts by the stage's message resource path and group them for the page. */
	PSYPHERCORE_API TResult<std::vector<FBalloonMessagePlacement>> PrepareSceneBalloonPlacements(
		const FBalloonLayouts& Layouts, std::string_view SheetPath, const FScenePage& Page);

	struct FBalloonBounds { float Left, Top, Right, Bottom; };
	struct FBalloonPlacementFrame
	{
		/** The speaker's anchor, its bounds and the balloon bounds, all in the balloon's view. */
		std::array<float, 2> Anchor{};
		FBalloonBounds Speaker{}, Balloon{};
		float Scale = 1, LineHeight = 34, ViewHalfWidth = 400;
		bool SimpleStyle = false, ConstrainToView = false;
	};

	struct FBalloonStack
	{
		int32 VerticalOffset = 0, Direction = 0, Remaining = 0;
	};

	enum class EBalloonOffsets { ExactMarkers, ExtendedMarkers };

	PSYPHERCORE_API std::array<float, 2> PlaceBalloon(std::array<float, 2> Offset,
		const FBalloonMessagePlacement* Message, const FBalloonPlacementFrame& Frame, FBalloonStack& Stack,
		EBalloonOffsets Offsets, Simulation::EMultiplyAdd Arithmetic);
}

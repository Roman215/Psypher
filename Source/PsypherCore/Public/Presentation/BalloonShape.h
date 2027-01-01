#pragma once

#include "Formats/RefinedParameters.h"

#include <array>
#include <optional>
#include <span>

namespace Psypher::Presentation
{
	class FDisplayList;
	using FBalloonPoint = std::array<float, 2>;

	enum class EBalloonPolygon
	{
		Triangle,
		Quad,
		Fan,
		Strip
	};
	enum class EBalloonSurface
	{
		Fill,
		Border
	};
	enum class EBalloonCopyOpacity
	{
		PerRound,
		SharedFinal
	};

	struct FBalloonShapeStyle
	{
		float Offset, OffsetGrowth, Alpha, AlphaDecay;
		bool Hidden;
		std::array<bool, 4> Suppressed;
		EBalloonCopyOpacity CopyOpacity = EBalloonCopyOpacity::PerRound;
		/** The rounds of four copies about each shape. */
		int32 Rounds = 4;
		/** The views its borders and its fills are drawn in, and both of one split. */
		uint32 BorderView = 46, FillView = 46, SplitView = 46;
		static PSYPHERCORE_API FBalloonShapeStyle Read(const FRefinedParameters& Parameters);
	};

	/** The balloons' colours while no save names others: the first the settings offer. */
	inline constexpr uint8 FirstBalloonTheme = 1;

	struct FBalloonPaint
	{
		uint8 Theme = FirstBalloonTheme;
		int32 ThemeOverride = 0;
		float Progress = 1;
		bool Alternate = false, SplitLayers = false, Fallback = false;
		std::optional<uint8> Opacity;
	};

	/** Fans start with their centre, followed by the perimeter. Strips alternate sides. */
	PSYPHERCORE_API void QueueBalloonPolygon(FDisplayList& List, uint32 View, EBalloonPolygon Polygon,
	                                         std::span<const FBalloonPoint> Points, EBalloonSurface Surface,
	                                         const FBalloonPaint& Paint, const FBalloonShapeStyle& Style);
}

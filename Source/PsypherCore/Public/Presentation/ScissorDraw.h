#pragma once

#include "Foundation/Types.h"
#include "Presentation/ViewDraw.h"

#include <array>

namespace Psypher::Presentation
{
	/** What a scissor's rectangle is: the view's own, pixels of the screen, or units of the view. */
	enum class EScissorKind : uint32
	{
		View,
		Pixels,
		Units,
	};

	/** A scissor's display item: the items drawn after it in its list are cut to its rectangle. */
	struct FScissorItem
	{
		/** An `EScissorKind`; any other value takes the view's rectangle. */
		uint32 Kind = 0;
		float X = 0.0f;
		float Y = 0.0f;
		float Width = 0.0f;
		float Height = 0.0f;
	};

	/**
	 * The GPU's scissor for the item: left, top, right, bottom in whole pixels. A rectangle of pixels or of the view's
	 * units is cut to the view's rectangle first; the view's own is taken whole.
	 */
	PSYPHERCORE_API std::array<int32, 4> ScissorRectangle(const FScissorItem& Item, const FViewSettings& Settings,
		float ScreenWidth, float ScreenHeight);
}

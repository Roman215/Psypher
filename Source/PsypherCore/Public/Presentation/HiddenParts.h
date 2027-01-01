#pragma once

#include "Formats/PictureOpacity.h"
#include "Presentation/FramePlan.h"

#include <functional>

namespace Psypher::Presentation
{
	/** Where a picture is opaque (null: nobody knows). */
	using FPictureOpacities = std::function<const FPictureOpacity*(const FTextureReference&)>;

	/** Takes out of a plan what is never seen of it: whatever later sprites hide altogether, and a sprite's parts of no alpha. The picture
	 * drawn stays the same, whatever its size: a page over the stage only costs what the page does. */
	PSYPHERCORE_API void LeaveOutHidden(FFramePlan& Plan, const FPictureOpacities& Opacities);
}

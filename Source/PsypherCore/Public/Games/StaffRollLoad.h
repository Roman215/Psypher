#pragma once

#include "Games/GameFiles.h"
#include "Games/SceneResources.h"
#include "Presentation/Interface/StaffRollView.h"

namespace Psypher
{
	class FRefinedStageSound;

	/**
	 * The staff roll read and made ready: the first ending's, which goes by while the music lasts that plays already, or the
	 * whole one, whose own music begins. One that may be left is, for a button. Unheard (no sound) it takes a time of its own.
	 */
	PSYPHERCORE_API TResult<Presentation::FStaffRollView> LoadStaffRoll(const FGameFiles& Files, FScenePictures& Pictures,
		FSceneAnimations& Animations, FRefinedStageSound* Heard, bool bWhole, bool bMayLeave);
}

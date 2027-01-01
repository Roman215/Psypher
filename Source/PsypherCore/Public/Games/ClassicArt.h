#pragma once

#include "Formats/ClassicArea.h"
#include "Games/SceneResources.h"
#include "Presentation/Classic/ClassicStage.h"

namespace Psypher
{
	/**
	 * The file the release holds for one of the Classic game's, whose stages and code go on naming the art as it first
	 * was: "X.MBP" is X.mbs, "X.FTP" X.ftx. Any other name is the file's own.
	 */
	PSYPHERCORE_API std::string ClassicArtFile(std::string_view Name);

	/** The art an area names, read with the scene's (Classic's archives bound). */
	PSYPHERCORE_API TResult<Presentation::FClassicAreaArt> LoadClassicAreaArt(const FGameFiles& Files, const FClassicArea& Area,
		FScenePictures& Pictures, FSceneAnimations& Animations);
}

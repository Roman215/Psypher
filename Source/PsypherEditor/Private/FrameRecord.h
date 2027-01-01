#pragma once

#include "CoreMinimal.h"
#include "Games/GameFiles.h"
#include "Games/RefinedStageScene.h"
#include "Presentation/DisplayList.h"

/**
 * A captured frame described for drawing it again outside the engine: its display items with everything the
 * framework's draws read of them, and the GPU work the port's draws ask for, call by call, in the same form as the
 * original framework's calls are recorded. Two files a frame, written beside its picture, and the game files their
 * items name, once, in a folder of their own.
 */
namespace FrameRecord
{
	/** The screen the framework draws: the renderer's buffers' size. */
	inline constexpr int32 ScreenWidth = 1920;
	inline constexpr int32 ScreenHeight = 1080;

	/** `<Stem>.items.json` and `<Stem>.draws.json`; false (and a log line) when either cannot be written. */
	bool WriteFrame(const Psypher::Presentation::FDisplayFrame& Frame, const Psypher::FRefinedStageScene& Scene,
		const FString& Stem);

	/** The scene's animation and picture files as the game files hold them, into Folder by their paths. */
	bool WriteSceneFiles(const Psypher::FRefinedStageScene& Scene, const Psypher::FGameFiles& Files, const FString& Folder);
}

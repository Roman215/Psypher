#pragma once

#include "CoreMinimal.h"
#include "Games/GameLibrary.h"
#include "Games/PlayersMods.h"
#include "Rendering/DisplayListRendering.h"
#include "Rendering/GameTextures.h"
#include "Simulation/PortOptions.h"

#include <vector>

class UTextureRenderTarget2D;

/** What the captures share: the release they read, a frame drawn without a window, and its picture written. */
namespace CaptureFrames
{
	/** The first release that was found, or the one named ("ps3", "ps4"); none: null. */
	const Psypher::FFoundRelease* ChooseRelease(const std::vector<Psypher::FFoundRelease>& Releases, const FString& Wanted);

	/** Whose gauges and music they have, by -Style=refined|classic (unless given: the mode's own); whose buttons the texts show, by
	 * -Buttons=xbox|nintendo|keyboard (the PlayStation's); -CircleTakes in the menus; and how far out the gauges stand, by -HudArea=0-2. */
	void ReadInterface(const FString& Params, Psypher::FPortOptions& Into);
	/** The language of the texts, "-Language=de" (English unless given). */
	Psypher::ELanguage ReadLanguage(const FString& Params, const Psypher::FFoundRelease& Release);

	/** The mods in a folder, "-Mods=folder" (none lie there unless given); what cannot be read of them is an error of the capture's. */
	Psypher::FPlayersMods ReadMods(const FString& Params);

	/** A frame's pixels, opaque, with black where the picture does not reach. */
	TArray<FColor> Draw(UTextureRenderTarget2D& Target, FPreparedDisplayFrame Prepared, const TSharedRef<FGameTextures, ESPMode::ThreadSafe>& Textures);
	/** Into a folder as frame-00000.png on, by its number: whether it could be. */
	bool Write(const TArray<FColor>& Pixels, const FIntPoint& Size, const FString& Folder, int32 Number);
}

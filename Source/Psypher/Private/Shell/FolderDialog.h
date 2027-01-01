#pragma once

#include "CoreMinimal.h"

/** The system's own dialog for a folder, over the game's window. */
namespace FolderDialog
{
	/** Opened at a folder; what the player chooses is told on the game's thread (nothing: empty). */
	void Open(const FString& Title, const FString& At, TFunction<void(const FString&)> Chosen);
}

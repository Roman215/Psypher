#pragma once

#include "CoreMinimal.h"

/**
 * What the program has to know before the game's own options are read, by names, in a file of its own in the player's folder. The
 * engine's file for a player's settings would not do: a start that finds its own section missing there deletes the file.
 */
namespace ProgramSettings
{
	PSYPHER_API FString PlayersFile();

	/** What is kept under a name; empty where nothing is. */
	PSYPHER_API FString Read(const FString& Name, const FString& File = PlayersFile());
	/** Any text without a line's end. */
	PSYPHER_API void Keep(const FString& Name, const FString& Value, const FString& File = PlayersFile());
}

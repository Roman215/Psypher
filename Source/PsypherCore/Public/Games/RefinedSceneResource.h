#pragma once

#include "Formats/SceneScript.h"

#include <string_view>

namespace Psypher
{
	class FGameFiles;
	struct FCharacterFields;
	struct FItemTree;
	struct FMapStageFields;

	struct FMapStageResources
	{
		std::string_view Stage, EnemyArrangement, DialogueSheet;
	};

	/** The compiled stage, its arrangement and the message sheet selected by this round's map stage.
	 * The views borrow the round's resource strings. */
	PSYPHERCORE_API FMapStageResources MapStageResources(const FItemTree& Round, const FMapStageFields& Stage);

	/** A character's scene in its enemy arrangement's resource table. An unassigned character has an empty path. */
	PSYPHERCORE_API std::string_view CharacterScenePath(const FItemTree& Arrangement, const FCharacterFields& Character);

	struct FRefinedSceneResource
	{
		std::string Path;
		FSceneScript Script;
		bool HasPlayerTrack = false;
	};

	enum class EWinterhornSpeech { AsAuthored, RestoreTalkCommands };

	/** Read the stage's composition with the selected voice track and speech correction. */
	PSYPHERCORE_API TResult<FRefinedSceneResource> LoadRefinedScene(const FGameFiles& Files,
		std::string_view StagePath, bool EnglishVoices, EWinterhornSpeech WinterhornSpeech = EWinterhornSpeech::RestoreTalkCommands);

	enum class EScenePageSource { Resource, SuppliedScript };

	/** A supplied script always plays its first page. A negative resource page asks the scene to choose. */
	PSYPHERCORE_API const FScenePage* SelectRefinedScenePage(const FSceneScript& Script, EScenePageSource Source,
		int32 RequestedPage, bool SwitchScene, int32 SwitchPhase);
}

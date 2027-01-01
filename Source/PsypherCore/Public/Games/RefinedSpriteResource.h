#pragma once

#include "Formats/Fmbs.h"
#include "Formats/SoundTimeline.h"
#include "Games/GameId.h"
#include "Simulation/PortOptions.h"

#include <optional>
#include <span>
#include <string_view>

namespace Psypher
{
	class FGameFiles;
	struct FCharacterFields;
	struct FFoundRelease;

	struct FRefinedActorAssets
	{
		std::string_view Animation, Picture, IconAnimation, IconPicture, SoundTimeline;
	};

	/** Resource names for a character as authored in a stage arrangement, before a runtime spawn substitution. */
	PSYPHERCORE_API const FRefinedActorAssets* RefinedActorAssets(const FCharacterFields& Character);

	/** Sprites the shots of a type are drawn out of that are no character's, and the variant of the type (none of its
	 * own) the stage holds them under. */
	struct FShotSprites
	{
		int32 Variant;
		FRefinedActorAssets Assets;
	};
	PSYPHERCORE_API std::span<const FShotSprites> RefinedShotSprites(int32 Type);

	struct FActorSpawnProperties
	{
		float Cost;
		bool UsesStageEntry;
		float ScoreSeconds;
		/** Its class as the camera's zoom reads it: a lone priority body of class 1 or 2 near the player lets the
		 * camera close in. */
		int32 CameraClass;
		/** Where its class is drawn among its layer's, from 0 (behind) to 8; 9 for none of these. */
		int32 DrawRank;
		/** How tall its class is told to be: a burn's flames are of three sizes by it. */
		float Height;
		/** The cockpit tells of it among her enemies and marks it on the round's map; its name among the game's. */
		bool bTold;
		int32 Name;
	};
	PSYPHERCORE_API const FActorSpawnProperties* RefinedActorSpawnProperties(int32 Type, int32 Variant);

	constexpr EBelialScoreTime OriginalBelialScoreTime(EReleaseId Release)
	{
		return Release == EReleaseId::PlayStation3America ? EBelialScoreTime::NinetySeconds : EBelialScoreTime::TwoMinutes;
	}
	PSYPHERCORE_API FReleaseWays WaysOf(const FFoundRelease& Copy);
	PSYPHERCORE_API float RefinedActorScoreSeconds(int32 Type, int32 Variant, EBelialScoreTime Belial);

	struct FNpcInteraction
	{
		int32 Kind, Range, IndicatorHeight;
		/** Its art faces left: how its sprites are mirrored is reversed. */
		bool Reversed = false;
	};
	PSYPHERCORE_API const FNpcInteraction* RefinedNpcInteraction(const FCharacterFields& Character);

	/** A Refined sprite's animations with the sounds of its companion timeline, when it has one. An explicit resource overrides the companion lookup. */
	PSYPHERCORE_API TResult<FSpriteAnimationSet> LoadRefinedSprite(const FGameFiles& Files,
		std::string_view SpritePath, std::optional<std::string_view> SoundPath = {});

	/** Bind the stage character's main sprite with its registered timeline when present. */
	PSYPHERCORE_API TResult<FSpriteAnimationSet> LoadRefinedActorSprite(const FGameFiles& Files,
		const FCharacterFields& Character);
}

#pragma once

#include "Formats/SpriteAnimation.h"
#include "Formats/Texture.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher
{
	class FGameFiles;
	struct FRefinedActorAssets;
	namespace Presentation { struct FCardCaption; struct FSceneCard; }

	/** How long a scene keeps a file it has read: while it plays the stage that asked for it, or as long as it lasts. */
	enum class EKept : uint8 { ForStage, ForScene };

	/** The pictures a scene's draws name: a texture set (`FTextureReference::Set`) is an index into them. */
	struct FScenePictures
	{
		std::vector<std::string> Paths;
		std::vector<std::vector<FTexture>> Sets;
		/** Counted up each time a set's place is given to another picture, or emptied. */
		std::vector<uint32> Versions;

		/** The set's index, the picture read and kept on its first use. */
		PSYPHERCORE_API TResult<uint32> Load(const FGameFiles& Files, std::string_view Path, EKept Kept = EKept::ForStage);
		/** Pictures of the port's own making, kept with the scene under a name that is no file's, in the place of those it
		 * stood for before. */
		uint32 Put(std::string_view Name, std::vector<FTexture> Textures);
		/** One let go at once, whoever asked for it. */
		void Drop(uint32 Set);
		/** The stage changes: what only it asked for is dropped, unless it is asked for again in between. */
		void LeaveStage();
		void DropUnused();

	private:
		uint32 Keep(std::size_t At, std::string Name, std::vector<FTexture> Textures, EKept Kept);

		std::vector<EKept> Keeping;
		std::vector<uint8> Wanted;
	};

	/** The name under a card, where the language has one: a message of the Refined mode's, in the first font. */
	PSYPHERCORE_API std::optional<Presentation::FCardCaption> CaptionOf(const FGameFiles& Files, const Presentation::FSceneCard& Card, uint32 FirstFont);

	/** The animation files a scene's sprites are made of, each with the sounds its sequences fire. */
	class FSceneAnimations
	{
	public:
		/** A file's set with its companion's sounds, read and kept on its first use. */
		PSYPHERCORE_API TResult<const FSpriteAnimationSet*> Load(const FGameFiles& Files, std::string_view Path,
			EKept Kept = EKept::ForStage);
		/** A character's: a set of its own for each picture and each timeline a file's characters have. */
		PSYPHERCORE_API TResult<const FSpriteAnimationSet*> Load(const FGameFiles& Files, const FRefinedActorAssets& Assets,
			EKept Kept = EKept::ForStage);

		/** The sets, and each one's file. */
		const std::vector<std::unique_ptr<FSpriteAnimationSet>>& Sets() const { return Read; }
		const std::vector<std::string>& Paths() const { return Files; }

		/** The stage changes: what only it asked for goes, unless it is asked for again in between. */
		void LeaveStage();
		/** Each set that goes is told of first. */
		template <typename FGone>
		void DropUnused(FGone&& Gone)
		{
			for (std::size_t At = Read.size(); 0 < At--;)
			{
				if (!Kinds[At].bWanted)
				{
					Gone(*Read[At]);
					Remove(At);
				}
			}
		}

	private:
		struct FKind
		{
			/** What sets it apart from the file's others (empty for a set that is no character's). */
			std::string Look;
			EKept Kept = EKept::ForStage;
			bool bWanted = true;
		};
		TResult<const FSpriteAnimationSet*> Find(const FGameFiles& Files, std::string_view Path, std::string Look,
			std::optional<std::string_view> Sounds, EKept Kept);
		PSYPHERCORE_API void Remove(std::size_t At);

		std::vector<std::unique_ptr<FSpriteAnimationSet>> Read;
		std::vector<std::string> Files;
		std::vector<FKind> Kinds;
	};
}

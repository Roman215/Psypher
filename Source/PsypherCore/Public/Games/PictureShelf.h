#pragma once

#include "Formats/PictureOpacity.h"
#include "Foundation/Types.h"
#include "Presentation/DrawTypes.h"
#include "Presentation/SpriteDraw.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace Psypher
{
	struct FScenePictures;

	/** Where the program that shows a game keeps its pictures for the GPU: each texture of a scene's picture sets, found by the set and
	 * the index a draw names. */
	class IPictureShelf
	{
	public:
		virtual ~IPictureShelf() = default;
		/** Uploads the sets not there yet, and those that hold another picture since: a set's index stays its index. True where one
		 * does, which no frame drawn before can be drawn with again. */
		virtual bool Upload(const FScenePictures& Pictures) = 0;
		/** A texture's size in pixels, as the draws measure their coordinates by it (none there: nothing). */
		virtual Presentation::FTextureSize Size(Presentation::FTextureReference Reference) const = 0;
	};

	/** What lies on such a shelf: which of the pictures a set has held, and their sizes. */
	class FShelvedPictures
	{
	public:
		/** The sets to upload now, which count as there from here on; bReplaced is told where one was there before. */
		PSYPHERCORE_API std::vector<std::size_t> Take(const FScenePictures& Pictures, bool& bReplaced);
		PSYPHERCORE_API Presentation::FTextureSize Size(Presentation::FTextureReference Reference) const;

	private:
		struct FSet
		{
			uint32 Version = 0;
			std::vector<Presentation::FTextureSize> Sizes;
		};
		std::vector<FSet> Sets;
	};

	/** Where a game's pictures are opaque, each looked through as it is first asked for. */
	class FKnownOpacities
	{
	public:
		/** None of a picture that is not there. */
		PSYPHERCORE_API const FPictureOpacity* Of(const FScenePictures& Pictures, const Presentation::FTextureReference& Reference);

	private:
		struct FSet
		{
			uint32 Version = 0;
			std::vector<std::optional<FPictureOpacity>> Known;
		};
		std::vector<FSet> Sets;
	};
}

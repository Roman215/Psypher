#pragma once

#include "Presentation/CircularShadow.h"

#include <map>
#include <optional>

namespace Psypher
{
	class FRefinedObjects;
	struct FCastShadow;
	struct FSpriteAnimationSet;
}

namespace Psypher::Presentation
{
	/**
	 * The shadows a stage's bodies cast: each drawn white on black into a picture of the stage by itself, its own figure
	 * or a round one as the floor under it asks, and the picture laid over the stage's floors, taking its light away.
	 */
	class FBodyShadows
	{
	public:
		using FPictures = std::map<const FSpriteAnimationSet*, uint32>;

		/** The set whose picture is the round shadow, and that picture's size. */
		void SetRound(uint32 Picture, FTextureSize Size) { Round = {Picture, Size}; }
		/** The shadows of a frame, seen in a view; each body's picture is its animations'. */
		PSYPHERCORE_API void Draw(FDisplayList& List, uint32 View, FRefinedObjects& Objects, const FPictures& Pictures);

	private:
		struct FRound
		{
			uint32 Picture = 0;
			FTextureSize Size;
		};
		/** A round shadow's width as it was last, while its body has one. */
		struct FWidth
		{
			FCircularShadowBounds Bounds;
			bool bDrawn = false;
		};

		void DrawFigure(FDisplayList& List, const Simulation::FMatrix44& StageView, const FRefinedObjects& Objects,
			const FCastShadow& Shadow, uint32 Picture) const;

		std::optional<FRound> Round;
		std::map<uint32, FWidth> Widths;
	};
}

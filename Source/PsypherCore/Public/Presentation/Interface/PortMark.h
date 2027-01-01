#pragma once

#include "Formats/Texture.h"
#include "Presentation/Interface/ShapeWidget.h"
#include "Presentation/Interface/TextWidget.h"
#include "Presentation/Interface/Widget.h"

#include <vector>

namespace Psypher { class IGameUpdates; }

namespace Psypher::Presentation
{
	/** The port's own mark in a corner of either title: its crystal and its name, and the version that runs below. Once there is a newer
	 * one, that is told in its stead and the crystal shines. */
	class FPortMark
	{
	public:
		/** The pictures it is drawn from, for a set of the scene's. */
		PSYPHERCORE_API static std::vector<FTexture> Draw();

		/** In a view on which the usual screen is so many units wide and high, its middle the origin; in the letters of an interface,
		 * which outlasts it. It comes up over its first frames. */
		PSYPHERCORE_API FPortMark(const FInterfaceArtwork& Artwork, uint32 Pictures, int32 View, const std::array<float, 2>& Screen);

		PSYPHERCORE_API void Follow(const IGameUpdates& Updates);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

		/** What it says below its name, and whether its crystal shines. */
		const std::string& Line() const { return Told.Text(); }
		bool Shines() const { return !Shine.bHidden; }

	private:
		const FInterfaceArtwork& Artwork;
		const std::array<float, 2> Usual;
		FWidget Root;
		/** After the crystal, which it is added to. */
		FPictureWidget& Shine;
		FTextWidget& Told;
		int32 Clock = 0;
	};
}

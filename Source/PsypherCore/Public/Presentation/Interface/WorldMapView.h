#pragma once

#include "Formats/RefinedParameters.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextWidget.h"
#include "Simulation/Interface/WorldMapScreen.h"

#include <array>

namespace Psypher::Presentation
{
	/** The world map as its screen plays it: the map with the areas' marks and her marker on it, and over it the frame with
	 * what is told of the chapter, the buttons and the place chosen. */
	class FWorldMapView
	{
	public:
		/** Drawn from the map's own sprites, its words from the interface's artwork. */
		PSYPHERCORE_API FWorldMapView(const FInterfaceArtwork& InArtwork, const FSpriteSheet& Sheet);

		/** The map followed, for a character's book. */
		PSYPHERCORE_API void Follow(const FWorldMapScreen& Screen, const FRefinedParameters& Parameters, int32 Character);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

		const FTextWidget& ChapterWords() const { return Chapter; }
		const FTextWidget& HelpWords() const { return Help; }
		const FTextWidget& NameWords() const { return Name; }
		const FTextWidget& StoryWords() const { return Destination; }
		const FTextWidget& LevelWords() const { return Level; }

	private:
		/** One of its words, about its place across, coming in. */
		FTextWidget& Words(ETextAlignment Across, float Scale);
		void Tell(const FWorldMapScreen::FTold& Told, const FRefinedParameters& Parameters, int32 Character);

		const FInterfaceArtwork& Artwork;
		FWidget World, Over;
		FSpriteWidget& Map;
		std::array<FSpriteWidget*, FWorldMapScreen::Places> Marks{};
		FSpriteWidget& Marker;
		FSpriteWidget& Frame;
		FTextWidget& Chapter;
		FTextWidget& Help;
		FTextWidget& Destination;
		FTextWidget& Name;
		FTextWidget& Level;
		bool bLeaving = false;
	};
}

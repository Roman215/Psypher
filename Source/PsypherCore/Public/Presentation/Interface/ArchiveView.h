#pragma once

#include "Presentation/Interface/ShapeWidget.h"
#include "Presentation/Interface/TextPanels.h"
#include "Presentation/Interface/TextWidget.h"
#include "Simulation/Interface/ArchiveScreen.h"
#include "Simulation/Story/StoryArchive.h"

#include <array>
#include <vector>

namespace Psypher::Presentation
{
	/** The archive of the story as its screen plays it: the table's rows that are in the view, the lines that join its scenes, the
	 * cursor, and what the scene under it tells. */
	class FArchiveView
	{
	public:
		PSYPHERCORE_API FArchiveView(const FInterfaceArtwork& InArtwork, const FRefinedParameters& Parameters);

		/** A frame of it; Eye is the place the stage's camera looks at. */
		PSYPHERCORE_API void Follow(const FArchiveScreen& Screen, const std::array<float, 2>& Eye, const FRefinedParameters& Parameters,
			FKeyLine& Keys);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

		const FTextWidget& NameShown() const { return *Name; }
		const FTextWidget& TextShown() const { return *Text; }
		/** The picture a cell of the view shows, by its line and column (none: it is empty). */
		PSYPHERCORE_API std::optional<int32> PictureAt(std::size_t Line, std::size_t Column) const;

	private:
		/** A black line with a lighter one in it. */
		struct FLine
		{
			FBoxWidget *Edge = nullptr, *Inside = nullptr;

			/** Between two heights about a place across; hidden when there is nothing between them. */
			void Lie(float Across, float Top, float Bottom);
		};
		struct FRow
		{
			FSpriteWidget *Units = nullptr, *Tens = nullptr;
			std::array<FSpriteWidget*, FStoryArchive::Columns> Cells{};
			std::array<FLine, FStoryArchive::Columns> Links;
		};

		static FLine MakeLine(FWidget& Within);
		void FollowRow(FRow& Row, const FStoryArchive& Story, int32 Line);
		/** The line behind a column, from its first scene to its last. */
		void FollowColumn(const FStoryArchive& Story, int32 Column);
		void Tell(const FStoryArchive& Story);

		const FInterfaceArtwork& Artwork;
		FBoxWidget Dark;
		FSpriteWidget Frame;
		/** What moves with the view. */
		FWidget Table;
		std::array<FLine, FStoryArchive::Columns> Columns;
		std::array<FRow, FStoryArchive::RowsShown> Rows;
		/** The cursor and what it tells of. */
		FWidget Front;
		FSpriteWidget* Cursor = nullptr;
		FTextWidget *Name = nullptr, *Shade = nullptr, *Text = nullptr;
		/** The text's clock, from the line it is of. */
		int32 Told = -1;
		float Clock = 0.0f;
		bool bShown = false;
	};
}

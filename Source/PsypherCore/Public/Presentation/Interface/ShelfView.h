#pragma once

#include "Presentation/Interface/BookView.h"
#include "Presentation/Interface/ShapeWidget.h"
#include "Presentation/Interface/TextPanels.h"
#include "Simulation/Interface/StageScreens.h"

#include <array>
#include <memory>
#include <vector>

namespace Psypher::Presentation
{
	/** Her shelf of books as its screen plays it: the backs of those that are there, the one chosen out of the shelf, the marks of
	 * those that are new, and over it the kinds and the chosen book's name. */
	class FBookshelfView
	{
	public:
		PSYPHERCORE_API FBookshelfView(const FInterfaceArtwork& InArtwork, const FSpriteSheet& Sheet, const FBookshelfScreen& Screen,
			const FInventoryProgress& Progress, const FRefinedParameters& Parameters);

		PSYPHERCORE_API void Follow(const FBookshelfScreen& Screen, const FInventoryProgress& Progress);
		void Draw(FDisplayList& List) { Root.Draw(List); }
		void Step() { Root.Step(); }

		const FTextWidget& NameShown() const { return *Name; }
		const FSpriteWidget& BookShown() const { return *Book; }

	private:
		struct FMark
		{
			int32 Place = 0;
			FSpriteWidget* Shown = nullptr;
		};

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		/** What moves with the shelf, under what stays and over it; and what tells of the book chosen. */
		FWidget *Shelf = nullptr, *Books = nullptr, *Told = nullptr;
		FSpriteWidget *Backs = nullptr, *Kinds = nullptr, *Book = nullptr;
		FTextWidget* Name = nullptr;
		std::vector<FMark> Marks;
		std::optional<int32> StoodOut;
		bool bTellsAway = false;
	};

	/** Her books wherever they are up: the shelf, the book that is read or a text's page, the artworks, and the leaves the shelf is
	 * gone to behind. */
	class FBooksView
	{
	public:
		PSYPHERCORE_API explicit FBooksView(const FInterfaceArtwork& InArtwork);

		/** What they are drawn from, given by the scene as it is read. */
		FShelfArtwork Art;

		PSYPHERCORE_API void Follow(const FStageScreens& Screens, const FInventoryProgress& Progress, const FRefinedParameters& Parameters,
			FKeyLine& Keys);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

		const FBookshelfView* Shelf() const { return Shelved.get(); }
		const FBookView* Book() const { return Read.get(); }

	private:
		const FInterfaceArtwork& Artwork;
		std::unique_ptr<FBookshelfView> Shelved;
		std::unique_ptr<FBookView> Read;
		std::unique_ptr<FPictureWidget> UnderPage, Picture;
		FSpriteWidget Leaves;
	};
}

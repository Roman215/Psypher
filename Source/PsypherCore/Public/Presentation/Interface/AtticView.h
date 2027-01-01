#pragma once

#include "Presentation/Interface/ItemWidget.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextWidget.h"
#include "Presentation/Interface/TimedWidget.h"

#include <array>
#include <string>

namespace Psypher { struct FBookStanding; struct FAttic; struct FRefinedParameters; }

namespace Psypher::Presentation
{
	struct FInterfaceFrame;

	/** How far a book has been read, in words: its chapter and act, and the furthest chapter when it is read again. */
	PSYPHERCORE_API std::string ChapterLine(const FInterfaceArtwork& Artwork, const FBookStanding& Book);
	/** A time played as its hours, minutes and seconds: on a book's plate, by the display's own rate; and on the player's
	 * panel, by sixty frames to the second. */
	PSYPHERCORE_API std::string TimeLine(uint32 Frames);
	PSYPHERCORE_API std::string PanelTimeLine(uint32 Frames);

	/**
	 * What the interface shows of Alice's attic: the name over the thing she may take, the names of the chair and the shelf
	 * as she nears them, and the plate of the book she stands at. All of it lies in a window that goes while nothing is done.
	 */
	class FAtticView
	{
	public:
		PSYPHERCORE_API explicit FAtticView(const FInterfaceArtwork& Artwork);

		PSYPHERCORE_API void Follow(const FAttic& Attic, const FInterfaceFrame& Frame);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();
		/** What the help at the picture's foot fades with. */
		const FWidget& Window() const { return Shade; }

	private:
		/** The window: it shows nothing of its own. */
		class FShade final : public FTimedWidget
		{
		public:
			FShade();
			void Follow(const FInterfaceFrame& Frame);
		};
		/** A name that unfolds over a place of the stage. */
		struct FSign
		{
			FNamePlate* Plate = nullptr;
			/** What it is the name of. */
			const void* Of = nullptr;

			void Show(const void* Thing, std::string_view Line, std::array<float, 2> Place);
			void Hide();
		};
		/** A name standing over a place of the attic, which unfolds as she nears. */
		void FollowPlace(FSign& Sign, bool bNamed, std::size_t Line, std::array<float, 2> Place, float PlayerX);
		void FollowBook(const FAttic& Attic, const FRefinedParameters& Parameters);
		void FollowStory(const FBookStanding& Book, const FRefinedParameters& Parameters);

		const FInterfaceArtwork& Artwork;
		FShade Shade;
		FSign Thing, Chair, Shelf;
		/** The book's plate, its five marks (the first, the figure of who a story is of), and its words. */
		FWidget* Plate = nullptr;
		FSpriteWidget* Panel = nullptr;
		std::array<FSpriteWidget*, 5> Marks{};
		FTextWidget *Chapter = nullptr, *Place = nullptr, *Level = nullptr, *Gold = nullptr, *Time = nullptr;
	};
}

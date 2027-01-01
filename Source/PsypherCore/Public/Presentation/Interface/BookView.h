#pragma once

#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextWidget.h"
#include "Simulation/Interface/BookReading.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Psypher::Presentation
{
	/** What her books are drawn from, as far as the scene has read it. */
	struct FShelfArtwork
	{
		/** The shelf with every book's back, and the books as they step out of it. */
		std::optional<FSpriteSheet> Shelf;
		/** The art of the book being read, by the files of each sheet. */
		struct FBookSheet
		{
			std::string Sprites, Picture;
			FSpriteSheet Sheet;
		};
		std::vector<FBookSheet> Books;
		/** The picture a text's page lies on, and the artwork that is shown. */
		std::optional<uint32> UnderPage, Artwork;

		PSYPHERCORE_API const FSpriteSheet* Of(const FBookArt& Art) const;
	};

	/**
	 * A book being read: its paper, what its page bears, each thing in its turn as the paper comes to lie, its pages' count
	 * and the arrows to the next. Words lie in frames of the paper and go with them as it turns.
	 */
	class FBookView
	{
	public:
		PSYPHERCORE_API FBookView(const FInterfaceArtwork& InArtwork, const FShelfArtwork& InArt, const FBookReading& Reading);

		PSYPHERCORE_API void Follow(const FBookReading& Reading);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

		/** A frame's words (none: it bears none), and how large it is laid out. */
		const FTextWidget* Words(std::size_t Frame) const { return Frame < Frames.size() ? Frames[Frame].Words.get() : nullptr; }
		std::array<float, 2> FrameArea(std::size_t Frame) const { return Frames[Frame].Area; }
		/** How many of the page's parts are there. */
		std::size_t PartsMade() const { return Made; }

	private:
		struct FFrame
		{
			std::array<float, 2> Area{};
			std::unique_ptr<FWidget> Place;
			std::unique_ptr<FTextWidget> Words;
			std::vector<std::unique_ptr<FSpriteWidget>> Pictures;
		};
		/** A picture over the page, by its part's number. */
		struct FOver
		{
			std::string Animation;
			std::unique_ptr<FSpriteWidget> Picture;
		};

		/** What stays from the page before, as it is turned from. */
		void Turn(const FBookReading& Reading);
		/** A part of the page laid on it; false while it waits for the paper to lie. */
		bool Make(const FBookReading& Reading, std::size_t Index);
		FFrame& FrameOf(const FBookPage& Page, int32 Index);
		/** A picture of the book's art, coming in over some frames unless the page holds. */
		std::unique_ptr<FSpriteWidget> Picture(const FSpriteSheet* Sheet, const std::string& Animation, bool bFades) const;

		const FInterfaceArtwork& Artwork;
		const FShelfArtwork& Art;
		std::unique_ptr<FSpriteWidget> Paper;
		std::vector<FFrame> Frames;
		std::vector<FOver> Over;
		FTextWidget Number;
		FSpriteWidget On, Back;
		std::size_t Made = 0;
		uint32 Turned = 0;
	};
}

#include "Presentation/Interface/FighterView.h"

#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 View = 0x3D;
		/** What stands under the rest, and the rest. */
		constexpr int32 Under = 0, Over = 1;
		/** Alice's sheet's: the books', the book of the one sent (a track for each), the ground, the ground as one is sent, what
		 * glimmers over it. */
		constexpr int32 FirstBook = 0x88, SentBook = 0x8F, Standing = 0x90, Sending = 0x91, Glimmer = 0x92;
		/** The interface's: what the marks stand on, its window, the cursor, the marks. */
		constexpr int32 Base = 0x321, Window = 0x322, CursorPicture = 0x323, FirstMark = 0x324;
		/** The question's line for the first battle, its height, and how high it stands. */
		constexpr int32 FirstLine = 0x3CC;
		constexpr float LineHeight = 16.0f, LineDown = -155.0f;
		/** The line that names its buttons. */
		constexpr int32 Buttons = 0x32D;
		constexpr std::array<uint8, 4> Gone{0x40, 0x40, 0x40, 0x40};

		uint8 Faded(float Across)
		{
			constexpr float Whole = 255.0f;
			return static_cast<uint8>(Simulation::TruncateToInt32(
				std::clamp(std::fabs(Across) / -FFighterScreen::BooksApart * Whole + Whole, 0.0f, Whole)));
		}
	}

	FFighterView::FFighterView(const FInterfaceArtwork& Artwork, const FSpriteSheet& Sheet, const FFighterScreen& Screen)
	{
		Root.View = View;
		FTextWidget& Line = Root.Carry<FTextWidget>(Artwork, EGameFont::A);
		Line.SetText(Artwork.Line(static_cast<std::size_t>(FirstLine + Screen.Battle() - 1)));
		Line.SetSize(LineHeight);
		Line.Across = ETextAlignment::Centre;
		Line.Position = {0.0f, LineDown};
		Line.Layer = Over;
		const auto Part = [this](const FSpriteSheet& Of, int32 Animation, int32 Layer = Over)
		{
			FSpriteWidget& Made = Root.Carry<FSpriteWidget>(Of, Animation);
			Made.Layer = Layer;
			return &Made;
		};
		Ground = Part(Sheet, Standing);
		for (FSpriteWidget*& Book : Books) { Book = Part(Sheet, FirstBook); }
		Part(Sheet, Glimmer);
		Part(Artwork.Sprites, Base, Under);
		Part(Artwork.Sprites, Window);
		for (std::size_t Index = 0; Index < Marks.size(); ++Index)
		{
			Marks[Index] = Part(Artwork.Sprites, FirstMark + static_cast<int32>(Index));
			Marks[Index]->Position[1] = static_cast<float>(Index) * FFighterScreen::MarksApart;
			if (Screen.WasSent(static_cast<int32>(Index))) { Marks[Index]->Colour.Now = Gone; }
		}
		Cursor = Part(Artwork.Sprites, CursorPicture);
	}

	void FFighterView::Follow(const FFighterScreen& Screen, const FRefinedParameters& Parameters, FKeyLine& Keys)
	{
		Root.bHidden = Screen.Hidden();
		if (Screen.Choosing()) { Keys.Tell(Buttons, Parameters); }
		Cursor->Position[1] = Screen.CursorDown();
		if (Screen.Sends())
		{
			if (!std::exchange(bSent, true))
			{
				Ground->Change(Sending);
				Books[0]->Change(SentBook);
				Books[0]->HideTracks();
				Books[0]->ShowTrack(Screen.Choice());
				Books[0]->Position[0] = 0.0f;
				Books[0]->Colour.Now[3] = 0xFF;
				Books[1]->bHidden = true;
			}
			return;
		}
		if (!Screen.Moved()) { return; }
		for (std::size_t Index = 0; Index < Books.size(); ++Index)
		{
			FSpriteWidget& Book = *Books[Index];
			Book.Change(FirstBook + Screen.Books()[Index]);
			Book.Position[0] = Screen.Slide() + static_cast<float>(Index) * FFighterScreen::BooksApart;
			Book.Colour.Now[3] = Faded(Book.Position[0]);
		}
	}
}

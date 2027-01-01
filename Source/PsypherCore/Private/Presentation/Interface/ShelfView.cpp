#include "Presentation/Interface/ShelfView.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/PlayerInventory.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 ShelfLayer = 0x3F, PageLayer = 0x3D;

		/** The shelf's sheet: the shelf itself, the light over it, and a mark for a book not yet read. */
		constexpr int32 Whole = 0, Light = 0xA9, New = 0xAA;
		/** The interface's: the kinds' names, each a track at rest and one as it is chosen. */
		constexpr int32 KindNames = 0x34C;
		constexpr int32 ChosenOver = 1, KindsOver = 2, PicturesOver = 3;
		constexpr int32 FirstName = 0x611;
		constexpr int32 TellsIn = 30;
		constexpr int32 ShelfLine = 0x331, BookLine = 0x332, ArtworksLine = 0x333;

		/** Where the words over the shelf stand, across then down, and their scale. */
		namespace Parameter
		{
			constexpr std::size_t Name = 0x18FF, Kinds = 0x1902, Before = 0x1904, After = 0x1907;
		}

		/** A book's own picture, by its place: one that is none of them lies before each kind's. */
		int32 BookPicture(int32 Place)
		{
			constexpr int32 Artworks = 0xA8;
			constexpr std::array<int32, 3> Ends{6, 32, 102};
			return Place == static_cast<int32>(FInventoryProgress::Artworks) ? Artworks
				: Place + 2 + static_cast<int32>(std::ranges::count_if(Ends, [Place](int32 End) { return End <= Place; }));
		}
	}

	FBookshelfView::FBookshelfView(const FInterfaceArtwork& InArtwork, const FSpriteSheet& Sheet, const FBookshelfScreen& Screen,
		const FInventoryProgress& Progress, const FRefinedParameters& Parameters) : Artwork(InArtwork)
	{
		Root.View = ShelfLayer;
		Shelf = &Root.Carry<FWidget>();
		Backs = &Shelf->Carry<FSpriteWidget>(Sheet, Whole);
		Backs->PauseTracks();
		// It pans: a book at the original's edge has more of the shelf beyond it.
		Backs->RunOnWhole();
		Root.Carry<FSpriteWidget>(Sheet, Light).RunOn();

		Told = &Root.Carry<FWidget>();
		Kinds = &Told->Carry<FSpriteWidget>(Artwork, KindNames);
		Kinds->Position = {Parameters.Float(Parameter::Kinds), Parameters.Float(Parameter::Kinds + 1)};
		Kinds->Layer = KindsOver;
		const auto Words = [this, &Parameters](std::size_t Place, std::string_view Text)
		{
			FTextWidget& Made = Told->Carry<FTextWidget>(Artwork, EGameFont::B);
			Made.Position = {Parameters.Float(Place), Parameters.Float(Place + 1)};
			Made.SetScale(Parameters.Float(Place + 2));
			Made.SetText(Text);
			return &Made;
		};
		Words(Parameter::Before, "@#(4)");
		Words(Parameter::After, "@#(5)");
		Name = Words(Parameter::Name, {});
		Name->Across = ETextAlignment::Centre;

		Books = &Root.Carry<FWidget>();
		for (int32 Place = 0; Place < FBookshelfScreen::Places; ++Place)
		{
			if (FBookshelfScreen::IsNew(Progress, Place))
			{
				FSpriteWidget& Mark = Books->Carry<FSpriteWidget>(Sheet, New);
				Mark.Position = Screen.PlaceOf(Place);
				Marks.push_back({Place, &Mark});
			}
		}
		Book = &Books->Carry<FSpriteWidget>(Sheet, -1);
		Book->Layer = ChosenOver;
		Book->bHidden = true;
	}

	void FBookshelfView::Follow(const FBookshelfScreen& Screen, const FInventoryProgress& Progress)
	{
		Root.bHidden = !Screen.Shown();
		const std::array<float, 2>& Middle = Screen.Middle();
		Shelf->Position = Books->Position = {-Middle[0], -Middle[1]};
		const std::optional<int32> Out = Screen.StandsOut();
		for (int32 Place = 0; Place < FBookshelfScreen::Places; ++Place)
		{
			Backs->SetTrackKey(Place + 1, FBookshelfScreen::IsThere(Progress, Place) && Out != Place ? 1 : 0);
		}
		for (const FMark& Mark : Marks)
		{
			Mark.Shown->bHidden = Out == Mark.Place || !FBookshelfScreen::IsNew(Progress, Mark.Place);
		}
		if (StoodOut != Out)
		{
			StoodOut = Out;
			Book->bHidden = !Out;
			if (Out)
			{
				Book->Restart(BookPicture(*Out));
				Book->Position = Screen.PlaceOf(*Out);
			}
		}

		Kinds->HideTracks();
		for (int32 Kind = 0; Kind < static_cast<int32>(FBookshelfScreen::Kinds.size()); ++Kind)
		{
			Kinds->ShowTrack(2 * Kind);
		}
		Kinds->ShowTrack(2 * Screen.Kind() + 1);
		Name->bHidden = !FBookshelfScreen::IsThere(Progress, Screen.Chosen());
		Name->SetText(Artwork.Line(static_cast<std::size_t>(FirstName + Screen.Chosen())));
		if (bTellsAway != Screen.Reads())
		{
			bTellsAway = Screen.Reads();
			Told->Colour.FadeAlphaTo(bTellsAway ? 0 : 0xFF, TellsIn);
		}
	}

	FBooksView::FBooksView(const FInterfaceArtwork& InArtwork) : Artwork(InArtwork), Leaves(InArtwork, -1)
	{
		Leaves.View = FBookFade::View;
	}

	void FBooksView::Follow(const FStageScreens& Screens, const FInventoryProgress& Progress, const FRefinedParameters& Parameters,
		FKeyLine& Keys)
	{
		const FBookshelfScreen* Screen = Screens.Shelf.get();
		if (Screen == nullptr || !Art.Shelf || Screen->WantsSheet())
		{
			Shelved.reset();
		}
		else
		{
			if (Shelved == nullptr)
			{
				Shelved = std::make_unique<FBookshelfView>(Artwork, *Art.Shelf, *Screen, Progress, Parameters);
			}
			Shelved->Follow(*Screen, Progress);
			switch (Screen->Buttons())
			{
			case FBookshelfScreen::EButtons::Shelf: Keys.Tell(ShelfLine, Parameters); break;
			case FBookshelfScreen::EButtons::Book: Keys.Tell(BookLine, Parameters); break;
			case FBookshelfScreen::EButtons::Artworks: Keys.Tell(ArtworksLine, Parameters); break;
			case FBookshelfScreen::EButtons::None: break;
			}
		}

		const auto Lay = [](std::unique_ptr<FPictureWidget>& Laid, const std::optional<uint32>& Set, int32 View, int32 Layer,
			std::array<float, 2> Size, std::array<float, 2> Texels)
		{
			if (!Set)
			{
				Laid.reset();
				return;
			}
			if (Laid == nullptr)
			{
				Laid = std::make_unique<FPictureWidget>(Size);
				Laid->Texels = Texels;
				Laid->View = View;
				Laid->Layer = Layer;
			}
			Laid->Picture = *Set;
		};
		const FArtworksScreen* Artworks = Screen != nullptr ? Screen->Artworks() : nullptr;
		Lay(Picture, Artworks != nullptr && Artworks->Shown() ? Art.Artwork : std::nullopt, ShelfLayer, PicturesOver, {810.0f, 458.0f},
			{1920.0f, 1080.0f});
		Lay(UnderPage, Screens.TextPage != nullptr && Screens.TextPage->Shown() ? Art.UnderPage : std::nullopt, PageLayer, 0,
			{820.0f, 468.0f}, {1024.0f, 512.0f});

		const FBookReading* Reading = Screens.Reading();
		if (Reading == nullptr || !Reading->IsRead())
		{
			Read.reset();
		}
		else
		{
			if (Read == nullptr)
			{
				Read = std::make_unique<FBookView>(Artwork, Art, *Reading);
			}
			Read->Follow(*Reading);
		}
		Leaves.bHidden = !Screens.Leaves.Goes();
		Leaves.Change(Screens.Leaves.Playing());
	}

	void FBooksView::Draw(FDisplayList& List)
	{
		for (FPictureWidget* Laid : {UnderPage.get(), Picture.get()})
		{
			if (Laid != nullptr)
			{
				Laid->Draw(List);
			}
		}
		if (Shelved != nullptr)
		{
			Shelved->Draw(List);
		}
		if (Read != nullptr)
		{
			Read->Draw(List);
		}
		// Larger on a wider screen, so that they cover that one too.
		Leaves.SetScale(List.Screen.Across(1.0f));
		Leaves.Draw(List);
	}

	void FBooksView::Step()
	{
		if (Shelved != nullptr)
		{
			Shelved->Step();
		}
		if (Read != nullptr)
		{
			Read->Step();
		}
		Leaves.Step();
	}
}

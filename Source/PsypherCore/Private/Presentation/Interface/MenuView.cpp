#include "Presentation/Interface/MenuView.h"

#include "Presentation/Interface/TextPanels.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 MenuView = 61;
		/** The items' words, and the title's: their scale and how far down they stand on their pictures. */
		constexpr float ItemWordsScale = 0.5f, ItemWordsDown = 2.0f, TitleWordsScale = 0.7f, TitleWordsDown = 4.0f;
		/** The title stands above the list's middle by these and by the list's own room above it. */
		constexpr float TitleAbove = 32.0f, TitleGap = 12.0f;
		/** A backdrop's height past its rows' own. */
		constexpr float BackdropRoom = 24.0f;
		/** As many rows as stand between the title's edge and the help at the foot; more draw closer together, each taking but this much
		 * of another's height. */
		constexpr int32 MostApart = 10;
		constexpr float PastMost = 0.25f;
		namespace Parameter
		{
			/** How far down each item stands from the one before (PAUSEMENU.MENUBASE_ITEM_SIZE_Y). */
			constexpr std::size_t ItemHeight = 6284;
		}
	}

	FMenuView::FMenuView(const FInterfaceArtwork& InArtwork, int32 RowCount)
		: Artwork(InArtwork), Backdrop(Root.Carry<FSpriteWidget>(Artwork, -1)), Rows(Root.Carry<FWidget>()),
		Items(static_cast<std::size_t>(RowCount))
	{
		Root.View = MenuView;
		for (FEntry& Item : Items)
		{
			Item = Make(Rows, ItemWordsScale, ItemWordsDown);
		}
		Title = Make(Root, TitleWordsScale, TitleWordsDown);
	}

	FMenuView::FEntry FMenuView::Make(FWidget& Carrier, float WordsScale, float WordsDown)
	{
		FEntry Made;
		Made.Group = &Carrier.Carry<FWidget>();
		Made.Picture = &Made.Group->Carry<FSpriteWidget>(Artwork, -1);
		Made.Words = &Made.Group->Carry<FTextWidget>(Artwork, EGameFont::A);
		Made.Words->Across = Made.Words->Down = ETextAlignment::Centre;
		Made.Words->SetScale(WordsScale);
		Made.Words->Position = {0.0f, WordsDown};
		return Made;
	}

	void FMenuView::Follow(FEntry& Entry, const FMenuItem& Item)
	{
		Entry.Group->bHidden = Item.Step() == ScreenStep::Closed;
		Entry.Picture->Change(Item.Picture().Playing());
		Entry.Words->bHidden = !Item.WordsShown();
		const std::string_view Line = 0 <= Item.Line ? Artwork.Line(static_cast<std::size_t>(Item.Line)) : std::string_view();
		if (Entry.Words->Text() != Line)
		{
			Entry.Words->SetText(Line);
		}
	}

	void FMenuView::Follow(const FMenuScreen& Menu, const FRefinedParameters& Parameters, FFootHelp& Foot)
	{
		bShown = ScreenStep::Closed < Menu.Step() && !Menu.Hidden();
		if (!bShown)
		{
			return;
		}
		Backdrop.Change(Menu.Backdrop().Playing());
		// The list is laid out about its middle, by its rows whether or not each has an item.
		const float Closer = MostApart < Menu.Rows()
			? (static_cast<float>(MostApart - 1) + PastMost * static_cast<float>(Menu.Rows() - MostApart)) / static_cast<float>(Menu.Rows() - 1) : 1.0f;
		const float Height = Parameters.Float(Parameter::ItemHeight) * Closer;
		const auto HeightFor = [Height](int32 Rows) { return Height * static_cast<float>(Rows) + BackdropRoom; };
		Backdrop.Scale[1] = FMenuScreen::MostBacked < Menu.Rows() ? HeightFor(Menu.Rows()) / HeightFor(FMenuScreen::MostBacked) : 1.0f;
		const float Middle = 0.5f * static_cast<float>(Menu.Rows() - 1);
		for (int32 Index = 0; Index < static_cast<int32>(Items.size()); ++Index)
		{
			FEntry& Item = Items[static_cast<std::size_t>(Index)];
			if (Menu.Rows() <= Index)
			{
				Item.Group->bHidden = true;
				continue;
			}
			Item.Group->Position = {0.0f, Height * (static_cast<float>(Index) - Middle)};
			Follow(Item, Menu.Item(Index));
		}
		Title.Group->Position = {0.0f, -TitleAbove - (Height * Middle + TitleGap)};
		Follow(Title, Menu.Title());
		if (Menu.Running())
		{
			Foot.Tell(Artwork.Line(static_cast<std::size_t>(Menu.Help())), 0, Parameters);
		}
	}

	void FMenuView::Draw(FDisplayList& List)
	{
		if (bShown)
		{
			Root.Draw(List);
		}
	}

	void FMenuView::Step()
	{
		if (bShown)
		{
			Root.Step();
		}
	}
}

#include "Presentation/Interface/PauseMenuView.h"

#include "Presentation/Interface/ItemRingView.h"
#include "Presentation/Interface/TextPanels.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 MenuView = 61;
		/** The help lines of the items, in their order. */
		constexpr std::size_t FirstHelpLine = 0x44;
		namespace Parameter
		{
			/** The list's place (PAUSEMENU.TAG_POS_X, _Y), and how far down each item stands from the one before. */
			constexpr std::size_t ListX = 6275, ListY = 6276, ItemHeight = 6277;
		}
	}

	FPauseMenuView::FPauseMenuView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Backing(Root.Carry<FSpriteWidget>(Artwork, -1)), Rows(Root.Carry<FWidget>())
	{
		Root.View = MenuView;
		for (FSpriteWidget*& Item : Items)
		{
			Item = &Rows.Carry<FSpriteWidget>(Artwork, -1);
		}
	}

	void FPauseMenuView::Follow(const FPauseMenu& Menu, const FRefinedParameters& Parameters, FFootHelp& Foot, const FInterfaceViews& Views)
	{
		bShown = ScreenStep::Closed < Menu.Step() && !Menu.Hidden();
		if (!bShown)
		{
			return;
		}
		// Its bars come in from the screen's left edge and end there, so on a wider window they keep to the window's edge rather
		// than the original picture's, whatever the gauges keep to: drawn out to it they would look far too long.
		Root.Position = {-Views.PastEdge(MenuView), 0.0f};
		Backing.Change(Menu.Backing().Playing());
		Rows.Position = {Parameters.Float(Parameter::ListX), Parameters.Float(Parameter::ListY)};
		const float Height = Parameters.Float(Parameter::ItemHeight);
		for (int32 Index = 0; Index < FPauseMenu::ItemCount; ++Index)
		{
			FSpriteWidget& Item = *Items[static_cast<std::size_t>(Index)];
			Item.Position = {0.0f, Height * static_cast<float>(Index)};
			Item.Change(Menu.Item(Index).Picture().Playing());
		}
		if (Menu.Running())
		{
			Foot.Tell(Artwork.Line(FirstHelpLine + static_cast<std::size_t>(Menu.Choice())), 0, Parameters);
		}
	}

	void FPauseMenuView::Draw(FDisplayList& List)
	{
		if (bShown)
		{
			Root.Draw(List);
		}
	}

	void FPauseMenuView::Step()
	{
		if (bShown)
		{
			Root.Step();
		}
	}
}

#include "Presentation/Interface/ShopView.h"

#include "Presentation/Interface/InterfaceLines.h"
#include "Simulation/Interface/ShopScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 ShopsView = 61, SalePanelView = 58;
		constexpr int32 SliderPicture = 795, ArrowsPicture = 796;
		/** The choice's buttons, and the wares'. */
		constexpr int32 ChoiceLine = 802, WaresLine = 803;
		/** The choice's panel is in two pictures: with the item box to open, where one stands on the stage, and without. */
		constexpr int32 WithBoxTrack = 0, WithoutBoxTrack = 1;

		/** The places of a bag, and of a box, before those that are counted. */
		constexpr int32 FixedPlaces = 34;

		constexpr int32 ShownLines = 5;
		constexpr float HeldScale = 0.9f, SumScale = 0.6f;

		constexpr int32 SalePlaces = 20, SaleRow = 5;
		constexpr float SaleIconScale = 0.7f, PriceNameWidth = 60.0f, SumWidth = 70.0f;

		constexpr std::array<uint8, 4> Golden{0xFF, 0xD7, 0x00, 0xFF}, Short{0xFF, 0x00, 0x00, 0xFF}, NameColour{0xF0, 0xBE, 0x96, 0xFF};

		/** What the thing in front is sold for, and all that is laid out: in the languages' order. */
		constexpr const char* SaleWords[][2] = {
			{"Sell", "Total"}, {"Vendre", "Total"}, {"Verkaufen", "Gesamt"}, {"Vendi", "Totale"}, {"Vender", "Total"}};

		namespace Parameter
		{
			constexpr std::size_t ShopX = 6075, ChoiceCursorDown = 6081, PurseScale = 6082, PurseNumberScale = 6083, GoldX = 6084,
				GoldY = 6085, BagX = 6086, BagY = 6087, BoxX = 6088, BoxY = 6089, ListScale = 6090, ListX = 6091, ListY = 6092,
				LineDown = 6093, IconScale = 6094, IconX = 6095, IconY = 6096, NameX = 6097, NameY = 6098, NameWidth = 6099,
				PricesScale = 6100, PricesX = 6101, PricesY = 6102, PriceX = 6103, PriceY = 6104, PiecesX = 6105, PiecesY = 6106,
				CostX = 6107, CostY = 6108, TimesX = 6109, TimesY = 6110, EqualsX = 6111, EqualsY = 6112, InBagX = 6113, InBagY = 6114,
				InBoxX = 6115, InBoxY = 6116, CursorDown = 6117, SaleX = 6118, SaleY = 6119, SaleAcross = 6120, SaleDown = 6121,
				PriceNameX = 6122, PriceNameY = 6123, SalePriceX = 6124, SalePriceY = 6125, SumNameX = 6126, SumNameY = 6127, SumX = 6128,
				SumY = 6129;
		}

		FTextWidget& Words(FWidget& Group, const FInterfaceArtwork& Artwork, ETextAlignment Across, ETextAlignment Down,
			EGameFont Font = EGameFont::C)
		{
			FTextWidget& Made = Group.Carry<FTextWidget>(Artwork, Font);
			Made.Across = Across;
			Made.Down = Down;
			return Made;
		}

		FTextWidget& SumWords(FWidget& Group, const FInterfaceArtwork& Artwork, ETextAlignment Across)
		{
			FTextWidget& Made = Words(Group, Artwork, Across, ETextAlignment::Centre);
			Made.SetScale(SumScale);
			return Made;
		}

		std::array<float, 2> At(const FInterfaceFrame& Frame, std::size_t X, std::size_t Y)
		{
			const FRefinedParameters& Parameters = Frame.Objects.Parameters();
			return {Parameters.Float(X), Parameters.Float(Y)};
		}

		std::string Room(const FPlayerInventory& Inventory, int32 Capacity)
		{
			return std::to_string(static_cast<int32>(Inventory.Items().size()) - FixedPlaces) + "/" + std::to_string(Capacity - FixedPlaces);
		}
	}

	FShopView::FWindow::FWindow(const FInterfaceArtwork& Artwork, int32 View)
		: Panel(Root.Carry<FSpriteWidget>(Artwork, -1)), Inside(Root.Carry<FWidget>())
	{
		Root.View = View;
		Root.bHidden = true;
	}

	void FShopView::FWindow::Follow(const FInterfaceScreen& Screen, const FInterfaceFrame& Frame)
	{
		Root.bHidden = Screen.Step() < ScreenStep::Opening;
		Root.Position = {Frame.Objects.Parameters().Float(Parameter::ShopX), 0.0f};
		// A step of its own past those it opens and closes by, as a question asked, leaves it standing.
		Inside.bHidden = Screen.Step() == ScreenStep::Opening || Screen.Step() == ScreenStep::Closing;
		Panel.Change(Screen.PanelAnimation());
	}

	FShopView::FShopView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Purse(Artwork, ShopsView), Choice(Artwork, ShopsView), Wares(Artwork, ShopsView), Sale(Artwork, SalePanelView),
		Gold(Words(Purse.Inside, Artwork, ETextAlignment::End, ETextAlignment::Start)),
		BagRoom(Words(Purse.Inside, Artwork, ETextAlignment::End, ETextAlignment::Start)),
		BoxRoom(Words(Purse.Inside, Artwork, ETextAlignment::End, ETextAlignment::Start)),
		ChoiceCursor(Choice.Inside.Carry<FSpriteWidget>(Artwork, -1)), Slider(Wares.Inside.Carry<FSpriteWidget>(Artwork, SliderPicture)),
		WaresCursor(Wares.Inside.Carry<FSpriteWidget>(Artwork, -1)), Arrows(Wares.Inside.Carry<FSpriteWidget>(Artwork, ArrowsPicture)),
		Total(SumWords(Wares.Inside, Artwork, ETextAlignment::End)), LineList(Wares.Inside.Carry<FWidget>()),
		PriceName(SumWords(Sale.Inside, Artwork, ETextAlignment::Start)), Price(SumWords(Sale.Inside, Artwork, ETextAlignment::End)),
		SumName(SumWords(Sale.Inside, Artwork, ETextAlignment::Start)), Sum(SumWords(Sale.Inside, Artwork, ETextAlignment::End)),
		Places(Artwork, Laid, SalePlaces, SaleIconScale)
	{
		Laid.View = ShopsView;
		Gold.Colour.Now = Total.Colour.Now = SumName.Colour.Now = Sum.Colour.Now = Golden;
		for (int32 Index = 0; Index < ShownLines; ++Index)
		{
			Lines.push_back(MakeLine());
		}
		PriceName.SetText(SaleWords[Artwork.WordsPlace()][0]);
		SumName.SetText(SaleWords[Artwork.WordsPlace()][1]);
		PriceName.MostWidth = PriceNameWidth;
		Price.MostWidth = SumName.MostWidth = Sum.MostWidth = SumWidth;
	}

	FShopView::FLine FShopView::MakeLine()
	{
		const auto Number = [this](FWidget& Group, ETextAlignment Across) -> FTextWidget*
		{
			return &Words(Group, Artwork, Across, ETextAlignment::Centre);
		};
		FLine Line;
		Line.Group = &LineList.Carry<FWidget>();
		Line.Icon = &Line.Group->Carry<FItemIcon>(Artwork);
		Line.Name = &Words(*Line.Group, Artwork, ETextAlignment::Start, ETextAlignment::Centre, EGameFont::A);
		Line.Name->Colour.Now = NameColour;
		Line.Prices = &Line.Group->Carry<FWidget>();
		Line.Price = Number(*Line.Prices, ETextAlignment::End);
		Line.Pieces = Number(*Line.Prices, ETextAlignment::Start);
		Line.Cost = Number(*Line.Prices, ETextAlignment::End);
		Line.Times = Number(*Line.Prices, ETextAlignment::Start);
		Line.Times->SetText("\xC3\x97");
		Line.Equals = Number(*Line.Prices, ETextAlignment::Start);
		Line.Equals->SetText("=");
		for (FTextWidget** Held : {&Line.InBag, &Line.InBox})
		{
			*Held = &Words(*Line.Prices, Artwork, ETextAlignment::Centre, ETextAlignment::Centre, EGameFont::A);
			(*Held)->SetScale(HeldScale);
		}
		return Line;
	}

	void FShopView::FollowPurse(const FShopScreen& Shop, const FInterfaceFrame& Frame)
	{
		Purse.Follow(Shop.Purse, Frame);
		if (Shop.bPurseHidden)
		{
			Purse.Root.bHidden = true;
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Purse.Root.SetScale(Parameters.Float(Parameter::PurseScale));
		Purse.Inside.SetScale(Parameters.Float(Parameter::PurseNumberScale));
		Gold.Position = At(Frame, Parameter::GoldX, Parameter::GoldY);
		BagRoom.Position = At(Frame, Parameter::BagX, Parameter::BagY);
		BoxRoom.Position = At(Frame, Parameter::BoxX, Parameter::BoxY);
		Gold.SetText(PaddedNumber(Frame.Player.Inventory.Gold, 6) + "G");
		BagRoom.SetText(Room(Frame.Player.Inventory, FPlayerInventory::Capacity(Frame.Player.Progress)));
		BoxRoom.SetText(Room(Frame.Player.ItemBox(), FPlayerInventory::BoxCapacity));
	}

	void FShopView::FollowChoice(const FShopChoice& Screen, const FInterfaceFrame& Frame)
	{
		Choice.Follow(Screen, Frame);
		Choice.Panel.HideTracks();
		Choice.Panel.ShowTrack(Frame.Objects.HasItemBox() ? WithBoxTrack : WithoutBoxTrack);
		ChoiceCursor.Change(Screen.CursorAnimation());
		ChoiceCursor.Position = {0.0f, Frame.Objects.Parameters().Float(Parameter::ChoiceCursorDown) * static_cast<float>(Screen.Line())};
	}

	void FShopView::ShowLine(const FLine& Line, const FShopWares& Screen, std::size_t Index, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const FShopLine& Offered = Screen.Lines()[Index];
		Line.Icon->SetScale(Parameters.Float(Parameter::IconScale));
		Line.Icon->Position = At(Frame, Parameter::IconX, Parameter::IconY);
		Line.Icon->Show(Offered.Item, Offered.HeldGrade(), Frame.Objects.FrameCount());
		Line.Name->Position = At(Frame, Parameter::NameX, Parameter::NameY);
		Line.Name->MostWidth = Parameters.Float(Parameter::NameWidth);
		Line.Name->SetText(ItemLabel(Offered.Item, Artwork));
		Line.Prices->SetScale(Parameters.Float(Parameter::PricesScale));
		Line.Prices->Position = At(Frame, Parameter::PricesX, Parameter::PricesY);
		Line.Price->Position = At(Frame, Parameter::PriceX, Parameter::PriceY);
		Line.Pieces->Position = At(Frame, Parameter::PiecesX, Parameter::PiecesY);
		Line.Cost->Position = At(Frame, Parameter::CostX, Parameter::CostY);
		Line.Times->Position = At(Frame, Parameter::TimesX, Parameter::TimesY);
		Line.Equals->Position = At(Frame, Parameter::EqualsX, Parameter::EqualsY);
		Line.InBag->Position = At(Frame, Parameter::InBagX, Parameter::InBagY);
		Line.InBox->Position = At(Frame, Parameter::InBoxX, Parameter::InBoxY);
		const int32 Each = Shop::BuyingPrice(Offered, Frame.Player, Frame.Objects.Settings), Taken = Screen.Pieces()[Index];
		Line.Price->SetText(PaddedNumber(Each, 4) + "G ");
		Line.Pieces->SetText(PaddedNumber(Taken, 2));
		Line.Cost->SetText(PaddedNumber(Each * Taken, 5) + "G");
		Line.InBag->SetText(std::to_string(Frame.Player.Inventory.CountItem(Offered.Item)));
		Line.InBox->SetText(std::to_string(Frame.Player.ItemBox().CountItem(Offered.Item)));
	}

	void FShopView::FollowWares(const FShopScreen& Shop, const FInterfaceFrame& Frame, FFootHelp& Foot)
	{
		const FShopWares& Screen = Shop.Wares;
		Wares.Follow(Screen, Frame);
		WaresCursor.Change(Screen.CursorAnimation());
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const float Scale = Parameters.Float(Parameter::ListScale), Down = Parameters.Float(Parameter::LineDown);
		LineList.SetScale(Scale);
		LineList.Position = At(Frame, Parameter::ListX, Parameter::ListY);
		const int32 Count = static_cast<int32>(Screen.Lines().size()), Line = Screen.Line();
		Top = std::clamp(std::clamp(Top, Line - ShownLines + 1, Line), 0, std::max(Count - ShownLines, 0));
		for (int32 Row = 0; Row < ShownLines; ++Row)
		{
			const FLine& Here = Lines[static_cast<std::size_t>(Row)];
			Here.Group->bHidden = Count <= Top + Row;
			Here.Group->Position = {0.0f, static_cast<float>(Row) * Down};
			if (!Here.Group->bHidden)
			{
				ShowLine(Here, Screen, static_cast<std::size_t>(Top + Row), Frame);
			}
		}
		WaresCursor.Position = {0.0f, LineList.Position[1] + static_cast<float>(Line - Top) * Down * Scale + Parameters.Float(Parameter::CursorDown)};
		Slider.bHidden = Arrows.bHidden = Count <= ShownLines;
		if (!Slider.bHidden)
		{
			Slider.StandAt(static_cast<float>(Line) / static_cast<float>(Count - 1));
		}
		Total.Position = At(Frame, Parameter::SumX, Parameter::SumY);
		Total.SetText(PaddedNumber(Shop.Total, 6) + " G");
		Total.Colour.FadeTo(Frame.Player.Inventory.Gold < Shop.Total ? Short : Golden, 0);
		if (Screen.AtLines() && Line < Count)
		{
			const FShopLine& Offered = Screen.Lines()[static_cast<std::size_t>(Line)];
			FInventoryItem Told;
			Told.Item = Offered.Item;
			Told.Grade = Offered.HeldGrade();
			Foot.TellItem(Told, Parameters);
		}
	}

	void FShopView::FollowSale(const FShopScreen& Shop, const FIconPlace& Front, const FInterfaceFrame& Frame)
	{
		const FSalePallet& Pallet = Shop.Sale;
		Sale.Follow(Pallet, Frame);
		Laid.bHidden = Sale.Root.bHidden || Sale.Inside.bHidden;
		Laid.Position = Sale.Root.Position;
		PriceName.Position = At(Frame, Parameter::PriceNameX, Parameter::PriceNameY);
		Price.Position = At(Frame, Parameter::SalePriceX, Parameter::SalePriceY);
		SumName.Position = At(Frame, Parameter::SumNameX, Parameter::SumNameY);
		Sum.Position = At(Frame, Parameter::SumX, Parameter::SumY);
		Price.SetText(PaddedNumber(Pallet.FrontPrice, 6) + "G");
		Sum.SetText(PaddedNumber(Shop.Total, 6) + "G");
		const std::array<float, 2> First = At(Frame, Parameter::SaleX, Parameter::SaleY), Apart = At(Frame, Parameter::SaleAcross, Parameter::SaleDown);
		std::array<FShownItem, SalePlaces> Shown{};
		for (int32 Index = 0; Index < SalePlaces; ++Index)
		{
			const std::size_t Place = static_cast<std::size_t>(Index);
			Places.Put(Place, {First[0] + Apart[0] * static_cast<float>(Index % SaleRow), First[1] + Apart[1] * static_cast<float>(Index / SaleRow)});
			if (Index < Pallet.Count())
			{
				const FPalletItem& Item = Pallet.Items()[Place];
				const FInventoryItem* Record = Item.From != nullptr ? Item.From->RecordAt(Item.Place) : nullptr;
				Shown[Place] = {Item.Item, Record != nullptr ? Record->Grade : 0};
			}
		}
		Places.Follow(Pallet, Shown, Front, Frame.Objects.FrameCount());
	}

	void FShopView::Follow(const FShopScreen& Shop, const FIconPlace& Front, const FInterfaceFrame& Frame, FFootHelp& Foot, FKeyLine& Buttons)
	{
		FollowPurse(Shop, Frame);
		FollowChoice(Shop.Choice, Frame);
		FollowWares(Shop, Frame, Foot);
		FollowSale(Shop, Front, Frame);
		if (Shop.Running() && !Frame.Screens.Menu.Running() && (Shop.Choice.Running() || Shop.Wares.Running()))
		{
			Buttons.Tell(Shop.Choice.Running() ? ChoiceLine : WaresLine, Frame.Objects.Parameters());
		}
	}

	void FShopView::Draw(FDisplayList& List)
	{
		for (FWindow* Window : {&Purse, &Choice, &Wares, &Sale})
		{
			Window->Root.Draw(List);
		}
		Laid.Draw(List);
		if (!Laid.bHidden)
		{
			Places.Draw(List);
		}
	}

	void FShopView::Step()
	{
		for (FWindow* Window : {&Purse, &Choice, &Wares, &Sale})
		{
			Window->Root.Step();
		}
		Laid.Step();
	}
}

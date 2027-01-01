#include "Presentation/Interface/CookView.h"

#include "Presentation/Interface/InterfaceLines.h"
#include "Simulation/Data/ItemUseData.h"
#include "Simulation/Interface/CookMenu.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Items/Restaurant.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 HelpView = 55, MenuView = 56, PurseView = 61;
		/** The kitchen's pictures: the page (the travelling cook's, a café's, a town kitchen's), its tabs (by ingredients, by
		 * coins), the cursor, a dish's marks. */
		constexpr int32 PagePicture = 7, CafePage = 5, KitchenPage = 6, TabsPicture = 8, PriceTabs = 12, CursorRests = 17,
			NewMark = 26, ToTakeMark = 27;
		/** The interface's: what a dish gives opens and closes. */
		constexpr int32 HelpOpens = 855, HelpCloses = 857;
		constexpr float PageAcross = 100.0f;
		/** Her coins: their scale, and how far apart. */
		constexpr float PurseScale = 0.6f, PurseAcross = 70.0f;
		constexpr int32 CursorLayer = 1;

		/** The tabs' tracks: their back, then four for each page: it is there, something on it can be cooked, it is the one
		 * shown with something to cook on it, and with nothing. */
		constexpr int32 TabTracks = 4, TabThere = 1, TabCooks = 2, TabShownCooks = 3, TabShown = 4;

		/** The eatings that add to a dish's experience. */
		constexpr int32 NewTimes = 3;

		constexpr std::size_t PortionsLine = 996, ToTakeLine = 997, ExperienceLine = 998, MostHitPointsLine = 1000, HealedLine = 1001;
		constexpr std::string_view AddedWords = " + %d";

		constexpr float NameSpace = 0.5f;
		constexpr std::array<uint8, 4> Cooks{0x50, 0x18, 0x08, 0xF0}, Lacks{0xFF, 0x20, 0x00, 0xF0};
		constexpr std::array<uint8, 3> ToTakeColour{0x50, 0x70, 0x30};
		constexpr std::array<uint8, 4> SavouryPicture{0xFF, 0xA0, 0x20, 0xFF}, SweetPicture{0xF0, 0x70, 0xC0, 0xFF},
			SavouryName{0xC0, 0xAA, 0x80, 0xFF}, SweetName{0xD0, 0xB0, 0xA0, 0xFF};
		/** A price's coin not asked for, and the count of one she has too few of. */
		constexpr std::array<uint8, 4> White{0xFF, 0xFF, 0xFF, 0xFF}, Unasked{0x40, 0x40, 0x40, 0xFF}, Short{200, 30, 30, 0xFF};

		namespace Parameter
		{
			constexpr std::size_t ListX = 6144, ListY = 6145, CursorDown = 6146, LineDown = 6147, NameScale = 6148, NameWidth = 6149,
				NewX = 6150, NewY = 6151, ToTakeX = 6152, ToTakeY = 6153, IconScale = 6154, IconAcross = 6155, IconsX = 6156,
				IconsY = 6157, CoinScale = 6158, CoinAcross = 6159, CoinsX = 6160, CoinsY = 6161, IconsTurn = 6162;
			constexpr std::size_t HelpX = 6163, HelpY = 6164, DishScale = 6165, DishX = 6166, DishY = 6167, NumbersScale = 6171,
				NumbersX = 6172, NumbersY = 6173, AddedX = 6179, MostX = 6184, MostY = 6185, HealedX = 6186, HealedY = 6187;
			constexpr std::size_t PurseX = 6216, PurseY = 6217, CountX = 6428, CountY = 6429, CountScale = 6430;
		}

		/** A price and her purse show the coins against their order. */
		constexpr std::size_t KindAt(std::size_t Place) { return std::size(Restaurant::Coins) - 1 - Place; }

		int32 PageOf(Restaurant::ETable Table)
		{
			return Table == Restaurant::ETable::Cafe ? CafePage : Table == Restaurant::ETable::Kitchen ? KitchenPage : PagePicture;
		}

		/** An ingredient is in her bag or in her box. */
		bool IsThere(int32 Item, const FRefinedPlayer& Player)
		{
			return 0 < Player.Inventory.CountItem(Item) || 0 < Player.ItemBox().CountItem(Item);
		}

		bool CanCook(const RestaurantData::FDish& Dish, const FRefinedPlayer& Player)
		{
			return std::ranges::all_of(Dish.Ingredients, [&Player](int32 Item) { return Item == 0 || IsThere(Item, Player); });
		}

		/** A dish can be had: cooked of what she has, or paid for in coins at a town's table. */
		bool CanHave(const RestaurantData::FDish& Dish, const FRefinedPlayer& Player, bool bInCoins)
		{
			return bInCoins ? FCookMenu::CanPay(Dish, Player) : CanCook(Dish, Player);
		}

		int32 TimesEaten(const RestaurantData::FDish& Dish, const FRefinedPlayer& Player)
		{
			return Player.Progress.DishesEaten[static_cast<std::size_t>(Dish.Recipe - Restaurant::FirstRecipe)];
		}

		/** It is eaten, and has not been often enough to give no more than its own. */
		bool GivesMore(const RestaurantData::FDish& Dish, const FRefinedPlayer& Player)
		{
			return TimesEaten(Dish, Player) < NewTimes && ItemUseData::Uses[Dish.Dish].Use != 0;
		}

		std::string_view NameOf(const RestaurantData::FDish& Dish, const FInterfaceArtwork& Artwork)
		{
			const std::size_t Number = static_cast<std::size_t>(Dish.Dish);
			return Number < Artwork.ItemNames.size() ? std::string_view(Artwork.ItemNames[Number]) : std::string_view();
		}

		std::string Filled(std::string_view Line, int32 Number)
		{
			const FLineFilling Filling = Number;
			return FillLine(Line, {&Filling, 1});
		}

		/** From 0 to 1 and back as the time goes by. */
		float Pulse(float Time) { return std::fabs(std::sin(Time)); }

		FTextWidget& Words(FWidget& Group, const FInterfaceArtwork& Artwork)
		{
			FTextWidget& Made = Group.Carry<FTextWidget>(Artwork, EGameFont::A);
			Made.Down = ETextAlignment::Centre;
			return Made;
		}
	}

	FCookView::FCookView(const FInterfaceArtwork& InArtwork, const FSpriteSheet& Kitchen)
		: Artwork(InArtwork), HelpPanel(Help.Carry<FSpriteWidget>(Artwork, -1)), Gift(Help.Carry<FWidget>()),
		Picture(Gift.Carry<FSpriteWidget>(Kitchen, -1)), DishName(Words(Gift, Artwork)), Numbers(Gift.Carry<FWidget>()),
		Experience(Words(Numbers, Artwork)), Added(Words(Numbers, Artwork)), MostHitPoints(Words(Numbers, Artwork)),
		Healed(Words(Numbers, Artwork)), Page(Root.Carry<FSpriteWidget>(Kitchen, PagePicture)),
		Cursor(Root.Carry<FSpriteWidget>(Kitchen, CursorRests)), Tabs(Root.Carry<FSpriteWidget>(Kitchen, TabsPicture)),
		Names(Root.Carry<FWidget>()), Wanted(Root.Carry<FWidget>()), Choice(Artwork), Missing(Artwork)
	{
		Help.View = HelpView;
		Root.View = MenuView;
		Purse.View = PurseView;
		Purse.SetScale(PurseScale);
		Help.bHidden = Root.bHidden = Purse.bHidden = true;
		Cursor.Layer = CursorLayer;
		Page.Position = Cursor.Position = Tabs.Position = {PageAcross, 0.0f};
		for (FLine& Line : Lines)
		{
			Line.Group = &Names.Carry<FWidget>();
			Line.Name = &Line.Group->Carry<FTextWidget>(Artwork, EGameFont::B);
			Line.Name->Across = Line.Name->Down = ETextAlignment::Centre;
			Line.Name->LetterSpace = NameSpace;
			Line.New = &Line.Group->Carry<FSpriteWidget>(Kitchen, NewMark);
			Line.ToTake = &Line.Group->Carry<FSpriteWidget>(Kitchen, ToTakeMark);
			Line.ToTake->SetFog(0xFF, ToTakeColour);
		}
		for (FMarkedIcon*& Icon : Icons)
		{
			Icon = &Wanted.Carry<FMarkedIcon>(Artwork);
		}
		MakeCoins(Prices, Wanted);
		MakeCoins(Held, Purse);
	}

	void FCookView::MakeCoins(std::array<FCoin, CoinKinds>& Made, FWidget& Carrier)
	{
		for (FCoin& Coin : Made)
		{
			Coin.Group = &Carrier.Carry<FWidget>();
			Coin.Icon = &Coin.Group->Carry<FItemIcon>(Artwork);
			Coin.Count = &Coin.Group->Carry<FTextWidget>(Artwork, EGameFont::C);
			Coin.Count->Across = Coin.Count->Down = ETextAlignment::Centre;
			Coin.Count->bShadow = true;
		}
	}

	void FCookView::ShowLine(const FLine& Line, const RestaurantData::FDish& Dish, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		std::string Name(NameOf(Dish, Artwork));
		const bool bToTake = Restaurant::IsTakenAway(Dish.Dish);
		if (const int32 Whole = WholePortions(Dish.Dish); bToTake && 0 < Whole)
		{
			const FLineFilling Portions[] = {PortionsLeft(Dish.Dish), Whole};
			Name += FillLine(Artwork.Line(PortionsLine), Portions);
		}
		Line.Name->SetScale(Parameters.Float(Parameter::NameScale));
		Line.Name->MostWidth = Parameters.Float(Parameter::NameWidth);
		Line.Name->SetText(Name);
		Line.Name->Colour.FadeTo(CanHave(Dish, Frame.Player, bInCoins) ? Cooks : Lacks, 0);
		// A town's table counts no times eaten.
		Line.New->bHidden = bInCoins || !GivesMore(Dish, Frame.Player);
		Line.New->Position = {Parameters.Float(Parameter::NewX), Parameters.Float(Parameter::NewY)};
		if (!Line.New->bHidden)
		{
			Line.New->SetTrackKey(0, NewTimes - 1 - TimesEaten(Dish, Frame.Player));
			Line.New->PauseTrack(0);
		}
		Line.ToTake->bHidden = !bToTake;
		Line.ToTake->Position = {Parameters.Float(Parameter::ToTakeX), Parameters.Float(Parameter::ToTakeY)};
	}

	void FCookView::ShowPage(const FCookMenu& Menu, const FInterfaceFrame& Frame)
	{
		const std::span<const std::size_t> Listed = Menu.Listed();
		const auto DishAt = [&Listed](std::size_t Row) -> const RestaurantData::FDish& { return RestaurantData::Dishes[Listed[Row]]; };
		const float LineDown = Frame.Objects.Parameters().Float(Parameter::LineDown);
		const std::size_t First = static_cast<std::size_t>(Menu.Page()) * PageLines;
		for (std::size_t Index = 0; Index < PageLines; ++Index)
		{
			const FLine& Line = Lines[Index];
			Line.Group->Position = {0.0f, static_cast<float>(Index) * LineDown};
			Line.Group->bHidden = Listed.size() <= First + Index;
			if (!Line.Group->bHidden)
			{
				ShowLine(Line, DishAt(First + Index), Frame);
			}
		}
		Tabs.HideTracks();
		Tabs.ShowTrack(0);
		for (int32 Number = 0; Number < Menu.Pages(); ++Number)
		{
			const std::size_t From = static_cast<std::size_t>(Number) * PageLines, To = std::min(From + PageLines, Listed.size());
			bool bCooks = false;
			for (std::size_t Row = From; Row < To && !bCooks; ++Row)
			{
				bCooks = CanHave(DishAt(Row), Frame.Player, bInCoins);
			}
			Tabs.ShowTrack(Number * TabTracks + TabThere);
			Tabs.ShowTrack(Number * TabTracks + TabCooks, bCooks);
			if (Number == Menu.Page())
			{
				Tabs.ShowTrack(Number * TabTracks + (bCooks ? TabShownCooks : TabShown));
			}
		}
	}

	void FCookView::ShowIngredients(const RestaurantData::FDish& Dish, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const float Across = Parameters.Float(Parameter::IconAcross);
		const auto Count = std::ranges::count_if(Dish.Ingredients, [](int32 Item) { return Item != 0; });
		const float Half = std::trunc(static_cast<float>(Count - 1) * Across * 0.5f);
		std::size_t Place = 0;
		for (FMarkedIcon* Icon : Icons)
		{
			Icon->bHidden = true;
		}
		for (const FCoin& Coin : Prices)
		{
			Coin.Group->bHidden = true;
		}
		for (const int32 Item : Dish.Ingredients)
		{
			if (Item == 0)
			{
				continue;
			}
			FMarkedIcon& Icon = *Icons[Place];
			Icon.bHidden = false;
			Icon.Position = {(static_cast<float>(Place) - 1.0f) * Across - Half, 0.0f};
			Icon.SetScale(Parameters.Float(Parameter::IconScale));
			Icon.Show({Item, 0}, IsThere(Item, Frame.Player) ? FMarkedIcon::EMark::Allowed : FMarkedIcon::EMark::Barred, Frame);
			++Place;
		}
	}

	void FCookView::ShowPrices(const RestaurantData::FDish& Dish, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const float Across = Parameters.Float(Parameter::CoinAcross);
		const float Half = std::trunc(static_cast<float>(CoinKinds - 1) * Across * 0.5f);
		for (FMarkedIcon* Icon : Icons)
		{
			Icon->bHidden = true;
		}
		for (std::size_t Place = 0; Place < Prices.size(); ++Place)
		{
			const std::size_t Kind = KindAt(Place);
			const uint32 Price = Dish.Coins[Kind];
			const FCoin& Coin = Prices[Place];
			Coin.Group->bHidden = false;
			Coin.Group->Position = {(static_cast<float>(Place) - 1.0f) * Across - Half, 0.0f};
			Coin.Group->SetScale(Parameters.Float(Parameter::CoinScale));
			ShowCoin(Coin, Place, Price, Frame);
			Coin.Group->Colour.FadeTo(Price == 0 ? Unasked : White, 0);
			const bool bShort = 0 < Price && Frame.Player.Inventory.CountItem(Restaurant::Coins[Kind]) < Price;
			Coin.Count->Colour.FadeTo(bShort ? Short : White, 0);
		}
	}

	void FCookView::ShowPurse(const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Purse.Position = {Parameters.Float(Parameter::PurseX), Parameters.Float(Parameter::PurseY)};
		for (std::size_t Place = 0; Place < Held.size(); ++Place)
		{
			Held[Place].Group->Position = {static_cast<float>(Place) * PurseAcross, 0.0f};
			ShowCoin(Held[Place], Place, Frame.Player.Inventory.CountItem(Restaurant::Coins[KindAt(Place)]), Frame);
		}
	}

	void FCookView::ShowCoin(const FCoin& Coin, std::size_t Place, uint32 Count, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Coin.Icon->Show(Restaurant::Coins[KindAt(Place)], 0, Frame.Objects.FrameCount());
		Coin.Count->Position = {Parameters.Float(Parameter::CountX), Parameters.Float(Parameter::CountY)};
		Coin.Count->SetScale(Parameters.Float(Parameter::CountScale));
		Coin.Count->SetText(std::to_string(Count));
	}

	void FCookView::ShowGift(const RestaurantData::FDish& Dish, uint32 Waited, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const auto At = [&Parameters](std::size_t X, std::size_t Y)
		{
			return std::array<float, 2>{Parameters.Float(X), Parameters.Float(Y)};
		};
		Gift.Position = At(Parameter::HelpX, Parameter::HelpY);
		const bool bSavoury = Restaurant::IsSavoury(Dish.Dish);
		Picture.Change(Dish.Picture);
		Picture.Colour.FadeTo(bSavoury ? SavouryPicture : SweetPicture, 0);
		DishName.SetText(std::string(NameOf(Dish, Artwork))
			+ (Restaurant::IsTakenAway(Dish.Dish) ? std::string(Artwork.Line(ToTakeLine)) : std::string()));
		DishName.Position = At(Parameter::DishX, Parameter::DishY);
		DishName.SetScale(Parameters.Float(Parameter::DishScale));
		DishName.Colour.FadeTo(bSavoury ? SavouryName : SweetName, 0);

		const std::optional<Restaurant::FMealGift> Given = Restaurant::MealOf(Dish.Dish, TimesEaten(Dish, Frame.Player) + 1,
			Frame.Objects.Settings.bSecondGame, Parameters, bInCoins);
		Numbers.bHidden = !Given;
		if (!Given)
		{
			return;
		}
		Numbers.Position = At(Parameter::NumbersX, Parameter::NumbersY);
		Numbers.SetScale(Parameters.Float(Parameter::NumbersScale));
		Experience.SetText(Filled(Artwork.Line(ExperienceLine), static_cast<int32>(Given->Experience)));
		Added.bHidden = bInCoins || !GivesMore(Dish, Frame.Player);
		Added.SetText(Filled(AddedWords, static_cast<int32>(Given->Added)));
		Added.Position = {Parameters.Float(Parameter::AddedX) + Experience.Width(), 0.0f};
		const uint8 Glow = static_cast<uint8>(Pulse(static_cast<float>(Waited) / 25.0f) * 135.0f + 120.0f);
		Added.Colour.FadeTo({Glow, Glow, 100, 0xFF}, 0);
		MostHitPoints.SetText(Filled(Artwork.Line(MostHitPointsLine), Given->MostHitPoints));
		MostHitPoints.Position = At(Parameter::MostX, Parameter::MostY);
		Healed.SetText(Filled(Artwork.Line(HealedLine), Given->Healed));
		Healed.Position = At(Parameter::HealedX, Parameter::HealedY);
	}

	void FCookView::Follow(const FCookMenu& Menu, const FInterfaceFrame& Frame)
	{
		const uint16 Current = Menu.Step();
		const bool bLeaves = Current == ScreenStep::Closing, bStands = ScreenStep::Opening < Current && !bLeaves;
		Help.bHidden = Root.bHidden = Current < ScreenStep::Opening;
		bInCoins = Restaurant::PaidInCoins(Menu.Table());
		Purse.bHidden = Root.bHidden || !bInCoins;
		Choice.Follow(Menu.Ingredients(), Menu.SlideAcross(), Frame);
		Missing.Follow(Menu.Missing(), Frame);
		if (Root.bHidden)
		{
			LastLine = LastPage = -1;
			HelpPanel.Change(-1);
			return;
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Root.Position = {Menu.SlideAcross(), 0.0f};
		Page.Change(PageOf(Menu.Table()));
		Tabs.Change(bInCoins ? PriceTabs : TabsPicture);
		if (bInCoins)
		{
			ShowPurse(Frame);
		}
		HelpPanel.Change(bLeaves ? HelpCloses : bStands ? HelpOpens : -1);
		Gift.bHidden = !bStands;
		Names.Position = {Parameters.Float(Parameter::ListX), Parameters.Float(Parameter::ListY)};
		Wanted.Position = bInCoins ? std::array{Parameters.Float(Parameter::CoinsX), Parameters.Float(Parameter::CoinsY)}
			: std::array{Parameters.Float(Parameter::IconsX), Parameters.Float(Parameter::IconsY)};
		Wanted.Turn = Parameters.Float(Parameter::IconsTurn);
		Cursor.Position[1] = Names.Position[1] + static_cast<float>(Menu.Line()) * Parameters.Float(Parameter::LineDown)
			+ Parameters.Float(Parameter::CursorDown);
		if (Menu.Line() != LastLine || Menu.Page() != LastPage)
		{
			Cursor.Restart(Menu.CursorAnimation());
		}
		Cursor.Change(Menu.CursorAnimation());
		LastLine = Menu.Line();
		LastPage = Menu.Page();
		for (std::size_t Index = 0; Index < Lines.size(); ++Index)
		{
			const bool bChosen = static_cast<int32>(Index) == Menu.Line();
			Lines[Index].New->SetScale(bChosen ? 1.0f + 0.2f * Pulse(static_cast<float>(Frame.Objects.FrameCount()) / 60.0f) : 1.0f);
		}
		// As it goes, it stands as it was, though her order has been taken out of her bag.
		const std::size_t Row = static_cast<std::size_t>(Menu.Page()) * PageLines + static_cast<std::size_t>(Menu.Line());
		if (bLeaves || Menu.Listed().size() <= Row)
		{
			return;
		}
		ShowPage(Menu, Frame);
		const RestaurantData::FDish& Chosen = RestaurantData::Dishes[Menu.Listed()[Row]];
		if (bInCoins)
		{
			ShowPrices(Chosen, Frame);
		}
		else
		{
			ShowIngredients(Chosen, Frame);
		}
		ShowGift(Chosen, Menu.Sequence.Ages()[1], Frame);
	}

	void FCookView::Draw(FDisplayList& List)
	{
		Help.Draw(List);
		Root.Draw(List);
		Purse.Draw(List);
		Choice.Draw(List);
		Missing.Draw(List);
	}

	void FCookView::Step()
	{
		Help.Step();
		Root.Step();
		Purse.Step();
		Choice.Step();
		Missing.Step();
	}
}

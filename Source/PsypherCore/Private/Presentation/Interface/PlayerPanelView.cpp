#include "Presentation/Interface/PlayerPanelView.h"

#include "Presentation/Interface/AtticView.h"
#include "Presentation/Interface/InterfaceLines.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 PanelView = 61;
		/** The marks of a skill to raise and an ability to learn (the interface's), the gold's two pictures and the three
		 * coins' (the items'). */
		constexpr std::array<int32, 7> SignAnimations{0x2FE, 0x2FF, 0x2D2, 0x2D5, 0x2C9, 0x2CC, 0x2CF};
		/** The lines of the experience still wanting, of the books by the stage's mode, and of the difficulties. */
		constexpr std::size_t ToNextLine = 0x9F, FirstBookLine = 0x349, FirstDifficultyLine = 0x9A;
		/** A count after its times sign; the gold. */
		constexpr std::string_view Times = "@s(0.8)@Y(10.0)\xC3\x97@/Y@/s%d", GoldFigure = "%dG";
		/** Her bag's places that may hold keys. */
		constexpr int32 FirstKeyPlace = 17, LastKeyPlace = 32;
		constexpr float KeySpacing = 55.0f;

		namespace Parameter
		{
			/** PLAYERINFO: the plates' places, then each figure's (level, hit points, phozon points, experience, the six
			 * of her status), the stock's and the skill points', the two marks', the gold's and the coins' counts', the
			 * gold's two pictures and the coins', the book's texts' width, the book's name, its chapter
			 * and her place, each with its scale, the two times played, the difficulty, the keys and their counts. */
			constexpr std::size_t Plates = 6446, Figures = 6452, Stock = 6472, SkillPoints = 6474, Marks = 6476;
			constexpr std::size_t Gold = 6480, CoinCounts = 6482, GoldPictures = 6488, BookWidth = 6498, BookName = 6499;
			constexpr std::size_t BookScale = 6501, Chapter = 6502, ChapterScale = 6504, PlaceName = 6505, PlaceScale = 6507;
			constexpr std::size_t GameTime = 6508, BookTime = 6510, Difficulty = 6512, Keys = 6514, KeyCount = 6516;
		}

		std::array<float, 2> PlaceAt(const FRefinedParameters& Parameters, std::size_t First)
		{
			return {Parameters.Float(First), Parameters.Float(First + 1)};
		}
	}

	FPlayerPanelView::FPlayerPanelView(const FInterfaceArtwork& InArtwork) : Artwork(InArtwork)
	{
		Root.View = PanelView;
		for (FPlate& Plate : Plates)
		{
			Plate.Group = &Root.Carry<FWidget>();
			Plate.Picture = &Plate.Group->Carry<FSpriteWidget>(Artwork, -1);
			Plate.Words = &Plate.Group->Carry<FWidget>();
			Plate.Words->bHidden = true;
		}
		for (std::size_t Index = 0; Index < Figures.size(); ++Index)
		{
			FTextWidget& Text = Plates[FPlayerPanel::Figures].Words->Carry<FTextWidget>(Artwork, EGameFont::C);
			Text.SetScale(Index == 0 ? 0.65f : 0.5f);
			Text.Across = Index == 3 ? ETextAlignment::Start : ETextAlignment::Centre;
			Figures[Index] = &Text;
		}
		FWidget& Purses = *Plates[FPlayerPanel::Purse].Words;
		for (std::size_t Index = 0; Index < Purse.size(); ++Index)
		{
			FTextWidget& Text = Purses.Carry<FTextWidget>(Artwork, EGameFont::C);
			Text.SetScale(0.5f);
			Text.Across = Index < 2 ? ETextAlignment::Start : Index == 2 ? ETextAlignment::End : ETextAlignment::Centre;
			Purse[Index] = &Text;
		}
		for (std::size_t Index = 0; Index < Signs.size(); ++Index)
		{
			FSpriteWidget& Sign = Index < 2 ? Purses.Carry<FSpriteWidget>(Artwork, SignAnimations[Index])
				: Purses.Carry<FSpriteWidget>(Artwork.Items, SignAnimations[Index]);
			if (Index == 2 || Index == 3)
			{
				Sign.SetScale(0.8f);
			}
			Signs[Index] = &Sign;
		}
		Keys = &Purses.Carry<FWidget>();
		Keys->SetScale(0.8f);
		for (std::size_t Index = 0; Index < MostKeys; ++Index)
		{
			FKey& Key = KeyRow[Index];
			Key.Icon = &Keys->Carry<FItemIcon>(Artwork);
			Key.Icon->Position = {KeySpacing * static_cast<float>(Index), 0.0f};
			Key.Icon->SetScale(0.8f);
			Key.Count = &Key.Icon->Carry<FTextWidget>(Artwork, EGameFont::C);
			Key.Count->SetScale(0.65f);
		}
		FWidget& Book = *Plates[FPlayerPanel::Book].Words;
		for (FTextWidget** Words : {&BookName, &Chapter, &PlaceName})
		{
			*Words = &Book.Carry<FTextWidget>(Artwork, EGameFont::A);
			(*Words)->Across = ETextAlignment::Centre;
		}
		for (FTextWidget** Told : {&Difficulty, &GameTime, &BookTime})
		{
			*Told = &Book.Carry<FTextWidget>(Artwork, EGameFont::C);
			(*Told)->SetScale(0.5f);
		}
		Difficulty->Across = ETextAlignment::Centre;
	}

	void FPlayerPanelView::GatherKeys(const FInterfaceFrame& Frame)
	{
		const std::span<const int32> RoundKeys = Frame.Objects.Settings.RoundKeys;
		KeyCount = 0;
		for (int32 Place = FirstKeyPlace; Place <= LastKeyPlace && KeyCount < MostKeys; ++Place)
		{
			const FInventoryItem* Record = Frame.Player.Inventory.RecordAt(Place);
			if (Record != nullptr && FPlayerInventory::Present(*Record)
				&& (Record->Item == ItemNumber::ChestKey || std::ranges::find(RoundKeys, Record->Item) != RoundKeys.end()))
			{
				KeyItems[KeyCount++] = Record->Item;
			}
		}
	}

	void FPlayerPanelView::Follow(const FPlayerPanel& Panel, const FInterfaceFrame& Frame)
	{
		const uint16 Step = Panel.Step();
		if (Step == ScreenStep::Opening && LastStep != ScreenStep::Opening)
		{
			GatherKeys(Frame);
		}
		LastStep = Step;
		bShown = ScreenStep::Closed < Step && !Panel.Hidden();
		if (!bShown)
		{
			return;
		}
		FollowPlates(Panel, Frame);
		Write(Panel, Frame);
	}

	void FPlayerPanelView::FollowPlates(const FPlayerPanel& Panel, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		for (int32 Index = 0; Index < FPlayerPanel::PlateCount; ++Index)
		{
			FPlate& Plate = Plates[static_cast<std::size_t>(Index)];
			Plate.Group->Position = PlaceAt(Parameters, Parameter::Plates + 2 * static_cast<std::size_t>(Index));
			Plate.Words->bHidden = !Panel.WordsShown();
			const int32 Playing = Panel.Plate(Index).Playing();
			if (Playing == Plate.Shown)
			{
				continue;
			}
			Plate.Shown = Playing;
			Plate.Picture->Change(Playing);
			if (!Panel.Running())
			{
				continue;
			}
			// At rest the first stands as far through as her experience has come toward her next level, the second
			// shows her skill points' place only with her abilities open, the third the stage's level.
			switch (Index)
			{
			case FPlayerPanel::Figures:
				Plate.Picture->StandAt(FPlayerPanel::Tell(Frame.Player).Share);
				Plate.Picture->PauseTracks();
				break;
			case FPlayerPanel::Purse:
				Plate.Picture->ShowTrack(2, Panel.AbilitiesOpen());
				break;
			default:
				Plate.Picture->PauseTracks();
				Plate.Picture->SetTrackKey(1, Frame.Objects.Settings.StageLevel);
				break;
			}
		}
	}

	void FPlayerPanelView::Write(const FPlayerPanel& Panel, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const FPlayerFigures Told = FPlayerPanel::Tell(Frame.Player);
		const std::array<float, 10> Values{Told.Level, Told.HitPoints, Told.PhozonPoints, Told.ToNext, Told.Strength,
			Told.Dexterity, Told.Attack, Told.Constitution, Told.Luck, Told.Defence};
		for (std::size_t Index = 0; Index < Figures.size(); ++Index)
		{
			FTextWidget& Text = *Figures[Index];
			Text.Position = PlaceAt(Parameters, Parameter::Figures + 2 * Index);
			if (Index == 1 || Index == 2)
			{
				const std::array<FLineFilling, 2> OfMost{Values[Index], Index == 1 ? Told.MostHitPoints : Told.MostPhozonPoints};
				Text.SetText(FillLine("%.f/%.f", OfMost));
				continue;
			}
			const FLineFilling Value = Values[Index];
			Text.SetText(FillLine(Index == 3 ? Artwork.Line(ToNextLine) : "%.f", {&Value, 1}));
		}

		const std::array<int32, 6> Counts{Told.Stock, Told.SkillPoints, Told.Gold, Told.Coins[0], Told.Coins[1], Told.Coins[2]};
		const std::array<std::size_t, 6> Places{Parameter::Stock, Parameter::SkillPoints, Parameter::Gold,
			Parameter::CoinCounts, Parameter::CoinCounts + 2, Parameter::CoinCounts + 4};
		for (std::size_t Index = 0; Index < Purse.size(); ++Index)
		{
			FTextWidget& Text = *Purse[Index];
			Text.Position = PlaceAt(Parameters, Places[Index]);
			const FLineFilling Count = Counts[Index];
			Text.SetText(FillLine(Index == 2 ? GoldFigure : Times, {&Count, 1}));
		}
		Purse[1]->bHidden = !Panel.AbilitiesOpen();
		for (std::size_t Index = 0; Index < Signs.size(); ++Index)
		{
			Signs[Index]->Position = PlaceAt(Parameters,
				Index < 2 ? Parameter::Marks + 2 * Index : Parameter::GoldPictures + 2 * (Index - 2));
		}
		Signs[0]->bHidden = !Panel.SkillRaisable();
		Signs[1]->bHidden = !Panel.AbilityLearnable();

		Keys->Position = PlaceAt(Parameters, Parameter::Keys);
		for (std::size_t Index = 0; Index < MostKeys; ++Index)
		{
			FKey& Key = KeyRow[Index];
			Key.Icon->bHidden = KeyCount <= Index;
			if (Key.Icon->bHidden)
			{
				continue;
			}
			Key.Icon->Show(KeyItems[Index], 0, Frame.Objects.FrameCount());
			Key.Count->Position = PlaceAt(Parameters, Parameter::KeyCount);
			const FLineFilling Count = static_cast<int32>(Frame.Player.Inventory.CountItem(KeyItems[Index]));
			Key.Count->SetText(FillLine(Times, {&Count, 1}));
		}

		const float Width = Parameters.Float(Parameter::BookWidth);
		const int32 Mode = Frame.Objects.Settings.StageMode;
		const auto Put = [&](FTextWidget& Words, std::size_t Place, std::size_t Scale)
		{
			Words.Position = PlaceAt(Parameters, Place);
			Words.SetScale(Parameters.Float(Scale));
			Words.MostWidth = Width;
		};
		Put(*BookName, Parameter::BookName, Parameter::BookScale);
		Put(*Chapter, Parameter::Chapter, Parameter::ChapterScale);
		Put(*PlaceName, Parameter::PlaceName, Parameter::PlaceScale);
		BookName->SetText(0 <= Mode ? Artwork.Line(FirstBookLine + static_cast<std::size_t>(Mode)) : std::string_view());
		Chapter->SetText(ChapterLine(Artwork, Panel.BookStands));
		const int32 Place = Panel.BookStands.Place;
		PlaceName->SetText(0 <= Place ? Artwork.Line(static_cast<std::size_t>(Place)) : std::string_view());
		GameTime->Position = PlaceAt(Parameters, Parameter::GameTime);
		GameTime->SetText(PanelTimeLine(Panel.GameFrames));
		BookTime->Position = PlaceAt(Parameters, Parameter::BookTime);
		BookTime->SetText(PanelTimeLine(Panel.BookStands.Frames));
		Difficulty->Position = PlaceAt(Parameters, Parameter::Difficulty);
		Difficulty->MostWidth = Width;
		Difficulty->SetText(Artwork.Line(FirstDifficultyLine + static_cast<std::size_t>(Frame.Objects.Settings.Difficulty)));
	}

	void FPlayerPanelView::Draw(FDisplayList& List)
	{
		if (bShown)
		{
			Root.Draw(List);
		}
	}

	void FPlayerPanelView::Step()
	{
		if (bShown)
		{
			Root.Step();
		}
	}
}

#include "Presentation/Interface/EquipView.h"

#include "Presentation/Interface/InterfaceLines.h"
#include "Simulation/Data/EquipmentData.h"
#include "Simulation/Interface/EquipScreen.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 ScreenView = 61;
		constexpr int32 SliderPicture = 715, PlaceCursorPicture = 714, ListCursorPicture = 713;
		/** The panel's marks over and under a list longer than it shows. */
		constexpr int32 FirstMoreTrack = 3, LastMoreTrack = 4;
		constexpr std::size_t NoneLine = 754;

		/** An icon of the list's is a little smaller, and the words that there is none stand an icon further. */
		constexpr float ListIconScale = 0.9f, NothingAcross = 64.0f;
		/** Her figures: four a line, so far apart, each number ending so far from its name. */
		constexpr int32 FiguresALine = 4;
		constexpr float FigureAcross = 170.0f, FigureDown = 32.0f, NumberAcross = 120.0f;
		constexpr std::array<float, 2> MarkPlace{-20.0f, 5.0f};

		constexpr std::array<uint8, 4> White{0xFF, 0xFF, 0xFF, 0xFF}, Higher{0x00, 0xFF, 0xFF, 0xFF}, Lower{0xFF, 0x00, 0x00, 0xFF};

		/** The name of the place changing over goes for two frames in five. */
		constexpr uint32 BlinkFrames = 5, BlinkGone = 2;

		/** The kinds of bonus that are told each by itself, and the one whose values are parts over the whole. */
		constexpr int32 AloneKind = 17, RateKind = 3, NoKind = 30;

		/** Her most hit points, attack, endurance and strike's offence; her most phozon points, defence, luck and
		 * resistance: as each language shortens them, in the languages' order. */
		constexpr const char* FigureWords[][8] = {
			{"HP", "STR", "DEX", "ATK", "PP", "CON", "LUC", "DEF"},
			{"PV", "FOR", "DEX", "ATQ", "PP", "CON", "CHA", "D\xC3\x89" "F"},
			{"LP", "KRF", "GES", "ANG", "PP", "KON", "GLK", "ABW"},
			{"PV", "STR", "DEX", "ATT", "PP", "CON", "LUC", "DIF"},
			{"PV", "FUE", "VEL", "ATQ", "PP", "CON", "SUE", "DEF"},
		};

		namespace Parameter
		{
			constexpr std::size_t Scale = 6230, WornX = 6231, WornY = 6232, WornListX = 6233, WornListY = 6234, WornDown = 6235,
				WornIconX = 6236, WornIconY = 6237, WornNameX = 6238, WornNameY = 6239, WornNameWidth = 6240, WornValueX = 6241,
				WornValueY = 6242, StatusX = 6243, StatusY = 6244, StatusScale = 6245, FiguresX = 6246, FiguresY = 6247, FiguresScale = 6248,
				BonusesX = 6249, BonusesY = 6250, BonusesScale = 6251, BonusDown = 6252, BonusWidth = 6253, BagX = 6254, BagY = 6255,
				BagListX = 6256, BagListY = 6257, BagDown = 6258, BagIconX = 6259, BagIconY = 6260, BagNameX = 6261, BagNameY = 6262,
				BagNameWidth = 6263, BagValueX = 6264, BagValueY = 6265, PlaceCursorDown = 6266, ListCursorDown = 6267;
		}

		FTextWidget& Words(FWidget& Group, const FInterfaceArtwork& Artwork, EGameFont Font, ETextAlignment Across, ETextAlignment Down)
		{
			FTextWidget& Made = Group.Carry<FTextWidget>(Artwork, Font);
			Made.Across = Across;
			Made.Down = Down;
			return Made;
		}

		const EquipmentData::FAccessory* AccessoryOf(int32 Item)
		{
			const std::size_t Index = static_cast<std::size_t>(Item - EquipmentData::FirstItem);
			return Index < std::size(EquipmentData::Accessories) ? &EquipmentData::Accessories[Index] : nullptr;
		}
	}

	FEquipView::FEquipView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Panel(Root.Carry<FSpriteWidget>(Artwork, -1)), Inside(Root.Carry<FWidget>()),
		Slider(Inside.Carry<FSpriteWidget>(Artwork, SliderPicture)), PlaceCursor(Inside.Carry<FSpriteWidget>(Artwork, PlaceCursorPicture)),
		ListCursor(Inside.Carry<FSpriteWidget>(Artwork, ListCursorPicture)),
		FromCursor(Inside.Carry<FSpriteWidget>(Artwork, PlaceCursorPicture)), Contents(Inside.Carry<FWidget>()),
		Worn(Contents.Carry<FWidget>()), WornList(Worn.Carry<FWidget>()), Status(Contents.Carry<FWidget>()),
		FigureList(Status.Carry<FWidget>()), BonusList(Status.Carry<FWidget>()), Bag(Contents.Carry<FWidget>()),
		BagList(Bag.Carry<FWidget>()),
		Nothing(Words(BagList, Artwork, EGameFont::A, ETextAlignment::Start, ETextAlignment::Centre))
	{
		Root.View = ScreenView;
		Root.bHidden = true;
		for (std::size_t Index = 0; Index < Places; ++Index)
		{
			WornRows.push_back(MakeRow(WornList));
		}
		for (std::size_t Index = 0; Index < ShownRows; ++Index)
		{
			BagRows.push_back(MakeRow(BagList));
			BagRows.back().Icon->SetScale(ListIconScale);
		}
		Nothing.SetText(Artwork.Line(NoneLine));
		Nothing.Position = {NothingAcross, 0.0f};
		for (std::size_t Index = 0; Index < FigureCount; ++Index)
		{
			const int32 Number = static_cast<int32>(Index);
			const std::array<float, 2> At{static_cast<float>(Number % FiguresALine) * FigureAcross,
				static_cast<float>(Number / FiguresALine) * FigureDown};
			FigureNames.push_back(&Words(FigureList, Artwork, EGameFont::A, ETextAlignment::Start, ETextAlignment::Start));
			FigureNames.back()->Position = At;
			FigureNames.back()->SetText(FigureWords[Artwork.WordsPlace()][Index]);
			Figures.push_back(&Words(FigureList, Artwork, EGameFont::A, ETextAlignment::End, ETextAlignment::Start));
			Figures.back()->Position = {At[0] + NumberAcross, At[1]};
		}
		for (std::size_t Index = 0; Index < MostBonuses; ++Index)
		{
			FBonus& Bonus = Bonuses.emplace_back();
			Bonus.Group = &BonusList.Carry<FWidget>();
			Bonus.Mark = &Words(*Bonus.Group, Artwork, EGameFont::B, ETextAlignment::Start, ETextAlignment::Start);
			Bonus.Line = &Words(*Bonus.Group, Artwork, EGameFont::B, ETextAlignment::Start, ETextAlignment::Start);
			Bonus.Mark->Position = MarkPlace;
			Bonus.Mark->bShadow = Bonus.Line->bShadow = true;
			Bonus.Mark->SetText("*");
		}
	}

	FEquipView::FRow FEquipView::MakeRow(FWidget& List)
	{
		FRow Row;
		Row.Group = &List.Carry<FWidget>();
		Row.Icon = &Row.Group->Carry<FItemWidget>(Artwork);
		Row.Name = &Words(*Row.Group, Artwork, EGameFont::A, ETextAlignment::Start, ETextAlignment::Centre);
		Row.Resistance = &Words(*Row.Group, Artwork, EGameFont::A, ETextAlignment::End, ETextAlignment::Centre);
		return Row;
	}

	void FEquipView::ShowRow(const FRow& Row, const FInventoryItem* Record, bool bWorn, const FInterfaceFrame& Frame)
	{
		Row.Icon->Show(Record, bWorn, Frame.Objects.FrameCount());
		const EquipmentData::FAccessory* Accessory = Record != nullptr ? AccessoryOf(Record->Item) : nullptr;
		Row.Name->SetText(Accessory != nullptr && static_cast<std::size_t>(Record->Item) < Artwork.ItemNames.size()
			? std::string_view(Artwork.ItemNames[static_cast<std::size_t>(Record->Item)]) : Artwork.Line(NoneLine));
		Row.Resistance->SetText(Accessory != nullptr ? PaddedNumber(static_cast<int32>(Accessory->Resistance), 2) : std::string());
	}

	FEquipView::FFigures FEquipView::FiguresOf(const FRefinedPlayer& Player)
	{
		return {static_cast<float>(Player.MostHitPoints()), Player.AttackPower(), Player.Endurance(), Player.StrikeOffence(),
			Player.MostOfPhozonPoints(), Player.DefencePower(), Player.CurrentLuck(),
			Player.Status().Resistance + Player.WornResistance()};
	}

	void FEquipView::Place(const FRefinedParameters& Parameters)
	{
		const auto At = [&Parameters](std::size_t X, std::size_t Y) -> std::array<float, 2>
		{
			return {Parameters.Float(X), Parameters.Float(Y)};
		};
		Contents.SetScale(Parameters.Float(Parameter::Scale));
		Worn.Position = At(Parameter::WornX, Parameter::WornY);
		WornList.Position = At(Parameter::WornListX, Parameter::WornListY);
		Status.Position = At(Parameter::StatusX, Parameter::StatusY);
		Status.SetScale(Parameters.Float(Parameter::StatusScale));
		FigureList.Position = At(Parameter::FiguresX, Parameter::FiguresY);
		FigureList.SetScale(Parameters.Float(Parameter::FiguresScale));
		BonusList.Position = At(Parameter::BonusesX, Parameter::BonusesY);
		BonusList.SetScale(Parameters.Float(Parameter::BonusesScale));
		Bag.Position = At(Parameter::BagX, Parameter::BagY);
		BagList.Position = At(Parameter::BagListX, Parameter::BagListY);
		for (std::size_t Index = 0; Index < WornRows.size(); ++Index)
		{
			const FRow& Row = WornRows[Index];
			Row.Group->Position = {0.0f, static_cast<float>(Index) * Parameters.Float(Parameter::WornDown)};
			Row.Icon->Position = At(Parameter::WornIconX, Parameter::WornIconY);
			Row.Name->Position = At(Parameter::WornNameX, Parameter::WornNameY);
			Row.Name->MostWidth = Parameters.Float(Parameter::WornNameWidth);
			Row.Resistance->Position = At(Parameter::WornValueX, Parameter::WornValueY);
		}
		for (std::size_t Index = 0; Index < BagRows.size(); ++Index)
		{
			const FRow& Row = BagRows[Index];
			Row.Group->Position = {0.0f, static_cast<float>(Index) * Parameters.Float(Parameter::BagDown)};
			Row.Icon->Position = At(Parameter::BagIconX, Parameter::BagIconY);
			Row.Name->Position = At(Parameter::BagNameX, Parameter::BagNameY);
			Row.Name->MostWidth = Parameters.Float(Parameter::BagNameWidth);
			Row.Resistance->Position = At(Parameter::BagValueX, Parameter::BagValueY);
		}
		for (std::size_t Index = 0; Index < Bonuses.size(); ++Index)
		{
			Bonuses[Index].Group->Position = {0.0f, static_cast<float>(Index) * Parameters.Float(Parameter::BonusDown)};
			Bonuses[Index].Line->MostWidth = Parameters.Float(Parameter::BonusWidth);
		}
	}

	void FEquipView::FollowPlaces(const FEquipScreen& Screen, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const bool bChanging = Screen.Step() == FEquipScreen::Changing;
		// What is tried on from the list stays in the list until it is taken.
		if (Screen.Step() != FEquipScreen::AtList && !bChanging)
		{
			for (std::size_t Index = 0; Index < WornRows.size(); ++Index)
			{
				ShowRow(WornRows[Index], Frame.Player.Inventory.WornIn(static_cast<int32>(Index)), true, Frame);
			}
		}
		PlaceCursor.bHidden = Screen.Step() == FEquipScreen::AtList;
		FromCursor.bHidden = !bChanging;
		const float Down = Parameters.Float(Parameter::PlaceCursorDown);
		PlaceCursor.Position = {0.0f, Down * static_cast<float>(Screen.Place())};
		FromCursor.Position = {0.0f, Down * static_cast<float>(std::max(Screen.Chosen(), 0))};
		Blinks = bChanging ? Blinks + 1 : 0;
		for (std::size_t Index = 0; Index < WornRows.size(); ++Index)
		{
			WornRows[Index].Name->bHidden = bChanging && static_cast<int32>(Index) == Screen.Chosen() && Blinks % BlinkFrames < BlinkGone;
		}
	}

	void FEquipView::FollowList(const FEquipScreen& Screen, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const FPlayerInventory& Inventory = Frame.Player.Inventory;
		const int32 Count = static_cast<int32>(Screen.List().size()), Rows = static_cast<int32>(ShownRows);
		Top = std::clamp(std::clamp(Top, Screen.Row() - Rows + 1, Screen.Row()), 0, std::max(Count - Rows, 0));
		for (int32 Index = 0; Index < Rows; ++Index)
		{
			const FRow& Row = BagRows[static_cast<std::size_t>(Index)];
			Row.Group->bHidden = Count <= Top + Index;
			if (Row.Group->bHidden)
			{
				continue;
			}
			const FInventoryItem* Record = Inventory.FindSerial(Screen.List()[static_cast<std::size_t>(Top + Index)]);
			ShowRow(Row, Record, Record != nullptr && Inventory.IsWorn(*Record), Frame);
		}
		Nothing.bHidden = Count != 0;
		ListCursor.bHidden = Screen.Step() != FEquipScreen::AtList;
		ListCursor.Position = {0.0f, Parameters.Float(Parameter::ListCursorDown) * static_cast<float>(Screen.Row() - Top)};
		Slider.bHidden = Count <= Rows;
		if (Slider.bHidden)
		{
			for (int32 Track = FirstMoreTrack; Track <= LastMoreTrack; ++Track)
			{
				Panel.ShowTrack(Track, false);
			}
			return;
		}
		Slider.StandAt(static_cast<float>(Screen.Row()) / static_cast<float>(Count - 1));
	}

	void FEquipView::FollowFigures(const FEquipScreen& Screen, const FInterfaceFrame& Frame)
	{
		const FFigures Now = FiguresOf(Frame.Player);
		if (Screen.Step() == FEquipScreen::AtPlaces)
		{
			Before = Now;
		}
		for (std::size_t Index = 0; Index < FigureCount; ++Index)
		{
			Figures[Index]->SetText(PaddedNumber(static_cast<int32>(Now[Index]), 3));
			const std::array<uint8, 4>& Colour = Before[Index] < Now[Index] ? Higher : Now[Index] < Before[Index] ? Lower : White;
			Figures[Index]->Colour.FadeTo(Colour, 0);
			FigureNames[Index]->Colour.FadeTo(Colour, 0);
		}
	}

	void FEquipView::FollowBonuses(const FRefinedPlayer& Player)
	{
		struct FGiven
		{
			int32 Kind;
			float Value;
		};
		std::vector<FGiven> Given;
		for (int32 Place = 0; Place < static_cast<int32>(Places); ++Place)
		{
			const FInventoryItem* Record = Player.Inventory.WornIn(Place);
			const EquipmentData::FAccessory* Accessory = Record != nullptr ? AccessoryOf(Record->Item) : nullptr;
			for (std::size_t Number = 0; Accessory != nullptr && Number < std::size(Accessory->Kinds); ++Number)
			{
				const int32 Kind = Accessory->Kinds[Number];
				const float Value = Accessory->Values[Number];
				if (Kind < 0 || Kind == NoKind)
				{
					continue;
				}
				// Those of a kind are told as one, in whole numbers.
				const auto Same = std::ranges::find(Given, Kind, &FGiven::Kind);
				if (Kind == AloneKind || Same == Given.end())
				{
					Given.push_back({Kind, Value});
					continue;
				}
				Same->Value = static_cast<float>(static_cast<int32>(Same->Value + Value - (Kind == RateKind ? 1.0f : 0.0f)));
			}
		}
		std::ranges::stable_sort(Given, {}, &FGiven::Kind);
		for (std::size_t Index = 0; Index < Bonuses.size(); ++Index)
		{
			Bonuses[Index].Group->bHidden = Given.size() <= Index;
			if (Index < Given.size())
			{
				Bonuses[Index].Line->SetText(BonusLine(Given[Index].Kind, Given[Index].Value, Artwork));
			}
		}
	}

	void FEquipView::Follow(const FEquipScreen& Screen, const FInterfaceFrame& Frame)
	{
		Root.bHidden = Screen.Step() < ScreenStep::Opening;
		if (Root.bHidden)
		{
			Top = 0;
			return;
		}
		Panel.Change(Screen.PanelAnimation());
		Inside.bHidden = Screen.Step() < FEquipScreen::AtPlaces;
		if (Inside.bHidden)
		{
			return;
		}
		Place(Frame.Objects.Parameters());
		FollowPlaces(Screen, Frame);
		FollowList(Screen, Frame);
		FollowFigures(Screen, Frame);
		FollowBonuses(Frame.Player);
	}
}

#include "Presentation/Interface/IngredientViews.h"

#include "Simulation/Interface/CookMenu.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 BandView = 55, ChoiceView = 56, MissingPanelView = 61;
		constexpr int32 ColumnPicture = 778, CursorPicture = 779;
		/** The panel's track that shows all are chosen. */
		constexpr int32 ChosenTrack = 1;

		constexpr std::size_t SelectLine = 993, MissingLine = 989;
		constexpr float BandDown = -100.0f, BandWordsScale = 0.7f;
		constexpr std::array<float, 2> BandWordsPlace{-140.0f, 4.0f};

		/** An ingredient not taken yet stands as a grey shape; the place it is not taken from is darkened. */
		constexpr std::array<uint8, 3> Grey{0x4B, 0x4B, 0x4B};
		constexpr std::array<uint8, 4> White{0xFF, 0xFF, 0xFF, 0xFF}, Darkened{0x32, 0x32, 0x32, 0xFF};

		constexpr float MissingTitleDown = -90.0f, MissingTitleScale = 0.6f, MissingDown = 10.0f, MissingIconDown = 10.0f;
		constexpr std::size_t MissingColumns = 2;

		namespace Parameter
		{
			constexpr std::size_t CountX = 6428, CountY = 6429, CountScale = 6430;
			constexpr std::size_t Scale = 6190, PlaceX = 6191, PlaceY = 6192, BagRow = 6193, BoxRow = 6194, Across = 6197,
				BoxAcross = 6200;
			constexpr std::size_t MissingX = 6201, MissingAcross = 6203, MissingLineDown = 6204, MissingLineScale = 6205,
				MissingIconX = 6206, MissingIconScale = 6207, MissingNameScale = 6208;
		}
	}

	FIngredientView::FIngredientView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), BandPanel(Band.Carry<FSpriteWidget>(Artwork, -1)), BandWords(Band.Carry<FTextWidget>(Artwork, EGameFont::A)),
		Panel(Root.Carry<FSpriteWidget>(Artwork, -1)), Column(Root.Carry<FSpriteWidget>(Artwork, ColumnPicture)),
		Cursor(Root.Carry<FSpriteWidget>(Artwork, CursorPicture)), Places(Root.Carry<FWidget>())
	{
		Band.View = BandView;
		Band.Position = {0.0f, BandDown};
		BandWords.Position = BandWordsPlace;
		BandWords.SetScale(BandWordsScale);
		BandWords.Across = BandWords.Down = ETextAlignment::Centre;
		BandWords.SetText(Artwork.Line(SelectLine));
		Root.View = ChoiceView;
		Band.bHidden = Root.bHidden = true;
		for (std::array<FPlace, MostIngredients>* Row : {&InBag, &InBox, &Taken})
		{
			for (FPlace& Place : *Row)
			{
				Place.Group = &Places.Carry<FWidget>();
				Place.Icon = &Place.Group->Carry<FItemIcon>(Artwork);
				Place.Count = &Place.Group->Carry<FTextWidget>(Artwork, EGameFont::C);
				Place.Count->Across = Place.Count->Down = ETextAlignment::Centre;
				Place.Count->bShadow = true;
				Place.Count->bHidden = Row == &Taken;
			}
		}
	}

	void FIngredientView::ShowPlaces(const FIngredientChoice& Choice, const FInterfaceFrame& Frame)
	{
		using ESource = FIngredientChoice::ESource;
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const float BoxDown = Parameters.Float(Parameter::BagRow), TakenDown = BoxDown + Parameters.Float(Parameter::BoxRow);
		const auto Show = [&](const FPlace& Place, int32 Item, float X, float Y)
		{
			Place.Group->bHidden = Item == 0;
			Place.Group->Position = {X, Y};
			Place.Icon->Show(Item, 0, Frame.Objects.FrameCount());
		};
		const auto ShowSource = [&](const FPlace& Place, const FPlayerInventory& From, std::size_t Index, ESource Source)
		{
			const int32 Item = Choice.Wanted()[Index];
			const ESource Chosen = Choice.Sources()[Index];
			Show(Place, Item, static_cast<float>(Index) * Parameters.Float(Source == ESource::Bag ? Parameter::Across : Parameter::BoxAcross),
				Source == ESource::Bag ? 0.0f : BoxDown);
			Place.Group->Colour.FadeTo(Chosen == ESource::Unset || Chosen == Source ? White : Darkened, 0);
			Place.Count->Position = {Parameters.Float(Parameter::CountX), Parameters.Float(Parameter::CountY)};
			Place.Count->SetScale(Parameters.Float(Parameter::CountScale));
			Place.Count->SetText(std::to_string(static_cast<int32>(From.CountItem(Item)) - (Chosen == Source ? 1 : 0)));
		};
		for (std::size_t Index = 0; Index < MostIngredients; ++Index)
		{
			ShowSource(InBag[Index], Frame.Player.Inventory, Index, ESource::Bag);
			ShowSource(InBox[Index], Frame.Player.ItemBox(), Index, ESource::Box);
			Show(Taken[Index], Choice.Wanted()[Index], static_cast<float>(Index) * Parameters.Float(Parameter::Across), TakenDown);
			Taken[Index].Icon->SetFog(Choice.Sources()[Index] == ESource::Unset ? uint8{0xFF} : uint8{0}, Grey);
		}
	}

	void FIngredientView::Follow(const FIngredientChoice& Choice, float Across, const FInterfaceFrame& Frame)
	{
		const FPanelScreen& Told = Choice.Band();
		Band.bHidden = Told.Step() < ScreenStep::Opening;
		BandPanel.Change(Told.PanelAnimation());
		BandWords.bHidden = !Told.Running();
		Root.bHidden = Choice.Step() < ScreenStep::Opening;
		Root.Position = {Across, 0.0f};
		Panel.Change(Choice.PanelAnimation());
		Places.bHidden = Column.bHidden = Cursor.bHidden = !Choice.Running();
		if (!Choice.Running())
		{
			return;
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Places.Position = {Parameters.Float(Parameter::PlaceX), Parameters.Float(Parameter::PlaceY)};
		Places.SetScale(Parameters.Float(Parameter::Scale));
		ShowPlaces(Choice, Frame);
		Panel.ShowTrack(ChosenTrack, Choice.Confirms());
		Column.bHidden = Cursor.bHidden = Choice.Confirms();
		const std::array<FPlace, MostIngredients>& Row = Choice.Row() == FIngredientChoice::ESource::Bag ? InBag : InBox;
		const std::array<float, 2>& At = Row[static_cast<std::size_t>(Choice.Place())].Group->Position;
		Cursor.Position = {Places.Position[0] + At[0] * Places.Scale[0], Places.Position[1] + At[1] * Places.Scale[1]};
		Column.Position = {Cursor.Position[0], 0.0f};
	}

	void FIngredientView::Draw(FDisplayList& List)
	{
		Band.Draw(List);
		Root.Draw(List);
	}

	void FIngredientView::Step()
	{
		Band.Step();
		Root.Step();
	}

	FMissingView::FMissingView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Panel(Root.Carry<FSpriteWidget>(Artwork, -1)), Title(Root.Carry<FTextWidget>(Artwork, EGameFont::A)),
		List(Root.Carry<FWidget>())
	{
		Root.View = MissingPanelView;
		Root.bHidden = true;
		Title.Position = {0.0f, MissingTitleDown};
		Title.SetScale(MissingTitleScale);
		Title.Across = ETextAlignment::Centre;
		Title.SetText(Artwork.Line(MissingLine));
	}

	void FMissingView::Follow(const FMissingIngredients& Missing, const FInterfaceFrame& Frame)
	{
		Root.bHidden = Missing.Step() < ScreenStep::Opening;
		Panel.Change(Missing.PanelAnimation());
		Title.bHidden = List.bHidden = !Missing.Running();
		if (!Missing.Running())
		{
			return;
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const std::size_t Count = Missing.Items.size();
		while (Lines.size() < Count)
		{
			FWidget& Group = List.Carry<FWidget>();
			FTextWidget& Name = Group.Carry<FTextWidget>(Artwork, EGameFont::A);
			Lines.push_back({&Group, &Name, &Group.Carry<FItemIcon>(Artwork)});
		}
		// The last line's place is half above the middle.
		const std::size_t LastLine = Count == 0 ? 0 : (Count - 1) / MissingColumns;
		const float LineDown = Parameters.Float(Parameter::MissingLineDown);
		List.Position = {1 < Count ? Parameters.Float(Parameter::MissingX) : 0.0f, MissingDown - 0.5f * static_cast<float>(LastLine) * LineDown};
		for (std::size_t Index = 0; Index < Lines.size(); ++Index)
		{
			const FLine& Line = Lines[Index];
			Line.Group->bHidden = Count <= Index;
			if (Count <= Index)
			{
				continue;
			}
			const int32 Item = Missing.Items[Index];
			Line.Group->Position = {static_cast<float>(Index % MissingColumns) * Parameters.Float(Parameter::MissingAcross),
				static_cast<float>(Index / MissingColumns) * LineDown};
			Line.Group->SetScale(Parameters.Float(Parameter::MissingLineScale));
			Line.Name->SetScale(Parameters.Float(Parameter::MissingNameScale));
			Line.Name->SetText(Artwork.ItemNames[static_cast<std::size_t>(Item)]);
			Line.Icon->Position = {Parameters.Float(Parameter::MissingIconX), MissingIconDown};
			Line.Icon->SetScale(Parameters.Float(Parameter::MissingIconScale));
			Line.Icon->Show(Item, 0, Frame.Objects.FrameCount());
		}
	}

	void FMissingView::Draw(FDisplayList& Into) { Root.Draw(Into); }

	void FMissingView::Step() { Root.Step(); }
}

#include "Presentation/Interface/ItemBagView.h"

#include "Presentation/Interface/InterfaceLines.h"
#include "Presentation/Interface/ShapeWidget.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <cmath>
#include <iterator>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 RingView = 61;
		constexpr int32 CursorPicture = 692;
		constexpr int32 LooseRows = 4, LooseRowPlaces = 8, SeedRow = 4, RowCount = 6;
		/** The records before a bag's loose ones, and the first of the seeds and of the mandragoras. */
		constexpr int32 FirstLoose = 34, FirstSeed = 10, FirstMandragora = 5, PagePlaces = LooseRows * LooseRowPlaces;
		constexpr float SeedsAside = 5.0f, MandragorasAside = -5.0f;
		constexpr float PlaceScale = 0.5f, ChosenScale = 0.7f, EmptyAdded = 0.2f;

		/** The panel's tracks: itself, one for each page's mark, then the two counts' digits. */
		constexpr int32 FirstPageTrack = 1, BagCountTrack = 4, BoxCountTrack = 7, MostDigits = 3;
		/** Each page beyond the second moves the button before its mark so far. */
		constexpr float PageMarkWidth = -40.0f;

		constexpr std::size_t SwitchBoxesLine = 820, FirstOwnerLine = 76;
		constexpr std::array<float, 2> NameBackSize{220.0f, 70.0f}, NameBackOffset{-5.0f, -3.0f};
		constexpr uint8 NameBackAlpha = 100;

		/** The bags she carries: her own, the four found, the seeds' and the mandragoras'. */
		constexpr int32 BagPicture[] = {395, 662, 666, 670, 674, 397, 399};
		constexpr std::size_t FoundBags = 4;

		namespace Parameter
		{
			constexpr std::size_t CursorScale = 5805, ListX = 5806, ListY = 5807, AcrossLoose = 5808, DownLoose = 5809,
				AcrossFixed = 5810, DownToSeeds = 5812, DownToMandragoras = 5813, BeforeX = 5816, BeforeY = 5817, AfterX = 5818,
				AfterY = 5819, BagScale = 5820, FirstBagX = 5821, NameY = 5836, BoxNameScale = 5837, BoxNameX = 5838,
				BoxNameY = 5839, NameAsideFrom = 5840, CountX = 6428, CountY = 6429, CountScale = 6430;
			constexpr std::size_t FromScale = 5855, ToScale = 5856, FromX = 5857, ToX = 5858, ArrowX = 5859, ArrowY = 5860,
				BagY = 5844, BoxY = 5850;
		}

		constexpr int32 ExchangeViewNumber = 58, ArrowPicture = 473;

		FTextWidget& CentredText(FWidget& Group, const FInterfaceArtwork& Artwork)
		{
			FTextWidget& Made = Group.Carry<FTextWidget>(Artwork, EGameFont::A);
			Made.Across = Made.Down = ETextAlignment::Centre;
			return Made;
		}

		/** The record a place of the rows shows. */
		int32 RecordOf(int32 Row, int32 Column, int32 Page)
		{
			return Row < LooseRows ? FirstLoose + Page * PagePlaces + Row * LooseRowPlaces + Column
				: (Row == SeedRow ? FirstSeed : FirstMandragora) + Column;
		}
	}

	FItemBagView::FItemBagView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Panel(Root.Carry<FSpriteWidget>(Artwork, -1)), Inside(Root.Carry<FWidget>()),
		Cursor(Inside.Carry<FSpriteWidget>(Artwork, CursorPicture)), List(Inside.Carry<FWidget>()),
		Before(CentredText(Inside, Artwork)), After(CentredText(Inside, Artwork)), NameBack(Inside.Carry<FBoxWidget>(NameBackSize)),
		BoxName(CentredText(Inside, Artwork)), Name(Artwork)
	{
		for (FItemWidget*& Place : Places)
		{
			Place = &List.Carry<FItemWidget>(Artwork);
		}
		for (std::size_t Index = 0; Index < Bags.size(); ++Index)
		{
			Bags[Index] = &Inside.Carry<FSpriteWidget>(Artwork.Items, BagPicture[Index]);
		}
		Before.SetText("@#(4)");
		After.SetText("@#(5)");
		NameBack.Colour.FadeTo({0, 0, 0, NameBackAlpha}, 0);
		Hide();
	}

	FItemBagView::~FItemBagView() = default;

	void FItemBagView::FollowPanel(const FItemBag& Bag, const FInterfaceFrame& Frame)
	{
		Panel.Change(Bag.PanelAnimation());
		const bool bBox = Bag.ShowsBox();
		const int32 Most = (bBox ? FPlayerInventory::BoxCapacity : FPlayerInventory::Capacity(Frame.Player.Progress)) - FirstLoose;
		const int32 Held = static_cast<int32>(Bag.Shown(Frame.Player).Items().size()) - FirstLoose;
		const int32 HeldTrack = bBox ? BoxCountTrack : BagCountTrack;
		Panel.HideTracks();
		Panel.ShowTrack(0);
		Panel.ShowTrack(FirstPageTrack + Bag.Page, PagePlaces < Most);
		Panel.ShowNumber(HeldTrack + DigitCount(Most), Most, MostDigits);
		if (0 < Held)
		{
			Panel.ShowNumber(HeldTrack, Held, MostDigits);
		}
		else
		{
			Panel.ShowTrack(HeldTrack);
			Panel.SetTrackKey(HeldTrack, 0);
		}
		for (int32 Track = HeldTrack - MostDigits + 1; Track <= HeldTrack + DigitCount(Most); ++Track)
		{
			if (FirstPageTrack + Bag.PageCount() <= Track)
			{
				Panel.PauseTrack(Track);
			}
		}
	}

	void FItemBagView::FollowPlaces(const FItemBag& Bag, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const FPlayerInventory& Inventory = Bag.Shown(Frame.Player);
		const std::array<float, 2> CountPlace{std::trunc(Parameters.Float(Parameter::CountX)),
			std::trunc(Parameters.Float(Parameter::CountY))};
		List.Position = {Parameters.Float(Parameter::ListX), Parameters.Float(Parameter::ListY)};
		std::size_t Next = 0;
		float Down = 0.0f;
		for (int32 Row = 0; Row < RowCount; ++Row)
		{
			const bool bLoose = Row < LooseRows;
			const float Across = Parameters.Float(bLoose ? Parameter::AcrossLoose : Parameter::AcrossFixed);
			const float Aside = bLoose ? 0.0f : Row == SeedRow ? SeedsAside : MandragorasAside;
			for (int32 Column = 0; Column < FItemBag::RowLength(Row); ++Column, ++Next)
			{
				FItemWidget& Place = *Places[Next];
				const FInventoryItem* Record = Inventory.RecordAt(RecordOf(Row, Column, Bag.Page));
				Place.Position = {Aside + Across * static_cast<float>(Column), Down};
				Place.Count.Position = CountPlace;
				Place.Count.SetScale(Parameters.Float(Parameter::CountScale));
				Place.Show(Record, !Bag.ShowsBox() && Record != nullptr && Inventory.IsWorn(*Record), Frame.Objects.FrameCount(),
					Record != nullptr && Inventory.IsFull(*Record));
				const bool bChosen = !Bag.bCursorHidden && Bag.Row == Row && Bag.Column() == Column;
				const bool bEmpty = Record == nullptr || (FPlayerInventory::Stacks(*Record) && Record->Count < 1);
				Place.SetScale((bChosen ? ChosenScale : PlaceScale) + (bEmpty ? EmptyAdded : 0.0f));
				if (bChosen)
				{
					Cursor.Position = {List.Position[0] + Place.Position[0], List.Position[1] + Place.Position[1]};
					FrontPlace = {{Root.Position[0] + Cursor.Position[0] * Root.Scale[0],
						Root.Position[1] + Cursor.Position[1] * Root.Scale[1]}, Place.Scale[0]};
				}
			}
			Down += Parameters.Float(Row < LooseRows - 1 ? Parameter::DownLoose : bLoose ? Parameter::DownToSeeds
				: Parameter::DownToMandragoras);
		}
		Cursor.bHidden = Bag.bCursorHidden;
		Cursor.SetScale(Parameters.Float(Parameter::CursorScale));
		Before.bHidden = After.bHidden = !Bag.HasPages();
		Before.Position = {Parameters.Float(Parameter::BeforeX) + PageMarkWidth * static_cast<float>(Bag.PageCount() - 2),
			Parameters.Float(Parameter::BeforeY)};
		After.Position = {Parameters.Float(Parameter::AfterX), Parameters.Float(Parameter::AfterY)};
	}

	void FItemBagView::FollowName(const FItemBag& Bag, const FInterfaceFrame& Frame)
	{
		const FInventoryItem* Record = Bag.Shown(Frame.Player).RecordAt(Bag.FrontPlace());
		Name.bHidden = !Bag.Running() || Bag.bCursorHidden || Record == nullptr || Record->Item == 0
			|| FPlayerInventory::OnPallet(*Record) || FPlayerInventory::Exhausted(*Record);
		if (Name.bHidden)
		{
			return;
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const std::array<float, 2>& At = FrontPlace.Position;
		Name.Position = {At[0], At[1] + Parameters.Float(Parameter::NameY)};
		// Far to a side, the plate reaches back toward the picture's middle.
		const FStageCameraPose Camera = Frame.Objects.Camera().Pose();
		const float Across = (Frame.Views.Carry(At, RingView, Frame.PlayerView)[0] - Camera.X) * Camera.Zoom;
		const bool bAside = Parameters.Float(Parameter::NameAsideFrom) < std::fabs(Across);
		Name.SetName(ItemLabel(Record->Item, Artwork), bAside && 0.0f <= Across,
			bAside ? FNamePlate::EForm::Aside : FNamePlate::EForm::Centred);
	}

	void FItemBagView::FollowBags(const FItemBag& Bag, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		for (std::size_t Index = 0; Index < Bags.size(); ++Index)
		{
			FSpriteWidget& Picture = *Bags[Index];
			const bool bFound = Index == 0 || FoundBags < Index
				|| (Frame.Player.Progress.Acquired.PlayerFlags & (1u << (Index - 1))) != 0;
			Picture.bHidden = Bag.ShowsBox() || !bFound;
			Picture.Position = {Parameters.Float(Parameter::FirstBagX + Index * 2),
				Parameters.Float(Parameter::FirstBagX + Index * 2 + 1)};
			Picture.SetScale(Parameters.Float(Parameter::BagScale));
		}
	}

	void FItemBagView::Follow(const FItemBag& Bag, const FBagPlace& At, const FInterfaceFrame& Frame)
	{
		bHeld = Bag.bPaused;
		if (bHeld)
		{
			return;
		}
		if (!Bag.PanelUp())
		{
			Hide();
			return;
		}
		Root.bHidden = false;
		Root.Position = At.Position;
		Root.SetScale(At.Scale);
		Root.View = At.View;
		FollowPanel(Bag, Frame);
		Inside.bHidden = !Bag.Running();
		FollowPlaces(Bag, Frame);
		FollowBags(Bag, Frame);
		NameBack.bHidden = BoxName.bHidden = !At.bNamed;
		if (At.bNamed)
		{
			const FRefinedParameters& Parameters = Frame.Objects.Parameters();
			BoxName.Position = {Parameters.Float(Parameter::BoxNameX), Parameters.Float(Parameter::BoxNameY)};
			NameBack.Position = {BoxName.Position[0] + NameBackOffset[0], BoxName.Position[1] + NameBackOffset[1]};
			BoxName.SetScale(Parameters.Float(Parameter::BoxNameScale));
			NameBack.SetScale(Parameters.Float(Parameter::BoxNameScale));
			const std::array<FLineFilling, 1> Owner{Artwork.Line(FirstOwnerLine + Bag.BoxOf)};
			BoxName.SetText(FillLine(Artwork.Line(SwitchBoxesLine), Owner));
		}
		FollowName(Bag, Frame);
	}

	void FItemBagView::Draw(FDisplayList& Drawn)
	{
		if (bHeld)
		{
			return;
		}
		Root.Draw(Drawn);
		Name.Draw(Drawn);
	}

	void FItemBagView::Step()
	{
		if (bHeld)
		{
			return;
		}
		Root.Step();
		Name.Step();
	}

	FExchangeView::FExchangeView(const FInterfaceArtwork& Artwork) : Bag(Artwork), Box(Artwork), Arrow(Artwork, ArrowPicture)
	{
		Arrow.View = ExchangeViewNumber;
	}

	void FExchangeView::Follow(const FExchangeScreen& Screen, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		// The views and the arrow pass from their places to the others' as the cursor goes over.
		const auto Passed = [Share = Screen.Crossed](float From, float To) { return From + Share * (To - From); };
		const float Near = Parameters.Float(Parameter::FromX), Far = Parameters.Float(Parameter::ToX);
		const float Large = Parameters.Float(Parameter::FromScale), Small = Parameters.Float(Parameter::ToScale);
		const bool bFromBag = Screen.FromBag();
		const bool bNamed = FExchangeScreen::MaySwitchBoxes(Frame.Player, Parameters);
		const auto Place = [&](bool bChosenFrom, float Side, std::size_t Down)
		{
			return FBagPlace{{Side * (bChosenFrom ? Passed(Far, Near) : Passed(Near, Far)), Parameters.Float(Down)},
				bChosenFrom ? Passed(Small, Large) : Passed(Large, Small), ExchangeViewNumber};
		};
		Bag.Follow(Screen.Bag, Place(bFromBag, -1.0f, Parameter::BagY), Frame);
		FBagPlace OfBox = Place(!bFromBag, 1.0f, Parameter::BoxY);
		OfBox.bNamed = bNamed;
		Box.Follow(Screen.Box, OfBox, Frame);
		const float Side = bFromBag ? 1.0f : -1.0f;
		const float ArrowX = Parameters.Float(Parameter::ArrowX);
		Arrow.bHidden = Screen.Step() < ScreenStep::Opening;
		Arrow.Mirror(!bFromBag);
		Arrow.Position = {Passed(-Side * ArrowX, Side * ArrowX), Parameters.Float(Parameter::ArrowY)};
	}

	void FExchangeView::Draw(FDisplayList& List)
	{
		Arrow.Draw(List);
		Bag.Draw(List);
		Box.Draw(List);
	}

	void FExchangeView::Step()
	{
		Arrow.Step();
		Bag.Step();
		Box.Step();
	}
}

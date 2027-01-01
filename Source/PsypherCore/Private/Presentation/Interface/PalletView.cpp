#include "Presentation/Interface/PalletView.h"

#include "Simulation/Items/ItemUse.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 PalletsView = 61, PanelView = 57, FlightView = 62;
		/** The turns an icon flies for, and how far one taken back falls as it fades. */
		constexpr int32 FlightFrames = 30;
		constexpr float FallBy = 40.0f;
		/** A pallet stands so far to the side it was brought up on. */
		constexpr float Aside = 250.0f;

		constexpr std::array<std::size_t, 3> PlaceCounts{12, 10, 3};
		constexpr std::array<float, 3> IconScales{0.7f, 0.7f, 0.6f};
		constexpr int32 SeedRow = 6, FoodRow = 5;
		constexpr float AccessoriesFirst = -40.0f, AccessoriesApart = 40.0f;

		/** The plate of the seeds' need: as it opens, stands and closes; its line and its size. */
		constexpr int32 NeedOpens = 921, NeedStands = 922, NeedCloses = 924;
		constexpr std::size_t NeedLine = 160;
		constexpr float NeedScale = 0.5f, NeedWidth = 94.0f, NeedAside = 5.0f;
		constexpr std::array<uint8, 4> White{0xFF, 0xFF, 0xFF, 0xFF}, Short{0xFF, 0x00, 0x00, 0xFF};

		namespace Parameter
		{
			constexpr std::size_t FirstX = 6546, FirstY = 6547, SeedsApart = 6548, SeedsDown = 6549, NeedNameX = 6550,
				NeedNameY = 6551, NeedX = 6552, NeedY = 6553, NeedBackX = 6554, NeedBackY = 6555, FoodApart = 6556, FoodDown = 6557,
				AccessoriesX = 6558, AccessoriesY = 6559;
		}

		FTextWidget& NeedText(FWidget& Group, const FInterfaceArtwork& Artwork)
		{
			FTextWidget& Made = Group.Carry<FTextWidget>(Artwork, EGameFont::A);
			Made.Across = Made.Down = ETextAlignment::Centre;
			Made.SetScale(NeedScale);
			return Made;
		}

		float Between(float From, float To, float Share) { return From + Share * (To - From); }
		/** The same, slowing down to its end. */
		float Landing(float From, float To, float Share)
		{
			const float Way = To - From;
			return From + Share * (Way + Way) - Share * Share * Way;
		}
	}

	FPalletPlaces::FPalletPlaces(const FInterfaceArtwork& Artwork, FWidget& InCarrier, std::size_t Count, float InScale)
		: Carrier(InCarrier), Scale(InScale), Last(Count), Flights(Count)
	{
		InFlight.View = FlightView;
		for (FFlight& Flight : Flights)
		{
			Places.push_back(&Carrier.Carry<FItemIcon>(Artwork));
			Places.back()->SetScale(Scale);
			Flight.Icon = &InFlight.Carry<FItemIcon>(Artwork);
			Flight.Icon->bHidden = true;
		}
	}

	void FPalletPlaces::Follow(const FItemPallet& Pallet, std::span<const FShownItem> Shown, const FIconPlace& Front, uint32 Clock)
	{
		for (std::size_t Index = 0; Index < Places.size(); ++Index)
		{
			FFlight& Flight = Flights[Index];
			FItemIcon& Place = *Places[Index];
			const FShownItem Now = Index < Shown.size() ? Shown[Index] : FShownItem{};
			const int32 Left = Pallet.FlightLeft(static_cast<int32>(Index));
			if (Flight.Left < Left)
			{
				const FIconPlace Here{{Carrier.Position[0] + Place.Position[0], Carrier.Position[1] + Place.Position[1]}, Scale};
				const bool bLaid = Now.Item != 0;
				Flight.From = bLaid ? Front : Here;
				Flight.To = bLaid ? Here : FIconPlace{{Here.Position[0], Here.Position[1] + FallBy}, Scale};
				Flight.LastAlpha = bLaid ? 255.0f : 0.0f;
				const FShownItem& Flying = bLaid ? Now : Last[Index];
				Flight.Icon->Show(Flying.Item, Flying.Grade, Clock);
			}
			Flight.Left = Left;
			Flight.Icon->bHidden = Left == 0;
			if (0 < Left)
			{
				const float Share = static_cast<float>(std::max(FlightFrames - Left, 0)) / static_cast<float>(FlightFrames);
				Flight.Icon->Position = {Landing(Flight.From.Position[0], Flight.To.Position[0], Share),
					Landing(Flight.From.Position[1], Flight.To.Position[1], Share)};
				Flight.Icon->SetScale(Between(Flight.From.Scale, Flight.To.Scale, Share));
				Flight.Icon->Colour.FadeAlphaTo(static_cast<uint8>(Between(255.0f, Flight.LastAlpha, Share)), 0);
			}
			Place.bHidden = Left != 0 || Now.Item == 0;
			if (Now.Item != 0)
			{
				Place.Show(Now.Item, Now.Grade, Clock);
			}
			Last[Index] = Now;
		}
	}

	void FPalletPlaces::Draw(FDisplayList& List) { InFlight.Draw(List); }

	FPalletView::FPalletView(const FInterfaceArtwork& Artwork, EKind InKind)
		: Kind(InKind), Panel(Root.Carry<FSpriteWidget>(Artwork, -1)),
		Places(Artwork, Root, PlaceCounts[static_cast<std::size_t>(Kind)], IconScales[static_cast<std::size_t>(Kind)]),
		NeedBack(Root.Carry<FSpriteWidget>(Artwork, -1)), NeedName(NeedText(Root, Artwork)), Need(NeedText(Root, Artwork))
	{
		Root.View = PalletsView;
		Root.bHidden = true;
		Panel.View = PanelView;
		NeedName.SetText(Artwork.Line(NeedLine));
		NeedName.MostWidth = NeedWidth;
		NeedBack.bHidden = NeedName.bHidden = Need.bHidden = true;
	}

	void FPalletView::FollowNeed(const FItemPallet& Pallet, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		NeedBack.bHidden = false;
		NeedBack.Change(Pallet.Step() == ScreenStep::Opening ? NeedOpens : Pallet.Running() ? NeedStands : NeedCloses);
		NeedBack.Position = {Parameters.Float(Parameter::NeedBackX), Parameters.Float(Parameter::NeedBackY)};
		NeedName.bHidden = Need.bHidden = !Pallet.Running();
		NeedName.Position = {Parameters.Float(Parameter::NeedNameX) + NeedAside, Parameters.Float(Parameter::NeedNameY)};
		Need.Position = {Parameters.Float(Parameter::NeedX) + NeedAside, Parameters.Float(Parameter::NeedY)};
		int32 Sum = 0;
		for (const FPalletItem& Laid : Pallet.Items())
		{
			Sum += SeedNeed(Laid.Item);
		}
		Need.Colour.FadeTo(Frame.Player.Stock < Sum ? Short : White, 0);
		Need.SetText(std::to_string(Sum));
	}

	void FPalletView::Follow(const FItemPallet& Pallet, const FIconPlace& Front, const FInterfaceFrame& Frame)
	{
		const bool bWorn = Kind == EKind::Accessories;
		Root.bHidden = Pallet.Step() < ScreenStep::Opening || (bWorn && !Pallet.Running());
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Panel.Change(Pallet.PanelAnimation());
		Root.Position = bWorn
			? std::array<float, 2>{Parameters.Float(Parameter::AccessoriesX), Parameters.Float(Parameter::AccessoriesY)}
			: std::array<float, 2>{Pallet.Side * Aside, 0.0f};
		const bool bSeeds = Kind == EKind::Seeds;
		const int32 Row = bSeeds ? SeedRow : FoodRow;
		const float Apart = Parameters.Float(bSeeds ? Parameter::SeedsApart : Parameter::FoodApart);
		const float Down = Parameters.Float(bSeeds ? Parameter::SeedsDown : Parameter::FoodDown);
		std::array<FShownItem, 12> Shown{};
		for (std::size_t Index = 0; Index < PlaceCounts[static_cast<std::size_t>(Kind)]; ++Index)
		{
			const int32 Number = static_cast<int32>(Index);
			if (bWorn)
			{
				Places.Put(Index, {AccessoriesFirst + AccessoriesApart * static_cast<float>(Number), 0.0f});
				const FInventoryItem* Record = Frame.Player.Inventory.WornIn(Number);
				Shown[Index].Item = Record != nullptr ? Record->Item : 0;
				continue;
			}
			Places.Put(Index, {Parameters.Float(Parameter::FirstX) + Apart * static_cast<float>(Number % Row),
				Parameters.Float(Parameter::FirstY) + (Row <= Number ? Down : 0.0f)});
			if (Number < Pallet.Count())
			{
				Shown[Index].Item = Pallet.Items()[Index].Item;
			}
		}
		// The places are drawn once the pallet has opened; those of food stay as it closes.
		Places.Follow(Pallet, Shown, Front, Frame.Objects.FrameCount());
		if (bSeeds)
		{
			FollowNeed(Pallet, Frame);
		}
	}

	void FPalletView::Draw(FDisplayList& List)
	{
		Root.Draw(List);
		if (!Root.bHidden)
		{
			Places.Draw(List);
		}
	}

	void FPalletView::Step() { Root.Step(); }
}

#include "CockpitGauges.h"

#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <string>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 PhozonPicture = 0xE0, PhozonOnes = 6, PhozonDigits = 6;
		constexpr int32 BagPicture = 0x1DC, HeldOnes = 2, RoomOnes = 4, BagDigits = 2;
		/** The places of her bag for what is no loose item, which its count leaves out. */
		constexpr int32 FixedPlaces = 34;
		namespace Parameter
		{
			constexpr std::size_t PurseScale = 6038, BagScale = 6043;
		}
		constexpr std::array<uint8, 4> PurseColour{0xFF, 0xD7, 0x00, 0xFF};
	}

	bool FCountWindow::Stands(const FCockpitFrame& Frame, int32 Count, bool bByPlay, bool bWoken)
	{
		if (Frame.Screens.Mix.Step() != ScreenStep::Made && !Frame.Screens.Mix.Closed())
		{
			return false;
		}
		if (KeptForItems(Frame))
		{
			return true;
		}
		constexpr uint16 AtCounter[] = {126, 127, 128};
		const bool bAtCounter = AtCounter[0] <= Frame.Player.Action() && Frame.Player.Action() <= AtCounter[2];
		if (bAtCounter || Frame.Player.InScene() || Frame.Player.InDress())
		{
			return false;
		}
		if (bWoken || Seen != Count)
		{
			Seen = Count;
			Wake();
		}
		return (bByPlay && ShownByPlay(Frame)) || Awake();
	}

	FPhozonWindow::FPhozonWindow(const FInterfaceArtwork& Artwork) : Picture(Carry<FSpriteWidget>(Artwork, PhozonPicture))
	{
		Picture.PauseTracks();
	}

	void FPhozonWindow::Follow(const FCockpitFrame& Frame)
	{
		const int32 Stock = Frame.Player.Stock;
		Picture.HideTracks();
		Picture.ShowTrack(0);
		Picture.SetTrackKey(0, DigitCount(Stock) - 1);
		Picture.ShowTrack(PhozonOnes);
		Picture.SetTrackKey(PhozonOnes, 0);
		Picture.ShowNumber(PhozonOnes, Stock, PhozonDigits);
		FTimedWidget::Follow(Stands(Frame, Stock, true, 0 < Frame.Objects.Phozons().CountIn({})));
	}

	FPurseWindow::FPurseWindow(const FInterfaceArtwork& Artwork) : Amount(Carry<FTextWidget>(Artwork, EGameFont::C))
	{
		Amount.Across = ETextAlignment::End;
		Amount.Down = ETextAlignment::Centre;
		Amount.Colour.Now = PurseColour;
		StartAsleep();
	}

	void FPurseWindow::Follow(const FCockpitFrame& Frame)
	{
		SetScale(Frame.Objects.Parameters().Float(Parameter::PurseScale));
		Amount.SetText(std::to_string(Frame.Player.Inventory.Gold) + "G");
		FTimedWidget::Follow(Stands(Frame, Frame.Player.Inventory.Gold));
	}

	FBagWindow::FBagWindow(const FInterfaceArtwork& Artwork) : Picture(Carry<FSpriteWidget>(Artwork, BagPicture))
	{
		Picture.PauseTracks();
		StartAsleep();
	}

	void FBagWindow::Follow(const FCockpitFrame& Frame)
	{
		SetScale(Frame.Objects.Parameters().Float(Parameter::BagScale));
		const int32 Held = static_cast<int32>(Frame.Player.Inventory.Items().size()) - FixedPlaces;
		Picture.HideTracks();
		Picture.ShowTrack(0);
		Picture.ShowTrack(HeldOnes);
		Picture.SetTrackKey(HeldOnes, 0);
		Picture.ShowNumber(HeldOnes, Held, BagDigits);
		Picture.ShowNumber(RoomOnes, FPlayerInventory::Capacity(Frame.Player.Progress) - FixedPlaces, BagDigits);
		FTimedWidget::Follow(Stands(Frame, Held));
	}
}

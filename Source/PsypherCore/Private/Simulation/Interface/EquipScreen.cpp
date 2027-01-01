#include "Simulation/Interface/EquipScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"

namespace Psypher
{
	namespace
	{
		/** Its animations, Gwendolyn's (each character's after the one before): opening, shown, closing. */
		constexpr int32 Opens = 0x2BA, Shown = 0x2BB, Closes = 0x2BC, EachCharacter = 3;
		/** Her bag's first loose record, and the accessories' kind. */
		constexpr int32 FirstLoose = 34, AccessoryKind = 4;

		int32 PlaceOf(const FRefinedPlayer& Player, uint16 Serial)
		{
			const FInventoryItem* Item = Serial != 0 ? Player.Inventory.FindSerial(Serial) : nullptr;
			return Item != nullptr ? Player.Inventory.WornPlace(*Item) : -1;
		}

		/** Worn in a place, unless it is worn already. */
		void Wear(FRefinedPlayer& Player, uint16 Serial, int32 Place)
		{
			if (Place != -1 && Serial != 0 && PlaceOf(Player, Serial) == -1)
			{
				Player.WearAccessory(Serial, Place);
			}
		}

		/** Taken off when it is worn in a place. */
		void TakeOff(FRefinedPlayer& Player, uint16 Serial, int32 Place)
		{
			if (Serial != 0 && PlaceOf(Player, Serial) == Place)
			{
				Player.TakeOffAccessory(Serial);
			}
		}
	}

	bool FEquipScreen::MoveCursor(FScreenFrame& Frame, int32& At, int32 Length)
	{
		const bool bUp = Frame.Repeated(ELogicalInput::MenuUp);
		if (!bUp && !Frame.Repeated(ELogicalInput::MenuDown))
		{
			return false;
		}
		Frame.PlaySound(MenuSound::Cursor);
		At = 1 < Length ? (At + Length + (bUp ? -1 : 1)) % Length : 0;
		return true;
	}

	void FEquipScreen::Remember(const FRefinedPlayer& Player)
	{
		Remembered = Player.Inventory.Worn;
	}

	void FEquipScreen::PutBack(FRefinedPlayer& Player) const
	{
		for (const uint16 Serial : std::array(Player.Inventory.Worn))
		{
			if (Serial != 0)
			{
				Player.TakeOffAccessory(Serial);
			}
		}
		for (int32 At = 0; At < Places; ++At)
		{
			Wear(Player, Remembered[static_cast<std::size_t>(At)], At);
		}
	}

	void FEquipScreen::TryOn(FRefinedPlayer& Player)
	{
		const uint16 Serial = !Accessories.empty() ? Accessories[static_cast<std::size_t>(ListRow)] : uint16{0};
		const bool bWorn = PlaceOf(Player, Serial) != -1;
		PutBack(Player);
		if (Held != Serial)
		{
			if (!bWorn || Held == 0)
			{
				TakeOff(Player, Tried, From);
				Wear(Player, Serial, From);
			}
			else
			{
				// Worn in another place, it changes over with the accessory of this one.
				const int32 Other = PlaceOf(Player, Serial);
				TakeOff(Player, Serial, Other);
				Wear(Player, Serial, From);
				Wear(Player, Held, Other);
			}
		}
		Tried = Serial;
	}

	void FEquipScreen::TryChange(FRefinedPlayer& Player)
	{
		const uint16 Serial = Remembered[static_cast<std::size_t>(Cursor)];
		PutBack(Player);
		if (Held != Serial)
		{
			TakeOff(Player, Held, From);
			TakeOff(Player, Serial, Cursor);
			Wear(Player, Serial, From);
			Wear(Player, Held, Cursor);
		}
		Tried = Serial;
	}

	void FEquipScreen::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Accessories.clear();
			const auto Items = Frame.Player.Inventory.Items();
			for (std::size_t At = FirstLoose; At < Items.size(); ++At)
			{
				if (ItemKind(Items[At].Item) == AccessoryKind)
				{
					Accessories.push_back(Items[At].Serial);
				}
			}
			Cursor = 0;
			ListRow = 0;
			From = -1;
			Held = 0;
			Tried = 0;
			Panel.Change(Opens + Frame.Player.Character * EachCharacter);
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, AtPlaces);
		}
	}

	void FEquipScreen::WhileClosing(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Frame.Player.RecountEquipment();
			Panel.Change(Closes + Frame.Player.Character * EachCharacter);
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FEquipScreen::InStep(FScreenFrame& Frame, uint16 Step)
	{
		switch (Step)
		{
		case AtPlaces: ReadPlaces(Frame); break;
		case AtList: ReadList(Frame); break;
		case Changing: ReadChange(Frame); break;
		default: break;
		}
	}

	void FEquipScreen::ReadPlaces(FScreenFrame& Frame)
	{
		FRefinedPlayer& Player = Frame.Player;
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Shown + Player.Character * EachCharacter);
			Remember(Player);
		}
		const uint16 Serial = Remembered[static_cast<std::size_t>(Cursor)];
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			Frame.PlaySound(MenuSound::Decided);
			Held = Serial;
			From = Cursor;
			Sequence.SetStep(0, AtList);
			Sequence.StopRepeating = true;
		}
		else if (Frame.Pressed(ELogicalInput::MenuSquare))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			TakeOff(Player, Serial, Cursor);
			Remember(Player);
		}
		else if (Frame.Pressed(ELogicalInput::MenuOther))
		{
			Frame.PlaySound(MenuSound::ChangesPlaces);
			Held = Serial;
			From = Cursor;
			Sequence.SetStep(0, Changing);
			Sequence.StopRepeating = true;
		}
		else if (!MoveCursor(Frame, Cursor, Places) && Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Sequence.SetStep(0, ScreenStep::Closing);
		}
	}

	void FEquipScreen::ReadList(FScreenFrame& Frame)
	{
		FRefinedPlayer& Player = Frame.Player;
		if (Sequence.OnEntry(0, true))
		{
			TryOn(Player);
		}
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			Frame.PlaySound(MenuSound::Decided);
			Remember(Player);
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			PutBack(Player);
		}
		else
		{
			if (MoveCursor(Frame, ListRow, static_cast<int32>(Accessories.size())))
			{
				TryOn(Player);
			}
			return;
		}
		Sequence.SetStep(0, AtPlaces);
		Sequence.StopRepeating = true;
	}

	void FEquipScreen::ReadChange(FScreenFrame& Frame)
	{
		FRefinedPlayer& Player = Frame.Player;
		if (Sequence.OnEntry(0, true))
		{
			TryChange(Player);
		}
		if (!Frame.Pressed(ELogicalInput::MenuConfirm) && !Frame.Pressed(ELogicalInput::MenuOther))
		{
			if (!Frame.Pressed(ELogicalInput::MenuCancel))
			{
				if (MoveCursor(Frame, Cursor, Places))
				{
					TryChange(Player);
				}
				return;
			}
			Frame.PlaySound(MenuSound::Cancelled);
			PutBack(Player);
		}
		else
		{
			Frame.PlaySound(MenuSound::Decided);
		}
		Sequence.SetStep(0, AtPlaces);
		Sequence.StopRepeating = true;
	}
}

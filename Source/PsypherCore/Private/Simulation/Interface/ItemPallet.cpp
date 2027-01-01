#include "Simulation/Interface/ItemPallet.h"

#include "Simulation/Items/WorldItem.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The turns an icon flies for, its last the one it ends on. */
		constexpr int32 FlightTurns = 31;
		constexpr int32 FoodKind = 1;

		/** The pallets' animations, Gwendolyn's: opening, shown, closing. */
		namespace Seeds
		{
			constexpr int32 Opens = 0x1EA, Shown = 0x1EB, Closes = 0x1EC;
		}
		namespace Food
		{
			constexpr int32 Opens = 0x1ED, Shown = 0x1EE, Closes = 0x1EF;
		}
		/** The accessories' pallet, each character's after the one before. */
		constexpr int32 AccessoriesShown = 0x2CC;
	}

	bool FItemPallet::Admits(const FPlayerInventory& Bag, int32 Place)
	{
		const FInventoryItem* Record = Bag.RecordAt(Place);
		return Record != nullptr && !FPlayerInventory::OnPallet(*Record) && !FPlayerInventory::Exhausted(*Record)
			&& !Bag.IsWorn(*Record);
	}

	void FItemPallet::Lay(FPlayerInventory& Bag, int32 Place)
	{
		FInventoryItem* Record = Bag.RecordAt(Place);
		if (Record == nullptr || FPlayerInventory::OnPallet(*Record) || !FPlayerInventory::Present(*Record) || Full()
			|| Bag.IsWorn(*Record))
		{
			return;
		}
		SendIcon(Count());
		Laid.push_back({Place, Record->Item, &Bag});
		FPlayerInventory::SetAside(*Record, static_cast<int32>(std::ranges::count_if(Laid,
			[&Bag, Place](const FPalletItem& Other) { return Other.From == &Bag && Other.Place == Place; })));
	}

	void FItemPallet::TakeBack()
	{
		if (!Laid.empty())
		{
			SendIcon(Count() - 1);
		}
		Remove();
	}

	void FItemPallet::Remove()
	{
		if (Laid.empty())
		{
			return;
		}
		// The record now at the place it was laid from: one taken out of her bag meanwhile has moved the others up.
		const FPalletItem& Last = Laid.back();
		if (FInventoryItem* Record = Last.From != nullptr ? Last.From->RecordAt(Last.Place) : nullptr)
		{
			FPlayerInventory::PutBack(*Record);
		}
		Laid.pop_back();
	}

	void FItemPallet::Clear()
	{
		Laid.clear();
		Flights.fill(0);
	}

	bool FItemPallet::Flying() const
	{
		return std::ranges::any_of(Flights, [](int32 Left) { return Left != 0; });
	}

	void FItemPallet::SendIcon(int32 Index)
	{
		if (0 <= Index && Index < Most)
		{
			Flights[static_cast<std::size_t>(Index)] = FlightTurns;
		}
	}

	void FItemPallet::Carry(FScreenFrame&)
	{
		for (int32& Left : Flights)
		{
			Left = std::max(Left - 1, 0);
		}
	}

	void FSeedPallet::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(CharacterAnimation(Seeds::Opens, Frame.Player));
			return;
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FSeedPallet::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(CharacterAnimation(Seeds::Shown, Frame.Player));
		}
	}

	void FSeedPallet::WhileClosing(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(CharacterAnimation(Seeds::Closes, Frame.Player));
			return;
		}
		if (Panel.Marked())
		{
			Clear();
			InHands.clear();
			bOpenAsked = false;
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FFoodPallet::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(CharacterAnimation(Food::Opens, Frame.Player));
			return;
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FFoodPallet::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(CharacterAnimation(Food::Shown, Frame.Player));
		}
	}

	void FFoodPallet::WhileClosing(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(CharacterAnimation(Food::Closes, Frame.Player));
			return;
		}
		if (Panel.Marked())
		{
			bOpenAsked = false;
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	int32 FFoodPallet::NextPlace(const FPlayerInventory& Bag) const
	{
		return Laid.empty() ? -1 : Bag.PlaceOf(Laid.back().Item);
	}

	void FFoodPallet::Eaten(int32 Left)
	{
		if (Laid.empty())
		{
			return;
		}
		if (Left == 0 || ItemKind(Left) != FoodKind)
		{
			Remove();
			return;
		}
		Laid.back().Item = Left;
	}

	void FFoodPallet::PutBack()
	{
		// As many turns as there are items left at each: half of them stay set aside until her bag is next put in order.
		FPlayerInventory* const From = Laid.empty() ? nullptr : Laid.front().From;
		for (int32 Turn = 0; Turn < Count(); ++Turn)
		{
			Remove();
		}
		if (From != nullptr)
		{
			From->FreeTogether();
		}
		Clear();
	}

	void FAccessoryPallet::WhileOpening(FScreenFrame&)
	{
		Sequence.SetStep(0, ScreenStep::Running);
	}

	void FAccessoryPallet::WhileRunning(FScreenFrame& Frame)
	{
		Sequence.OnEntry(0, true);
		Panel.Change(AccessoriesShown + Frame.Player.Character);
	}

	void FAccessoryPallet::WhileClosing(FScreenFrame&)
	{
		Sequence.SetStep(0, ScreenStep::Closed);
	}
}

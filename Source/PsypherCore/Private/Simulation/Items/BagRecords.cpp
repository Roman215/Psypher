#include "Simulation/PlayerInventory.h"

#include "Simulation/Items/WorldItem.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The kinds of food: fruits and meals, the meats and the like, the mandragoras. */
		constexpr int32 FruitKind = 1, MeatKind = 2, MandragoraKind = 14;
		constexpr int32 Egg = 0xD4;
		/** The three potions nothing is mixed into. */
		constexpr int32 FirstUnmixed = 0x191, LastUnmixed = 0x193;
	}

	void FPlayerInventory::SetAside(FInventoryItem& Item, int32 Times)
	{
		--Item.WorkingCount;
		if (LiesTogether(Item) ? Item.WorkingCount < 1 : !Stacks(Item) || Item.Count <= Times)
		{
			Item.Flags |= 1;
		}
	}

	void FPlayerInventory::PutBack(FInventoryItem& Item)
	{
		++Item.WorkingCount;
		if (LiesTogether(Item))
		{
			Item.WorkingCount = std::min(Item.WorkingCount, Item.Count);
		}
		Item.Flags &= static_cast<uint8>(~1u);
	}

	void FPlayerInventory::ClearPallets()
	{
		for (FInventoryItem& Item : Records)
		{
			Item.Flags &= static_cast<uint8>(~1u);
		}
		FreeTogether();
	}

	void FPlayerInventory::FreeTogether()
	{
		for (FInventoryItem& Item : Records)
		{
			if (LiesTogether(Item))
			{
				Item.WorkingCount = Item.Count;
				Item.Flags &= static_cast<uint8>(~1u);
			}
		}
	}

	bool FPlayerInventory::Exhausted(const FInventoryItem& Item)
	{
		return Stacks(Item) && (Item.Count < 1 || Item.WorkingCount < 1);
	}

	bool FPlayerInventory::IsFood(const FInventoryItem& Item)
	{
		const int32 Kind = ItemKind(Item.Item);
		return Item.Item != 0 && Item.Item != Egg && (Kind == FruitKind || Kind == MeatKind || Kind == MandragoraKind);
	}

	bool FPlayerInventory::MayMix(const FInventoryItem& Item)
	{
		return !(Stacks(Item) && Item.Count == 0) && !(FirstUnmixed <= Item.Item && Item.Item <= LastUnmixed);
	}

	int32 FPlayerInventory::PlaceOf(int32 Item) const
	{
		const auto Found = std::ranges::find(Records, Item, &FInventoryItem::Item);
		return Found != Records.end() ? static_cast<int32>(Found - Records.begin()) : -1;
	}

	int32 FPlayerInventory::PlaceOf(int32 Item, int8 Grade) const
	{
		const auto Found = std::ranges::find_if(Records, [Item, Grade](const FInventoryItem& Record)
		{
			return Record.Item == Item && Record.Grade == Grade;
		});
		return Found != Records.end() ? static_cast<int32>(Found - Records.begin()) : -1;
	}

	int32 FPlayerInventory::FreePlace() const
	{
		const auto Free = std::ranges::find(Worn, uint16{0});
		return Free != Worn.end() ? static_cast<int32>(Free - Worn.begin()) : -1;
	}

	int32 FPlayerInventory::WornPlace(const FInventoryItem& Item) const
	{
		const auto Place = std::ranges::find(Worn, Item.Serial);
		return Place != Worn.end() ? static_cast<int32>(Place - Worn.begin()) : -1;
	}
}

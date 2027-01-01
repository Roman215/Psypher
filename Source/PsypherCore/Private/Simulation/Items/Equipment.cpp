#include "Simulation/PlayerInventory.h"

#include "Simulation/Data/EquipmentData.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr int32 Places = 3;

		/** The bonuses of an item that is an accessory, or none. */
		const EquipmentData::FAccessory* FindAccessory(int32 Item)
		{
			const int32 Index = Item - EquipmentData::FirstItem;
			return static_cast<uint32>(Index) < std::size(EquipmentData::Accessories)
				? &EquipmentData::Accessories[static_cast<std::size_t>(Index)] : nullptr;
		}

		/** A bonus's value as the sum takes it: a rate adds what it is above one. */
		float SumTerm(int32 Kind, float Value)
		{
			return Kind == EquipmentBonus::DropRate ? Value - 1.0f : Value;
		}
	}

	const FInventoryItem* FPlayerInventory::FindSerial(uint16 Serial) const
	{
		for (const FInventoryItem& Record : Records)
		{
			if (Record.Serial == Serial)
			{
				return &Record;
			}
		}
		return nullptr;
	}

	const FInventoryItem* FPlayerInventory::WornIn(int32 Place) const
	{
		const uint16 Serial = Worn[static_cast<std::size_t>(Place)];
		return Serial != 0 ? FindSerial(Serial) : nullptr;
	}

	bool FPlayerInventory::Wear(const FInventoryItem& Item, int32 Place)
	{
		if (static_cast<uint32>(Place) >= static_cast<uint32>(Places) || FindAccessory(Item.Item) == nullptr)
		{
			return false;
		}
		Worn[static_cast<std::size_t>(Place)] = Item.Serial;
		CountWorn();
		return true;
	}

	bool FPlayerInventory::TakeOff(const FInventoryItem& Item)
	{
		if (FindAccessory(Item.Item) == nullptr)
		{
			return false;
		}
		const auto Place = std::ranges::find(Worn, Item.Serial);
		if (Place == Worn.end())
		{
			return false;
		}
		*Place = 0;
		CountWorn();
		return true;
	}

	void FPlayerInventory::Remove(uint16 Serial)
	{
		const auto Record = Serial != 0 ? std::ranges::find(Records, Serial, &FInventoryItem::Serial) : Records.end();
		if (Record == Records.end())
		{
			return;
		}
		// Every place it was worn in is emptied; what the accessories give is not counted again.
		for (uint16& Place : Worn)
		{
			if (Place == Record->Serial)
			{
				Place = 0;
			}
		}
		Records.erase(Record);
	}

	void FPlayerInventory::CountWorn()
	{
		WornResistance = 0.0f;
		BonusKinds = 0;
		for (int32 Place = 0; Place < Places; ++Place)
		{
			const FInventoryItem* Item = WornIn(Place);
			const EquipmentData::FAccessory* Accessory = Item != nullptr ? FindAccessory(Item->Item) : nullptr;
			if (Accessory == nullptr)
			{
				continue;
			}
			WornResistance += Accessory->Resistance;
			for (const int32 Kind : Accessory->Kinds)
			{
				if (Kind != -1 && Kind != EquipmentBonus::None)
				{
					BonusKinds |= 1u << (Kind & 31);
				}
			}
		}
	}

	float FPlayerInventory::BonusValue(int32 Kind) const
	{
		float Value = Kind == EquipmentBonus::DropRate ? 1.0f : 0.0f;
		for (int32 Place = 0; Place < Places; ++Place)
		{
			const FInventoryItem* Item = WornIn(Place);
			const EquipmentData::FAccessory* Accessory = Item != nullptr ? FindAccessory(Item->Item) : nullptr;
			if (Accessory == nullptr)
			{
				continue;
			}
			for (int32 Bonus = 0; Bonus < 2; ++Bonus)
			{
				if (Accessory->Kinds[Bonus] == Kind)
				{
					Value += SumTerm(Kind, Accessory->Values[Bonus]);
				}
			}
		}
		return Value;
	}

	int32 FPlayerInventory::Revives() const
	{
		int32 Count = 0;
		for (int32 Place = 0; Place < Places; ++Place)
		{
			const FInventoryItem* Item = WornIn(Place);
			const EquipmentData::FAccessory* Accessory = Item != nullptr ? FindAccessory(Item->Item) : nullptr;
			if (Accessory != nullptr)
			{
				Count += static_cast<int32>(std::ranges::count(Accessory->Kinds, EquipmentBonus::Revive));
			}
		}
		return std::min(Count, 3);
	}
}

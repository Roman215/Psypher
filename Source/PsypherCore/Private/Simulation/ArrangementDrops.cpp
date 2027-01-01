#include "Simulation/ArrangementDrops.h"
#include "Simulation/Data/EncounterItemData.h"

namespace Psypher
{
	int32 EncounterAcquisitionSlot(int32 Item)
	{
		const auto Index = static_cast<uint32>(Item)-419u;
		return Index < std::size(EncounterItemData::AcquisitionSlots) ? EncounterItemData::AcquisitionSlots[Index] : -1;
	}

	int32 SkillAcquisitionItem(int32 Skill)
	{
		if (Skill < 1)
		{
			return 0;
		}
		for (std::size_t Index = 0; Index < std::size(EncounterItemData::AcquisitionSlots); ++Index)
		{
			if (EncounterItemData::AcquisitionSlots[Index] == Skill)
			{
				return 419 + static_cast<int32>(Index);
			}
		}
		return 0;
	}

	bool FEncounterAcquisitions::Contains(int32 Item) const
	{
		if (Item >= 371 && Item <= 374) { return (PlayerFlags & (1u << (Item-371))) != 0; }
		if (Item >= 419 && Item <= 613)
		{
			const auto Slot = EncounterAcquisitionSlot(Item);
			return Slot < 0 ? BeforeIndexed != 0 : Indexed[Slot] != 0;
		}
		if (Item >= 643 && Item <= 703) { return Counts[Item-573] > 0; }
		if (Item >= 704 && Item <= 729) { return Counts[Item-694] != 0; }
		return false;
	}

	bool UsesAuthoredDropGrade(int32 Item)
	{
		return Item == 244 || (Item >= 375 && Item <= 400) || (Item >= 404 && Item <= 413);
	}

	bool IsDirectStageReward(int32 Item)
	{
		return (Item >= 371 && Item <= 374) || (Item >= 419 && Item <= 835);
	}

	int32 UpgradedEncounterItem(int32 Item, std::span<const std::pair<uint32,uint32>> Upgrades)
	{
		for (auto I = Upgrades.rbegin(); I != Upgrades.rend(); ++I)
		{
			if (I->first == static_cast<uint32>(Item)) { return static_cast<int32>(I->second); }
		}
		return Item;
	}

	void FActorDrops::Assign(const FCharacterFields& Character, bool Saved, const FEncounterDropContext& Context)
	{
		SaveFlag = Character.SaveFlagIndex;
		int32 RequestedTable = Character.DropTableIndex;
		if (Saved)
		{
			RequestedTable = -1;
			if (!Character.Npc && Character.ObjType == 7) { SavedTreasure = true; }
		}
		if (RoundClearBoss && (Context.Expanded || !Context.BossDropAllowed)) { return; }
		const int32 Item = Character.DropItemID;
		if (Item > 0)
		{
			FActorDropItem Drop{Item,UsesAuthoredDropGrade(Item) ? Character.DropItemGrade-1 : 0,1};
			if (Context.Expanded && Context.Acquisitions && Context.Acquisitions->Contains(Item))
			{
				Drop = EncounterItemData::Replacements[Character.CharaIndex % std::size(EncounterItemData::Replacements)];
			}
			Items.push_back(Drop);
		}
		if (RequestedTable != -1 || Item > 0) { Table = RequestedTable; }
	}
}

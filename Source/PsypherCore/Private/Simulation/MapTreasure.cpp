#include "Simulation/MapTreasure.h"

#include "Simulation/StageLayers.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		bool ExchangeAfterClear(int32 Item)
		{
			return IsDirectStageReward(Item) || (Item >= 202 && Item <= 204) || (Item >= 250 && Item <= 370);
		}

		void Upgrade(FMapStageTreasure& Slot, const FMapTreasureRules& Rules)
		{
			Slot.TrItemID = UpgradedEncounterItem(Slot.TrItemID,Rules.SecondGameItems);
			// The item upgrade and the map's own grade adjustment each apply the same increase.
			if (UsesAuthoredDropGrade(Slot.TrItemID))
			{
				Slot.TrItemGrade = static_cast<uint16>(Slot.TrItemGrade+2u*static_cast<uint32>(Rules.Parameters.Int(6676)));
			}
		}

		const FExchangeEntry& Draw(std::span<const FExchangeEntry> Choices, Simulation::FMersenneTwister& Random)
		{
			for (const auto& Choice : Choices)
			{
				if (Random.Next()%100 < Choice.Chance) { return Choice; }
			}
			return Choices.back();
		}
	}

	std::optional<FError> FMapTreasureState::Prepare(FMapStageFields& Map, const FMapTreasureRules& Rules,
		Simulation::FMersenneTwister& Random)
	{
		if (Map.LoopStage)
		{
			std::array Slots{Map.Treasures[0],Map.Treasures[1],Map.Treasures[2]};
			auto Flags = SlotFlags;
			if (Rules.Expanded)
			{
				for (auto& Slot : Slots) { if (Slot.TrItemID) { Upgrade(Slot,Rules); } }
			}
			const int32 First = Slots.front().TrItemID;
			bool RemovedFirst = false;
			std::size_t Removed = 0;
			for (std::size_t I = 0; I < Slots.size(); ++I)
			{
				const int32 Item = Slots[I].TrItemID;
				const bool Replace = Rules.PreviousGrade != -1 ? ExchangeAfterClear(Item) :
					Rules.Expanded && Rules.Acquisitions && Rules.Acquisitions->Contains(Item);
				if (!Replace) { continue; }
				if (I == 0) { RemovedFirst = true; }
				std::move(Slots.begin()+I+1,Slots.end(),Slots.begin()+I);
				std::move(Flags.begin()+I+1,Flags.end(),Flags.begin()+I);
				Slots.back() = {0,0,0,1};
				Flags.back() = 0;
				++Removed;
			}
			if (Removed)
			{
				const auto Level = static_cast<std::size_t>(std::clamp(Rules.Level,1,7)-1);
				if (Level >= Rules.Exchange.Levels.size() || Rules.Exchange.Levels[Level].empty())
				{
					return MakeError("map treasure: missing exchange list for the stage level");
				}
				auto Slot = std::find_if(Slots.begin(),Slots.end(),[](auto S) { return S.TrItemID == 0; });
				for (std::size_t I = 0; I < Removed; ++I,++Slot)
				{
					const auto& Entry = Draw(Rules.Exchange.Levels[Level],Random);
					Slot->TrItemID = static_cast<int32>(Entry.Item);
					Slot->TrItemGrade = Entry.Grade;
					Slot->TrItemNum = Entry.Count;
				}
			}
			OriginalFirstItem = First;
			FirstExchanged |= RemovedFirst;
			SlotFlags = Flags;
			std::copy(Slots.begin(),Slots.end(),Map.Treasures.begin());
		}
		if (Rules.Round == 10 && Map.OedDrops.size() == 1) { Map.OedDrops[0] = FStageProgress::OwnFlag; }
		return {};
	}

	TResult<std::vector<FRoundRewardMap>> PrepareRoundRewardMaps(const FItemTree& Round, int32 Player,
		const FStageGrades& Grades, FMapTreasureRules Rules, Simulation::FMersenneTwister& Random)
	{
		std::vector<FRoundRewardMap> Maps;
		int32 Battle = 0;
		auto Visit = [&](auto&& Self, const FItem& Item) -> void {
			if (const auto* M = std::get_if<FMapStageFields>(&Item.Fields))
			{
				FStageClearLocation Location{M->LoopStage || M->StageBattle == 2 ? Battle++ : -1,static_cast<uint16>(Maps.size())};
				Maps.push_back({Item.Label,Location,*M,{}});
			}
			for (const auto& Child : Item.Children) { Self(Self,Child); }
		};
		Visit(Visit,Round.Root);
		auto Draws = Random;
		for (auto& Entry : Maps)
		{
			Rules.PreviousGrade = Grades.Best(Player,Rules.Round,Entry.Location.BattleIndex);
			if (auto Error = Entry.Treasure.Prepare(Entry.Map,Rules,Draws)) { return *Error; }
		}
		Random = Draws;
		return Maps;
	}
}

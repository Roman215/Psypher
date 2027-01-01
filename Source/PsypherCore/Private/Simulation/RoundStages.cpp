#include "Simulation/RoundStages.h"

#include <algorithm>

namespace Psypher
{
	FRoundStages::FRoundStages(const FItem& Round) : RoundFields(std::get_if<FRoundFields>(&Round.Fields))
	{
		int32 Battles = 0;
		MapStages.resize(Round.Children.size());
		for (std::size_t Index = 0; Index < Round.Children.size(); ++Index)
		{
			const FItem& Item = Round.Children[Index];
			const auto* Fields = std::get_if<FMapStageFields>(&Item.Fields);
			if (Fields == nullptr)
			{
				continue;
			}
			FStage& Stage = MapStages[Index];
			Stage.Item = &Item;
			Stage.Fields = Fields;
			Stage.FirstDoor = MapDoors.size();
			Stage.Battle = Fields->LoopStage || Fields->StageBattle == 2 ? Battles++ : -1;
			if (!HomePoint && Fields->HomePoint)
			{
				HomePoint = Index;
			}
			for (const FItem& Child : Item.Children)
			{
				if (const auto* Door = std::get_if<FMapPortalFields>(&Child.Fields))
				{
					MapDoors.push_back({Door, Index, {}});
				}
			}
			Stage.EndDoor = MapDoors.size();
		}
		for (std::size_t From = 0; From < MapDoors.size(); ++From)
		{
			// Bound again, a door lets go of the one it was bound to from the other side.
			FDoor& Door = MapDoors[From];
			if (Door.Peer)
			{
				MapDoors[*Door.Peer].Peer.reset();
				Door.Peer.reset();
			}
			if (Door.Fields->LinkMsLabel.empty())
			{
				continue;
			}
			const std::optional<std::size_t> Stage = StageOf(Door.Fields->LinkMsLabel);
			if (const auto To = Stage ? DoorOf(*Stage, Door.Fields->LinkPtLabel) : std::nullopt)
			{
				Door.Peer = *To;
				MapDoors[*To].Peer = From;
			}
		}
		if (HomePoint)
		{
			MarkHome(*HomePoint);
		}
	}

	const FItem* FRoundStages::Find(const FItem& Root)
	{
		for (const FItem& Child : Root.Children)
		{
			if (std::holds_alternative<FMapStageFields>(Child.Fields))
			{
				return &Root;
			}
			if (const FItem* Found = Find(Child))
			{
				return Found;
			}
		}
		return nullptr;
	}

	std::optional<std::size_t> FRoundStages::CheckPoint(std::size_t Index) const
	{
		if (RoundFields == nullptr || RoundFields->CheckPoints.size() <= Index)
		{
			return std::nullopt;
		}
		const FRoundCheckPoint& Point = RoundFields->CheckPoints[Index];
		const std::size_t Stage = static_cast<std::size_t>(Point.Stage), Door = static_cast<std::size_t>(Point.Portal);
		if (MapStages.size() <= Stage || MapStages[Stage].EndDoor - MapStages[Stage].FirstDoor <= Door)
		{
			return std::nullopt;
		}
		return MapStages[Stage].FirstDoor + Door;
	}

	void FRoundStages::MarkHome(std::size_t Stage)
	{
		if (MapStages[Stage].bJoinsHome)
		{
			return;
		}
		MapStages[Stage].bJoinsHome = true;
		for (std::size_t Door = MapStages[Stage].FirstDoor; Door < MapStages[Stage].EndDoor; ++Door)
		{
			if (const std::optional<std::size_t> Next = StageBehind(Door))
			{
				MarkHome(*Next);
			}
		}
	}

	std::optional<std::size_t> FRoundStages::FirstBeginning() const
	{
		const auto Found = std::ranges::find_if(MapStages, [](const FStage& Stage)
		{
			return Stage.Fields != nullptr && Stage.Fields->FirstRoundStart;
		});
		return Found != MapStages.end() ? std::optional(static_cast<std::size_t>(Found - MapStages.begin())) : std::nullopt;
	}

	std::optional<std::size_t> FRoundStages::Beginning() const
	{
		std::optional<std::size_t> First;
		for (std::size_t Index = 0; Index < MapStages.size(); ++Index)
		{
			const FMapStageFields* Fields = MapStages[Index].Fields;
			if (Fields != nullptr && Fields->RoundStart)
			{
				return Index;
			}
			if (Fields != nullptr && !First)
			{
				First = Index;
			}
		}
		return First;
	}

	std::optional<std::size_t> FRoundStages::StageOf(std::string_view Label) const
	{
		const auto Found = std::ranges::find_if(MapStages,
			[Label](const FStage& Stage) { return Stage.Item != nullptr && Stage.Item->Label == Label; });
		return Found != MapStages.end() ? std::optional(static_cast<std::size_t>(Found - MapStages.begin())) : std::nullopt;
	}

	std::optional<std::size_t> FRoundStages::DoorOf(std::size_t Stage, std::string_view Label) const
	{
		for (std::size_t Door = MapStages[Stage].FirstDoor; Door < MapStages[Stage].EndDoor; ++Door)
		{
			if (MapDoors[Door].Fields->PortalLabel == Label)
			{
				return Door;
			}
		}
		return std::nullopt;
	}
}

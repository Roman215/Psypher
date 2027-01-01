#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include "Formats/ItemTree.h"

namespace Psypher
{
	/** The kinds of a round's map stages that are told apart: flown through, and the cafés. */
	namespace MapStageType
	{
		constexpr int32 Shooting = 1, FirstCafe = 2, LastCafe = 3;
	}

	/**
	 * The map stages of a round and the doors between them. Stages are numbered by their place among the round's
	 * children, doors through all the stages in order. The tree the round was read from must outlive it.
	 */
	class FRoundStages
	{
	public:
		struct FStage
		{
			/** None for a child of the round that is no map stage. */
			const FItem* Item = nullptr;
			const FMapStageFields* Fields = nullptr;
			std::size_t FirstDoor = 0, EndDoor = 0;
			/** Its place among the round's battles, or -1. */
			int32 Battle = -1;
			/** Doors join it to the round's home point, where its people are met. */
			bool bJoinsHome = false;

			bool IsBattle() const { return 0 <= Battle; }
			/** Its people are met there, and nobody is fought. */
			bool IsPeaceful() const
			{
				constexpr int32 Peace = 3;
				return bJoinsHome || (Fields != nullptr && Fields->StageBattle == Peace);
			}
		};
		struct FDoor
		{
			const FMapPortalFields* Fields = nullptr;
			std::size_t Stage = 0;
			/** The door it leads to. */
			std::optional<std::size_t> Peer;
		};

		PSYPHERCORE_API explicit FRoundStages(const FItem& Round);
		/** The round among a tree's items: the parent of its map stages. */
		PSYPHERCORE_API static const FItem* Find(const FItem& Root);

		const std::vector<FStage>& Stages() const { return MapStages; }
		const std::vector<FDoor>& Doors() const { return MapDoors; }
		/** The map stage of a label. */
		PSYPHERCORE_API std::optional<std::size_t> StageOf(std::string_view Label) const;
		/** The stage the round is begun on: the one marked so, or its first. */
		PSYPHERCORE_API std::optional<std::size_t> Beginning() const;
		/** The stage it is begun on as the story first comes to it (none: as ever). */
		PSYPHERCORE_API std::optional<std::size_t> FirstBeginning() const;
		/** The round's home point (none: it has none). */
		std::optional<std::size_t> Home() const { return HomePoint; }
		/** The door of a check point, by its index (none: the round has no such one). */
		PSYPHERCORE_API std::optional<std::size_t> CheckPoint(std::size_t Index) const;
		/** The door of a label on a stage. */
		PSYPHERCORE_API std::optional<std::size_t> DoorOf(std::size_t Stage, std::string_view Label) const;
		/** The stage a door leads to. */
		std::optional<std::size_t> StageBehind(std::size_t Door) const
		{
			const std::optional<std::size_t>& Peer = MapDoors[Door].Peer;
			return Peer ? std::optional(MapDoors[*Peer].Stage) : std::nullopt;
		}

	private:
		void MarkHome(std::size_t Stage);

		std::optional<std::size_t> HomePoint;
		const FRoundFields* RoundFields = nullptr;
		std::vector<FStage> MapStages;
		std::vector<FDoor> MapDoors;
	};
}

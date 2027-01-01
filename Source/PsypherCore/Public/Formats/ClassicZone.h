#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/** Where in its stage a door is: in the ring, at its left or its right end, or in the ring within a gate of light. */
	enum class EZoneDoorSide : uint8 { Ring, Left, Right, Gate };

	/** A way out of a stage of a zone. */
	struct FZoneDoor
	{
		/** The stage it leads to and the door there (none: it leads nowhere). */
		struct FWay
		{
			int32 Stage = 0;
			int32 Door = 0;
		};

		float X = 0.0f;
		std::optional<FWay> To;
		int32 Number = 0;
		/** Its place on the zone's map. */
		std::array<int16, 2> OnMap{};
		EZoneDoorSide Side = EZoneDoorSide::Ring;
	};

	/** What waits in a stage, as the zone's map tells it. */
	namespace ZoneStageKinds
	{
		/** Battles from the easiest on, up to this one. */
		constexpr int32 HardestBattle = 4;
		constexpr int32 MiddleBoss = 5, Boss = 6, Shop = 7;
	}

	namespace ZoneStageFlags
	{
		/** Its ground goes round; the zone begins in it. */
		constexpr uint32 GoesRound = 0x01, Beginning = 0x02;
		/** While one is in it there is no map. */
		constexpr uint32 NoMap = 0x20;
	}

	/** A stage of a zone. */
	struct FZoneStage
	{
		/** What it is: a stage, or a way out to the world's map or to the Pooka village. */
		enum class EWay : uint8 { Stage = 0, WorldMap = 2, Village = 3 };

		/** What its battle leaves in a chest. */
		struct FReward
		{
			/** For which of a battle's ranks it is, by a number of the file's. */
			int32 When = 0;
			/** None: -1. */
			int32 Item = -1;
			int32 Count = 1;
			uint8 Grade = 0;

			/** A battle of this rank brings it: from the best, 0, to the last, 4. */
			PSYPHERCORE_API bool IsGivenAt(int32 Rank) const;
		};
		static constexpr std::size_t RewardCount = 5;

		EWay Way = EWay::Stage;
		int32 Number = 0;
		/** Its place on the zone's map, how large it is there, and where on its rim she stands who is at the area's beginning (radians). */
		std::array<int16, 2> OnMap{};
		int32 Size = 0;
		float Angle = 0.0f;
		/** Its area and the script that is run in it. */
		std::string Area;
		std::string Script;
		uint32 Flags = 0;
		std::array<FReward, RewardCount> Rewards{};
		/** One of `ZoneStageKinds`, and how hard it is. */
		int32 Kind = 0;
		int32 Hardness = 0;
		/** By which of the game's tables mandragoras are hidden in its ground (0: none are). */
		int32 Mandragoras = 0;
		/** The time its battle is measured by, in seconds. */
		int32 Time = 0;
		std::vector<FZoneDoor> Doors;
	};

	/** A chapter's stages, joined by their doors. */
	struct FClassicZone
	{
		/** The level its foes are reckoned from. */
		float Level = 1.0f;
		std::vector<FZoneStage> Stages;

		PSYPHERCORE_API const FZoneStage* Find(int32 Number) const;
		/** The one the zone begins in. */
		PSYPHERCORE_API const FZoneStage* Beginning() const;
	};

	/**
	 * Reads a zone (.zld), the same bytes on both consoles: little-endian, a head of 16 bytes, then parts, each with 16 bytes before
	 * it (its kind and how many), to a kind of 0xFFFF. Kind 0 is the zone's own record (0x44 bytes), kind 1 its stages, 0xA4 bytes
	 * each and right behind each its doors, 0x10 bytes each, whose places are told in lengths of 600. A part that runs past the file, a
	 * door that leads to one that is not there or a zone without a beginning makes the file an error.
	 */
	PSYPHERCORE_API TResult<FClassicZone> ReadClassicZone(std::span<const uint8> Bytes);
}

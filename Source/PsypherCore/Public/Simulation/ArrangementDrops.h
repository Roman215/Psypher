#pragma once

#include "Formats/ItemTree.h"
#include "Simulation/RewardRates.h"

namespace Psypher
{
	namespace Simulation { class FMersenneTwister; }
	struct FRefinedParameters;
	struct FActorDropItem
	{
		int32 Item = 0, Grade = 0, Count = 1;
	};

	/** The player and shared save fields consulted for a repeat acquisition. */
	struct FEncounterAcquisitions
	{
		uint8 PlayerFlags = 0;
		std::array<uint8,190> Indexed{};
		uint8 BeforeIndexed = 0;
		std::array<int8,131> Counts{};
		PSYPHERCORE_API bool Contains(int32 Item) const;
	};

	struct FEncounterDropContext
	{
		bool Expanded = false, BossDropAllowed = false;
		const FEncounterAcquisitions* Acquisitions = nullptr;
	};

	/**
	 * A drop table's group whose chances reach 100%: the original's draw can reach 100 itself, so one draw in 32,768
	 * gives nothing. The port's fix pays it always; the original's odds keep the miss.
	 */
	enum class EGuaranteedDrops { AlwaysPay, OriginalOdds };

	/**
	 * What a better drop rate does for a table's group. The original holds the draw against each row's bettered chance but
	 * takes the plain one off it for the next, so the first, mostly coins, gains nearly all of it and covers those behind.
	 * The port's fix betters every row alike.
	 */
	enum class EDropBonuses : uint8 { Original, EveryRow };

	struct FActorDrops
	{
		int32 Table = -1;
		std::vector<FActorDropItem> Items;
		bool SavedTreasure = false, RoundClearBoss = false;
		uint16 SaveFlag = 0xffff;
		bool SkipTableRoll = false, SkipUpgrade = false;
		PSYPHERCORE_API void Assign(const FCharacterFields& Character, bool Saved, const FEncounterDropContext& Context);
		/** What the table gives is drawn by its chances, each so many times as often as `Rate` has it. */
		PSYPHERCORE_API void PrepareRelease(Simulation::FMersenneTwister& Random, float EffectRate, float PassiveRate,
			bool Expanded, const FRefinedParameters& Parameters, std::span<const std::pair<uint32,uint32>> Upgrades,
			const FEncounterAcquisitions& Acquired, EGuaranteedDrops Guaranteed = EGuaranteedDrops::AlwaysPay,
			EDropBonuses Bonuses = EDropBonuses::Original, ERewardRate Rate = ERewardRate::Original);
	};

	PSYPHERCORE_API bool UsesAuthoredDropGrade(int32 Item);
	PSYPHERCORE_API int32 InitialActorDropTable(int32 Type, int32 Variant, uint16 StageTier);
	PSYPHERCORE_API int32 EncounterAcquisitionSlot(int32 Item);
	/** The item that brings a skill (1-109), or 0. */
	PSYPHERCORE_API int32 SkillAcquisitionItem(int32 Skill);
	PSYPHERCORE_API bool IsDirectStageReward(int32 Item);
	PSYPHERCORE_API int32 UpgradedEncounterItem(int32 Item, std::span<const std::pair<uint32,uint32>> Upgrades);
}

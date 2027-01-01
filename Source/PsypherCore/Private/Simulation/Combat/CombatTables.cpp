#include "Simulation/Combat/CombatTables.h"

#include "Games/Data/RefinedActorAssets.h"
#include "Simulation/Combat/Data/CombatTableData.h"

#include <algorithm>
#include <span>
#include <vector>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t AttackCount = std::size(CombatTableData::AttackWords) / 27;
		constexpr std::size_t RowCount = std::size(CombatTableData::CharacterRowWords) / 28;
		constexpr std::size_t ShotCount = std::size(CombatTableData::ShotWords) / 10;
		static_assert(RowCount == RefinedActorData::CharactersOffsets[std::size(RefinedActorData::CharactersOffsets) - 1]);

		std::size_t Column(EDifficulty Difficulty)
		{
			return std::min<std::size_t>(static_cast<std::size_t>(Difficulty), 3);
		}

		/** The table's records, each made once from its words. */
		template <typename TRecord, std::size_t Words, std::size_t Count>
		const std::vector<TRecord>& Records(const uint32 (&Table)[Words * Count])
		{
			static const std::vector<TRecord> Made = [&Table]
			{
				std::vector<TRecord> Out(Count);
				for (std::size_t Index = 0; Index < Count; ++Index)
				{
					std::copy_n(&Table[Index * Words], Words, Out[Index].Words.begin());
				}
				return Out;
			}();
			return Made;
		}
	}

	const FAttackRecord* FindAttack(int32 Number)
	{
		if (Number < 0 || static_cast<std::size_t>(Number) >= AttackCount)
		{
			return nullptr;
		}
		return &Records<FAttackRecord, 27, AttackCount>(CombatTableData::AttackWords)[Number];
	}

	const FShotRecord* FindShot(int32 Kind)
	{
		if (Kind < 0 || static_cast<std::size_t>(Kind) >= ShotCount)
		{
			return nullptr;
		}
		return &Records<FShotRecord, 10, ShotCount>(CombatTableData::ShotWords)[Kind];
	}

	int32 AttackSkill(int32 Attack)
	{
		const auto& Table = CombatTableData::AttackSkills;
		const auto Found = std::lower_bound(std::begin(Table), std::end(Table), Attack,
			[](const std::array<uint16, 2>& Entry, int32 Number) { return Entry[0] < Number; });
		return Found != std::end(Table) && (*Found)[0] == Attack ? (*Found)[1] : -1;
	}

	const std::array<float, 4>& HunterZone(int32 Index)
	{
		static const auto Zones = []
		{
			std::array<std::array<float, 4>, std::size(CombatTableData::HunterZones)> Out{};
			for (std::size_t Zone = 0; Zone < Out.size(); ++Zone)
			{
				std::copy_n(CombatTableData::HunterZones[Zone], 4, Out[Zone].begin());
			}
			return Out;
		}();
		return Zones[static_cast<std::size_t>(Index)];
	}

	const std::array<float, 4>& CasterZone()
	{
		static const std::array<float, 4> Zone{CombatTableData::CasterZone[0], CombatTableData::CasterZone[1],
			CombatTableData::CasterZone[2], CombatTableData::CasterZone[3]};
		return Zone;
	}

	const FCharacterCombat* FindCharacterCombat(int32 Type, int32 Variant)
	{
		const std::span<const uint16> Offsets = RefinedActorData::CharactersOffsets;
		const int64 Kind = static_cast<int64>(Type) - 2;
		if (Kind < 0 || static_cast<uint64>(Kind) >= Offsets.size() - 1 || Variant < 0
			|| Variant >= Offsets[Kind + 1] - Offsets[Kind])
		{
			return nullptr;
		}
		const FCharacterCombat& Row = Records<FCharacterCombat, 28, RowCount>(CombatTableData::CharacterRowWords)[
			Offsets[Kind] + Variant];
		return std::all_of(Row.Words.begin(), Row.Words.end(), [](uint32 Word) { return Word == 0; }) ? nullptr : &Row;
	}

	const FGrowth* FindGrowth(int32 Type, int32 Variant, int32 Level, bool bAlternate)
	{
		const FCharacterCombat* Combat = FindCharacterCombat(Type, Variant);
		if (Combat == nullptr)
		{
			return nullptr;
		}
		const uint32 Table = static_cast<uint32>(Combat->GrowthTable());
		if (Table >= 10)
		{
			return nullptr;
		}
		const int32 Clamped = Level < 0 ? 0 : std::min(Level, 98);
		// Tables 0-4 have one form; 5-9 a plain and an alternate each, laid out in that order after them.
		const std::size_t Index = Table < 5 ? Table : 5 + (Table - 5) * 2 + (bAlternate ? 1 : 0);
		static_assert(sizeof(FGrowth) == sizeof(CombatTableData::FGrowthLevel));
		return reinterpret_cast<const FGrowth*>(&CombatTableData::Growth[Index][Clamped]);
	}

	namespace CombatDifficulty
	{
		float EnemyHitPointRate(EDifficulty Difficulty, bool bBoss)
		{
			return (bBoss ? CombatTableData::EnemyHitPointRatesBoss : CombatTableData::EnemyHitPointRates)[Column(Difficulty)];
		}

		float MeleeBudget(EDifficulty Difficulty, int32 Mode)
		{
			if (Mode == 2)
			{
				return 1.0f;
			}
			return (Mode == 1 ? CombatTableData::BattleBudgetsModeOne : CombatTableData::BattleMeleeBudgets)[Column(Difficulty)];
		}

		float RangedBudget(EDifficulty Difficulty, int32 Mode)
		{
			if (Mode == 2)
			{
				return 1.0f;
			}
			return (Mode == 1 ? CombatTableData::BattleBudgetsModeOne : CombatTableData::BattleRangedBudgets)[Column(Difficulty)];
		}

		int32 RetargetTime(EDifficulty Difficulty)
		{
			return CombatTableData::BattleRetargetTimes[Column(Difficulty)];
		}

		int32 StanceGuardWait(EDifficulty Difficulty, int32 Mode)
		{
			if (Mode == 2)
			{
				return -1;
			}
			return (Mode == 1 ? CombatTableData::StanceGuardWaitsModeOne : CombatTableData::StanceGuardWaits)
				[Column(Difficulty)];
		}

		int32 CounterWait(EDifficulty Difficulty, int32 Mode)
		{
			return Mode == 2 ? -1 : CombatTableData::CounterGuardWaits[Column(Difficulty)];
		}

		int32 CounterGuardCount(EDifficulty Difficulty, int32 Mode, bool bBoss)
		{
			if (Mode == 2)
			{
				return -1;
			}
			return (bBoss ? CombatTableData::CounterGuardCountsBoss : CombatTableData::CounterGuardCounts)[Column(Difficulty)];
		}

		bool Expert(EDifficulty Difficulty)
		{
			return Difficulty == EDifficulty::Hard || Difficulty == EDifficulty::Hardest;
		}

		bool StanceGuards(EDifficulty Difficulty, int32 Mode, Simulation::FMersenneTwister& Random)
		{
			const uint32 Chance = Mode == 2 ? 0u : static_cast<uint32>(CombatTableData::StanceGuardChances[Column(Difficulty)]);
			return Random.Next() % 100u < Chance;
		}

		int32 ItemSlots(EDifficulty Difficulty)
		{
			return CombatTableData::BattleItemSlots[Column(Difficulty)];
		}

		int32 FelledBombs(EDifficulty Difficulty)
		{
			return CombatTableData::DwarfFelledBombs[Column(Difficulty)];
		}

		bool HeldItemBreaks(EDifficulty Difficulty, Simulation::FMersenneTwister& Random)
		{
			const uint32 Chance = static_cast<uint32>(CombatTableData::HeldItemBreakChances[Column(Difficulty)]);
			return Random.Next() % 100u < Chance;
		}

		int32 HeldItemDrops(EDifficulty Difficulty, bool bBoss)
		{
			return bBoss ? 9 : CombatTableData::HeldItemDrops[Column(Difficulty)];
		}

		float ShotSpeedRate(EDifficulty Difficulty)
		{
			return CombatTableData::ShotSpeedRates[Column(Difficulty)];
		}

		float StatusDamageRate(EDifficulty Difficulty, int32 Mode, bool bBurn)
		{
			if (Mode == 2)
			{
				return 0.1f;
			}
			return (Mode == 1 && bBurn ? CombatTableData::StatusDamageRatesModeOne
				: CombatTableData::StatusDamageRates)[Column(Difficulty)];
		}

		int32 BurnInterval(int32 Level)
		{
			return static_cast<uint32>(Level - 1) < 3 ? CombatTableData::BurnIntervals[Level - 1] : 15;
		}

		std::array<float, 2> AttackBlend(bool bFlagged)
		{
			return bFlagged ? CombatTableData::DamageAttackBlend : CombatTableData::DamageAttackBlendPlain;
		}

		std::array<float, 2> DefenceBlend(bool bFlagged)
		{
			return bFlagged ? CombatTableData::DamageDefenceBlend : CombatTableData::DamageDefenceBlendPlain;
		}
	}
}

#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/HitRecord.h"
#include "Simulation/EncounterScore.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>
#include <utility>

namespace Psypher
{
	namespace
	{
		namespace Parameter
		{
			/** How long her chain lasts after a strike, and how long after one of her shots' another counts. */
			constexpr std::size_t ChainBreaksAfter = 0x168, ShotsCountEvery = 0x197;
			/** The speed up a coin struck out of a foe is made with. */
			constexpr std::size_t CoinRise = 0x15A;
		}

		/** Cornelius's, Mercedes's and Oswald's abilities by which a critical strike heals them, in thousandths of their
		 * most hit points (0 none). */
		constexpr std::array<int32, 5> CriticalHeals = {0, 39, 62, 83, 0};

		/** Cornelius's ability that counts the skills he uses within a chain, up to its second value. */
		constexpr int32 ChainedSkills = 38;

		/** The coins a foe is struck for under the blessing, by its potion's grade: each with its part of the draw. */
		using FCoinDraw = std::array<std::pair<int32, uint32>, 5>;
		constexpr std::array<FCoinDraw, 9> CoinDraws{{
			{{{418, 0}, {417, 0}, {415, 0}, {416, 0}, {414, 100}}},
			{{{418, 0}, {417, 0}, {415, 0}, {416, 10}, {414, 90}}},
			{{{418, 0}, {417, 0}, {415, 0}, {416, 12}, {414, 88}}},
			{{{418, 0}, {417, 0}, {415, 5}, {416, 15}, {414, 80}}},
			{{{418, 0}, {417, 0}, {415, 6}, {416, 18}, {414, 76}}},
			{{{418, 0}, {417, 0}, {415, 7}, {416, 20}, {414, 73}}},
			{{{418, 0}, {417, 4}, {415, 8}, {416, 23}, {414, 64}}},
			{{{418, 0}, {417, 5}, {415, 9}, {416, 26}, {414, 60}}},
			{{{418, 2}, {417, 6}, {415, 10}, {416, 30}, {414, 52}}},
		}};

		int32 DrawCoin(int8 Grade, uint32 Drawn)
		{
			const FCoinDraw& Draw = CoinDraws[std::min(static_cast<std::size_t>(std::max<int8>(Grade, 0)), CoinDraws.size() - 1)];
			uint32 Sum = 0;
			for (const auto& [Coin, Weight] : Draw)
			{
				Sum += Weight;
			}
			uint32 Left = Drawn % Sum;
			for (const auto& [Coin, Weight] : Draw)
			{
				if (Left < Weight)
				{
					return Coin;
				}
				Left -= Weight;
			}
			return Draw.back().first;
		}

		/** One of the battle's foes: no thing lying about, no shot. */
		bool IsFoe(const FRefinedObject& Target)
		{
			return Target.IsEnemy() && !Target.IsWorldItem() && Target.AsShot() == nullptr;
		}
	}

	void FRefinedPlayer::AfterStrike(FHitRecord& Hit)
	{
		DamageFrames[(DamageFrame + DamageFrames.size() - 1) % DamageFrames.size()] += Hit.Damage;
		CountStrike(Hit);
		FRefinedObject* Target = Hit.Target;
		if (Target == nullptr || !IsFoe(*Target))
		{
			return;
		}
		const bool bTurnedAway = (Hit.Flags & HitFlag::Guarded) != 0 && (Hit.Flags & HitFlag::GuardCrushed) == 0;
		if (!bTurnedAway && (Target->HitPoints != 0 || (Hit.Flags & HitFlag::Died) != 0))
		{
			if (const FAttachedEffect* Riches = FindEffect(EffectKind::Riches);
				Riches != nullptr && Random.Next() % 100u < static_cast<uint32>(static_cast<int64>(Riches->Values[0])))
			{
				CoinPlace = PointIn(Hit.Box);
				StruckCoin = DrawCoin(Riches->Grade, Random.Next());
			}
			if (Inventory.HasBonus(EquipmentBonus::StrikeHeal))
			{
				const float Healed = EquipmentBonus(EquipmentBonus::StrikeHeal) * static_cast<float>(Hit.Damage) * 0.01f;
				Heal(Healed < 1.0f ? 1 : static_cast<int32>(Healed));
			}
		}
		if ((Hit.Flags & HitFlag::Critical) == 0 || Target->HitPoints == 0)
		{
			return;
		}
		const int32 Ability = static_cast<std::size_t>(Character) < CriticalHeals.size()
			? CriticalHeals[static_cast<std::size_t>(Character)] : 0;
		if (const FSkillRecord* Record = Ability != 0 ? AbilityRecord(Ability) : nullptr)
		{
			Heal(static_cast<int32>(static_cast<float>(MostHitPoints()) * static_cast<float>(Record->Values[0]) * 0.001f));
		}
	}

	void FRefinedPlayer::CountStrike(const FHitRecord& Hit)
	{
		// Her shots' strikes count no more often than at an interval.
		const bool bByShot = Hit.Attacker != nullptr && Hit.Attacker->AsShot() != nullptr;
		if ((bByShot && 0 < ShotCountWait) || (Hit.Flags & HitFlag::Guarded) != 0)
		{
			return;
		}
		if (bByShot)
		{
			ShotCountWait = static_cast<int32>(Parameters.Float(Parameter::ShotsCountEvery));
		}
		if (Hit.Target == nullptr || Objects == nullptr || !Objects->Screens.Chain.bStands || !Hit.Target->IsEnemy())
		{
			return;
		}
		constexpr int32 LongestChain = 999;
		ChainCount = std::min(ChainCount + 1, LongestChain);
		ChainBreaksIn = static_cast<int32>(Parameters.Float(Parameter::ChainBreaksAfter));
		Objects->Screens.Chain.Show(ChainCount, ChainBreaksIn);
		if (FEncounterScore* Score = Objects->Score())
		{
			if ((Hit.Flags & HitFlag::Killed) != 0 && (Hit.Flags & HitFlag::Overkill) != 0)
			{
				Score->Count(EScoreTally::Overkills);
			}
			Score->CountChain(ChainCount);
		}
		Objects->Trophies.Strike(ChainCount);
	}

	void FRefinedPlayer::CountSkill()
	{
		if (const FSkillRecord* Record = AbilityRecord(ChainedSkills); Record != nullptr && 0 < ChainCount)
		{
			ChainSkills = std::min(ChainSkills + 1, Record->Values[1]);
		}
		if (FEncounterScore* Score = Objects != nullptr && Action() != PlayerAction::Skill ? Objects->Score() : nullptr)
		{
			Score->Count(EScoreTally::Skills);
		}
	}

	void FRefinedPlayer::RunChainClock()
	{
		if (0 < ChainBreaksIn && --ChainBreaksIn == 0)
		{
			BreakChain(false);
		}
	}

	void FRefinedPlayer::BreakChain(bool bAtOnce)
	{
		ChainCount = ChainSkills = 0;
		if (Objects != nullptr)
		{
			Objects->Screens.Chain.Break(bAtOnce);
		}
	}

	void FRefinedPlayer::BeginStrikes()
	{
		BreakChain(true);
		ShareTaken = 0.0f;
	}

	void FRefinedPlayer::SumDamage()
	{
		if (0 < ShotCountWait)
		{
			--ShotCountWait;
		}
		constexpr int32 MostShown = 99999;
		DamageLately = 0;
		for (const int32 Dealt : DamageFrames)
		{
			DamageLately = std::min(DamageLately + Dealt, MostShown);
		}
		DamageFrames[DamageFrame] = 0;
		DamageFrame = (DamageFrame + 1) % DamageFrames.size();
	}

	void FRefinedPlayer::DropStruckCoin()
	{
		if (StruckCoin != 0 && Objects != nullptr)
		{
			Objects->MakeWorldItem(StruckCoin, 0, CoinPlace, {0.0f, Parameters.Float(Parameter::CoinRise)});
		}
		StruckCoin = 0;
	}

	void FRefinedPlayer::CountBlow(const FHitRecord& Hit)
	{
		const bool bGuarded = (Hit.Flags & HitFlag::Guarded) != 0;
		if (FEncounterScore* Score = Objects != nullptr ? Objects->Score() : nullptr)
		{
			if (bGuarded)
			{
				Score->Count(EScoreTally::Guards);
			}
			else if (Hit.Damage != 0)
			{
				Score->Hurt();
			}
		}
		if (!bGuarded && 0 < Hit.Damage && MostHitPoints() != 0)
		{
			ShareTaken += static_cast<float>(Hit.Damage) / static_cast<float>(MostHitPoints());
		}
	}
}

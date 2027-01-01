#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Data/GrowthData.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		namespace Parameter
		{
			/** The share of her most hit points each level reached gives back. */
			constexpr std::size_t LevelUpHeal = 0xE1;
		}

		/** The last level; the growth tables are read held within the first and it. */
		constexpr int32 LastLevel = 98;
		/** The round whose defeats score nothing: the boss rush. */
		constexpr int32 UnscoredRound = 10;
		/** The one type whose eighth class takes smaller shares by its variant. */
		constexpr int32 SmallerSharesType = 0x2E;

		int32 ExperienceToReach(int32 Level)
		{
			return GrowthData::ExperienceToReach[std::clamp(Level, 0, LastLevel)];
		}

		int32 LevelGain(int32 Level)
		{
			return GrowthData::LevelGains[std::clamp(Level, 0, LastLevel)];
		}

		/** Each character's ability that raises the experience she gains: Gwendolyn's 123, and every character's
		 * sixteenth on from it. */
		int32 ExperienceSkill(int32 Character)
		{
			return static_cast<uint32>(Character) < 5u ? Character * 16 + 0x7B : -1;
		}

		/** The least and most of a kill's score, as shares of the span her level takes, by the defeated body's class
		 * (its row's growth table); false for a class that takes the plain shares. */
		bool ClassShares(const FRefinedObject& Defeated, float Span, float& Low, float& High)
		{
			const FCharacterCombat* Row = FindCharacterCombat(Defeated.ObjectType, Defeated.Variant);
			switch (Row != nullptr ? Row->GrowthTable() : -1)
			{
			case 5: Low = Span / 90.0f; High = Span / 30.0f; return true;
			case 6: Low = Span / 60.0f; High = Span / 20.0f; return true;
			case 7: Low = Span / 120.0f; High = Span / 40.0f; return true;
			case 8:
				Low = Span * 0.25f;
				High = Span * 0.5f;
				if (Defeated.ObjectType == SmallerSharesType && Defeated.Variant == 2)
				{
					Low = Span * 0.0625f;
					High = Span * 0.125f;
				}
				else if (Defeated.ObjectType == SmallerSharesType && Defeated.Variant == 1)
				{
					Low = Span * 0.125f;
					High = Span * 0.25f;
				}
				return true;
			case 9: Low = Span; High = Span + Span; return true;
			default: return false;
			}
		}
	}

	void FRefinedPlayer::GainExperience(uint32 Amount)
	{
		if (HitPoints == 0)
		{
			return;
		}
		float Gained = static_cast<float>(Amount);
		if (Amount != 0)
		{
			if (const FAttachedEffect* Blessing = HasEffect(EffectKind::Experience) ? FindEffect(EffectKind::Experience)
				: nullptr)
			{
				Gained = Gained * (Blessing->Values[0] * 0.01f + 1.0f);
			}
			if (const FSkillRecord* Record = AbilityRecord(ExperienceSkill(Character)))
			{
				Gained = Gained * (static_cast<float>(Record->Values[0]) * 0.01f + 1.0f);
			}
			Gained = Gained * TimesOf(Settings().Options.Port.Rewards.Of(EReward::Experience));
		}
		const uint32 Total = static_cast<uint32>(static_cast<int32>(static_cast<int64>(Gained + 0.5f)))
			+ static_cast<uint32>(Experience);
		// Each level the total reaches, one after another.
		while (StatusLevel != LastLevel && static_cast<uint32>(ExperienceToReach(StatusLevel + 1)) <= Total)
		{
			SetLevel(StatusLevel + 1);
			Heal(static_cast<int32>(static_cast<float>(MostHitPoints()) * Parameters.Float(Parameter::LevelUpHeal)),
				false);
			SkillPoints += LevelGain(StatusLevel + 1);
		}
		Experience = static_cast<int32>(Total);
	}

	void FRefinedPlayer::ScoreDefeat(const FRefinedObject& Defeated)
	{
		if (Objects == nullptr || Objects->InLesson() || Settings().Round == UnscoredRound)
		{
			return;
		}
		const float Span = static_cast<float>(static_cast<uint32>(ExperienceToReach(StatusLevel + 1)
			- ExperienceToReach(StatusLevel)));
		float Low = Span / 150.0f, High = Span / 50.0f;
		if (Settings().bRoundFlag1 || !Objects->BattleDelayed || !ClassShares(Defeated, Span, Low, High))
		{
			Low = Span / 150.0f;
			High = Span / 50.0f;
		}
		// Between the least and the most by a twentieth of the levels between them (twice that below her).
		float Weight = static_cast<float>(Defeated.Level() - StatusLevel) / 20.0f;
		if (Defeated.Level() < StatusLevel)
		{
			Weight = Weight + Weight;
		}
		const float Score = std::max(1.0f, std::min(High, Low + (High - Low) * Weight));
		GainExperience(static_cast<uint32>(static_cast<int64>(Score)));
	}

	int32 FRefinedPlayer::EatFruit()
	{
		const float Span = static_cast<float>(static_cast<uint32>(ExperienceToReach(StatusLevel + 1)
			- ExperienceToReach(StatusLevel)));
		const int32 Gained = static_cast<int32>(static_cast<int64>(Span * 0.01f));
		const int32 Healed = static_cast<int32>(static_cast<int64>(static_cast<float>(MostHitPoints()) * 0.05f));
		GainExperience(static_cast<uint32>(Gained == 0 ? 1 : Gained));
		return Healed == 0 ? 1 : Healed;
	}
}

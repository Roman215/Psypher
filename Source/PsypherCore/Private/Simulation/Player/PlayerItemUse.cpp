#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Data/ItemUseData.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/ItemShots.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The most hit points her meals may add. */
		constexpr int32 MostEaten = 9999;
		/** The frames she is out of play after her store of sparks takes a strike. */
		constexpr int32 ShieldedFrames = 180;
	}

	void FRefinedPlayer::RaiseMostHitPoints(int32 Added)
	{
		Added = HitPointsEaten.Of(Added, Settings().Options.Port.Rewards.Of(EReward::MostHitPoints));
		EatenHitPoints = std::min(Added + EatenHitPoints, MostEaten);
	}

	int32 FRefinedPlayer::EatMeal(const ItemUseData::FMeal& Meal)
	{
		GainExperience(static_cast<uint32>(static_cast<int64>(static_cast<float>(Meal.Experience))));
		RaiseMostHitPoints(Meal.MostHitPoints);
		int32 Healed = Meal.Heal;
		if (Inventory.HasBonus(EquipmentBonus::FoodHeal))
		{
			const float Value = static_cast<float>(Healed);
			Healed = static_cast<int32>(Value + Value * EquipmentBonus(EquipmentBonus::FoodHeal) * 0.01f);
		}
		return Healed;
	}

	void FRefinedPlayer::KeepHeal(int32 Healed)
	{
		if (!Inventory.HasBonus(EquipmentBonus::Overheal))
		{
			return;
		}
		// What her most hit points cannot hold is kept, up to her most.
		const int32 Most = MostHitPoints();
		int32 Over = Healed;
		if (HitPoints < Most)
		{
			const int32 Total = HitPoints + Healed;
			if (Total <= Most)
			{
				return;
			}
			Over = Total - Most;
		}
		KeptHeal = std::clamp(KeptHeal + Over, 0, Most);
	}

	int32 FRefinedPlayer::TakeDamageFirst(int32 Damage)
	{
		const int32 Left = std::max(0, Damage - KeptHeal);
		KeptHeal = std::clamp(KeptHeal - Damage, 0, MostHitPoints());
		return Left;
	}

	void FRefinedPlayer::Shielded()
	{
		InvincibleFrames = ShieldedFrames;
	}

	void FRefinedPlayer::AddPhozonPoints(float Points)
	{
		SetPhozonPoints(Points + PhozonPoints);
	}

	void FRefinedPlayer::ShotEnded(FRefinedShot& Shot, bool bLanded)
	{
		LeaveCurse(Shot, bLanded);
	}
}

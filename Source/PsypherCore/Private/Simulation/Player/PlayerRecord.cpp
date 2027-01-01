#include "Simulation/Player/PlayerRecord.h"

#include "Simulation/Combat/PlasmaCircle.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The effects a record keeps: every kind there is. */
		constexpr int32 EffectKinds = 0x42;
		/** Bad states a retry lets her off, even those she came with. */
		constexpr int32 LetOff[] = {StatusNumber::Stun, StatusNumber::Freeze, StatusNumber::Curse};
		/** Frames she is out of play after a retry. */
		constexpr int32 ShelteredFrames = 150;

		float Whole(float Value)
		{
			return static_cast<float>(static_cast<int32>(Value));
		}

		/** The circle of a potion of hers, none by any other effect. */
		FPlasmaCircle* PotionCircle(FAttachedEffect& Effect)
		{
			const bool bPotion = Effect.Kind() == EffectKind::SparkCircle || Effect.Kind() == EffectKind::SparkStore;
			return bPotion ? static_cast<FPlasmaCircle*>(&Effect) : nullptr;
		}
	}

	FPlayerRecord FRefinedPlayer::Record() const
	{
		FPlayerRecord Had;
		Had.Level = Level();
		Had.Experience = Experience;
		Had.SkillPoints = SkillPoints;
		Had.HitPoints = HitPoints;
		Had.KeptHeal = KeptHeal;
		Had.EatenHitPoints = EatenHitPoints;
		Had.PhozonPoints = static_cast<int32>(PhozonPoints);
		Had.Stock = Stock;
		Had.Inventory = Inventory;
		Had.Progress = Progress;
		Had.ItemBoxes = ItemBoxes;
		Had.PowerUps = PowerUps();
		Had.PowerUps.First = Whole(Had.PowerUps.First);
		Had.PowerUps.Second = Whole(Had.PowerUps.Second);
		for (int32 Kind = 0; Kind < EffectKinds; ++Kind)
		{
			if (FAttachedEffect* Effect = FindEffect(Kind))
			{
				const FPlasmaCircle* Circle = PotionCircle(*Effect);
				Had.Effects.push_back({Kind, Effect->Time(), Effect->TimeMade, Effect->Values, Effect->Grade,
					Circle != nullptr ? Circle->SparksLeft() : 0});
			}
		}
		return Had;
	}

	void FRefinedPlayer::GiveWay()
	{
		for (const int32 Kind : {EffectKind::PlasmaCircle, EffectKind::SparkCircle, EffectKind::SparkStore})
		{
			if (FAttachedEffect* Effect = FindEffect(Kind))
			{
				static_cast<FPlasmaCircle*>(Effect)->LetSparksGo();
			}
		}
		EndTask();
	}

	void FRefinedPlayer::TakeBack(const FPlayerRecord& Had, bool bFelled)
	{
		// What she has been taught since stays with her.
		const auto Taught = Progress.TutorialsDone;
		const auto Hinted = Progress.HintsTold;
		const uint8 Reminders = Progress.GuardReminders;
		Progress = Had.Progress;
		Progress.TutorialsDone = Taught;
		Progress.HintsTold = Hinted;
		Progress.GuardReminders = Reminders;
		if (Objects != nullptr)
		{
			Objects->Hints.Clear();
		}
		ItemBoxes = Had.ItemBoxes;
		Inventory = Had.Inventory;
		CountRevives();

		EatenHitPoints = Had.EatenHitPoints;
		SetLevel(Had.Level);
		Experience = Had.Experience;
		SkillPoints = Had.SkillPoints;
		HitPoints = std::clamp(Had.HitPoints, 0, MostHitPoints());
		KeptHeal = std::clamp(Had.KeptHeal, 0, MostHitPoints());
		SetPhozonPoints(static_cast<float>(Had.PhozonPoints));
		Stock = std::min(Had.Stock, StockLimit);
		SetPowerUps(Had.PowerUps);

		for (int32 Kind = 0; Kind < EffectKinds; ++Kind)
		{
			const auto Found = std::ranges::find(Had.Effects, Kind, &FPlayerRecord::FEffect::Kind);
			if (Found == Had.Effects.end())
			{
				if (FAttachedEffect* Since = FindEffect(Kind))
				{
					Since->End();
				}
				continue;
			}
			// Made as if new, then set as it stood.
			FAttachedEffect& Effect = MakeEffect(Kind, static_cast<int32>(Found->Time),
				{Whole(Found->Values[0]), Whole(Found->Values[1]), Whole(Found->Values[2])});
			Effect.SetTime(Found->Time);
			Effect.TimeMade = Found->TimeMade;
			Effect.Values = Found->Values;
			Effect.Grade = Found->Grade;
			if (FPlasmaCircle* Circle = PotionCircle(Effect))
			{
				// Those that stand are among the ones she had.
				if (Objects != nullptr && Objects->Settings.RetrySparks == ERetrySparks::AsTheyWere)
				{
					Circle->LetSparksGo();
				}
				Circle->SetSparksLeft(Found->Sparks);
			}
		}
		for (const int32 Status : LetOff)
		{
			if (FAttachedEffect* Effect = FindEffect(StatusNumber::EffectOf(Status)))
			{
				Effect->End();
			}
		}
		// Nor does she eat on.
		if (Objects != nullptr)
		{
			Objects->Screens.Food.Clear();
		}
		EndFoodInTurn();
		Gauge.Power = std::max(0.0f, Gauge.MaxPower);
		RefreshSkills();
		// Unhurt a while only after her death.
		Shelter(bFelled ? ShelteredFrames : 0);
	}
}

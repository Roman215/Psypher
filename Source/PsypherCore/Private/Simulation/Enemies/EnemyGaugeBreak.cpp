#include "Simulation/Enemies/RefinedEnemy.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <vector>

namespace Psypher
{
	namespace
	{
		namespace Parameter
		{
			/** The frames between the items and phozons a boss gauge's breaks give. */
			constexpr std::size_t PopInterval = 0x9E0;
		}

		/** An item a gauge's break may give: its weight among the others and its grade. */
		struct FPopItem
		{
			int32 Item;
			float Weight;
			int32 Grade;
		};

		/** The items weighted by her state: the healing one (more when she is under half her hit points), four others; the
		 * phozon one while she holds under half her most; two more; the cure for poison while she is poisoned. */
		constexpr int32 Healing = 0x17E, PhozonItem = 0x188, PoisonCure = 0x177;
		constexpr int32 Weighted[] = {Healing, 0x179, 0x178, 0x18A, 0x18C};
		constexpr int32 Plain[] = {0x17C, 0x18D};

		/** The pop list by the player's state, each of the grade of half the stage's level. */
		std::vector<FPopItem> PopItems(const FRefinedPlayer& Player, int32 StageLevel)
		{
			const int32 Grade = StageLevel / 2;
			std::vector<FPopItem> Items;
			// Half as likely what she holds already; the healing item far likelier when she is badly hurt.
			const auto Add = [&](int32 Item, int32 Weight)
			{
				if (0 < Player.Inventory.CountItem(Item))
				{
					Weight = Weight / 2;
				}
				else if (Item == Healing && Player.HitPointShare() < 0.5f)
				{
					Weight = Weight + 100;
				}
				Items.push_back({Item, Weight < 1 ? 1.0f : static_cast<float>(Weight), Grade});
			};
			for (const int32 Item : Weighted)
			{
				Add(Item, 50);
			}
			if (Player.PhozonPoints < Player.MostOfPhozonPoints() * 0.5f)
			{
				Add(PhozonItem, 5);
			}
			for (const int32 Item : Plain)
			{
				Items.push_back({Item, 5.0f, Grade});
			}
			if (Player.HasEffect(EffectKind::Poison) && Player.Inventory.CountItem(PoisonCure) == 0)
			{
				Items.push_back({PoisonCure, 10.0f, Grade});
			}
			return Items;
		}
	}

	void FRefinedEnemy::GaugeBroken()
	{
		// On a stage flown through it lets nothing go.
		if (PopWait == 0 && (Objects == nullptr || !Objects->Flown()))
		{
			PopWait = static_cast<int32>(Parameters.Float(Parameter::PopInterval));
			const int32 Count = PhozonCount();
			ReleasePhozons(1.0f, Count, Count, nullptr, true);
			FRefinedObject* Found = Objects != nullptr ? Objects->Player() : nullptr;
			if (const FRefinedPlayer* Player = Found != nullptr ? Found->AsPlayer() : nullptr)
			{
				// One item, by a draw over the weights' total.
				const std::vector<FPopItem> Items = PopItems(*Player, Settings().StageLevel);
				float Total = 0.0f;
				for (const FPopItem& Pop : Items)
				{
					Total = Total + Pop.Weight;
				}
				float Draw = Combat::RandomBetween(Random, 0.0f, Total);
				for (const FPopItem& Pop : Items)
				{
					if (Draw <= Pop.Weight)
					{
						IssueDrops({{Pop.Item, Pop.Grade, 1}}, true);
						break;
					}
					Draw = Draw - Pop.Weight;
				}
			}
		}
		FRefinedObject::GaugeBroken();
	}

	void FRefinedEnemy::AfterHit(FHitRecord&)
	{
		if (FBossGauge* Gauge = Objects != nullptr ? Objects->Gauges().StandingFor(*this) : nullptr)
		{
			Gauge->SinceStruck = 0;
		}
	}
}

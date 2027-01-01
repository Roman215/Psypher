#include "Simulation/Objects/RefinedObject.h"

#include "Games/RefinedSpriteResource.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Text/GameTables.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The angles items fly out at, by their row: the first, third and every other spawn take the first table (its
		 * spread wider for rows past five), the others the second. */
		constexpr uint16 EvenAngles[] = {0x3FA4, 0x405B, 0x3F49, 0x40B6, 0x3E93, 0x416C};
		constexpr uint16 OddAngles[] = {0x4000, 0x3FA4, 0x405B, 0x3E93, 0x416C};
		/** The speed the drops' chest is thrown up at. */
		constexpr float BagThrow = -10.0f;
	}

	void FRefinedObject::PrepareDropRelease()
	{
		// Drops are rolled and released only while the stage plays.
		if (Objects == nullptr || !Objects->Playing)
		{
			return;
		}
		// The stage's player raises the rate by her blessing and her accessories.
		const auto* Player = static_cast<const FRefinedPlayer*>(Objects->Player());
		const float Rate = Player != nullptr ? Player->DropRate() : 1.0f;
		Body.Drops.PrepareRelease(Random, Rate, 1.0f, Settings().bSecondGame, Parameters, Settings().SecondGameItems,
			Player != nullptr ? Player->Progress.Acquired : FEncounterAcquisitions{}, Settings().GuaranteedDrops,
			Settings().Balance.DropBonuses, Settings().Options.Port.Rewards.Of(EReward::Drops));
		ReleasePreparedDrops();
	}

	void FRefinedObject::ReleasePreparedDrops()
	{
		// A character of the stage's own entries (and a round's boss) scatters what it holds; any other's drops come in a
		// small chest thrown up from where it fell.
		const FActorSpawnProperties* Row = RefinedActorSpawnProperties(ObjectType, Variant);
		if ((Row != nullptr && Row->UsesStageEntry) || Body.Drops.RoundClearBoss)
		{
			IssueDrops(true);
			return;
		}
		if (Body.Drops.Items.empty() || Objects == nullptr)
		{
			return;
		}
		FRewardChest* Bag = Objects->MakeChest(FRewardChest::DropBag, Body.Motion.Position, {0.0f, BagThrow});
		if (Bag == nullptr)
		{
			return;
		}
		// It holds the same, neither rolled nor upgraded again, and keeps the arrangement's treasure flag (raised as it
		// opens).
		Bag->Body.Drops.Items = Body.Drops.Items;
		Bag->Body.Drops.SaveFlag = Body.Drops.SaveFlag;
		Bag->SetTreasureSource(Arrangement);
		Bag->Body.Drops.SkipTableRoll = true;
		Bag->Body.Drops.SkipUpgrade = true;
	}

	void FRefinedObject::IssueDrops(const std::vector<FActorDropItem>& Given, bool bLaunch)
	{
		if (Objects == nullptr)
		{
			return;
		}
		FRefinedObject* Receiver = Objects->Player();
		const std::vector<FActorDropItem> Rows = Given;
		const auto Wave = GameQuarterSine();
		int32 Spawned = 0;
		for (std::size_t Row = 0; Row < Rows.size(); ++Row)
		{
			const FActorDropItem& Drop = Rows[Row];
			const int32 Kind = ItemKind(Drop.Item);
			// The grade is the row's low byte, below 0 none and above 8 held to 8.
			const int8 Grade = static_cast<int8>(std::clamp<int32>(static_cast<int8>(Drop.Grade), 0, 8));
			if (Receiver != nullptr)
			{
				static_cast<FRefinedPlayer*>(Receiver)->Progress.FindEquipment(Drop.Item);
			}
			for (int32 Unit = 0; Unit < Drop.Count; ++Unit)
			{
				// A reward taken at once goes straight to the player (recipes and texts to the world in a lesson); every
				// other unit flies out of the body's centre.
				const bool bWorldRecipe = (Kind & ~1) == 10 && Objects->InLesson();
				if (!bWorldRecipe && IsDirectStageReward(Drop.Item))
				{
					if (Receiver != nullptr)
					{
						Receiver->ReceiveItem(Drop.Item, Grade, Body.Motion.Position);
					}
					continue;
				}
				std::array<float, 2> Speed{};
				if (bLaunch)
				{
					const float Band = static_cast<float>(static_cast<int32>(Row) / 5);
					const bool bOdd = (Spawned & 1) != 0;
					const uint16 Angle = bOdd ? OddAngles[Row % std::size(OddAngles)] : EvenAngles[Row % std::size(EvenAngles)];
					const float Across = Simulation::TableSine(Wave, static_cast<uint16>(Angle + 0x4000));
					Speed[0] = bOdd ? Across * 15.0f : Across * (Band + 15.0f);
					Speed[1] = -(Simulation::TableSine(Wave, Angle) * (Band + 40.0f));
				}
				Objects->MakeWorldItem(Drop.Item, Grade, DamageCentre(), Speed);
				++Spawned;
			}
		}
	}
}

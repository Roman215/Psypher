#include "Simulation/Objects/RefinedObjects.h"

#include "Simulation/Items/Restaurant.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Props/Mandragora.h"

#include <algorithm>
#include <map>

namespace Psypher
{
	namespace
	{
		/** The kind of the mandragoras, which the factory makes as characters of their own. */
		constexpr int32 MandragoraKind = 14;
		constexpr int32 CoinKind = 7;

		/** An item of the stage's, none of those an enemy or a player has in hand: the mandragoras too. */
		bool LiesAbout(const FRefinedObject& Object)
		{
			return (Object.ObjectType == FWorldItem::Type || Object.ObjectType == FMandragora::Type) && !Object.Ended()
				&& Object.Action() != ObjectAction::Vanishing;
		}
	}

	int32 FRefinedObjects::LyingItems() const
	{
		return static_cast<int32>(std::ranges::count_if(List, [](const FRefinedObject* Object) { return LiesAbout(*Object); }));
	}

	void FRefinedObjects::ThinLyingItems(const FRefinedObject& Added)
	{
		if (!LiesAbout(Added) || LyingItems() < MostLyingItems)
		{
			return;
		}
		// The oldest coin goes, or with no coin about the oldest item; on a lesson's own stage, the oldest the lesson
		// does not keep, or of a number more than two lie of, and none if there is no such.
		FRefinedObject* Oldest = nullptr;
		std::map<int32, int32> Lying;
		for (FRefinedObject* Object : List)
		{
			if (!LiesAbout(*Object))
			{
				continue;
			}
			const FWorldItem& Item = *static_cast<const FWorldItem*>(Object);
			if (Item.Kind() == CoinKind)
			{
				Oldest = Object;
				break;
			}
			Oldest = Oldest == nullptr ? Object : Oldest;
			++Lying[Item.Item()];
		}
		if (Oldest != nullptr && Lessons.OnOwnRound() && static_cast<const FWorldItem*>(Oldest)->Kind() != CoinKind)
		{
			const auto Spare = std::ranges::find_if(List, [&](const FRefinedObject* Object)
			{
				const int32 Item = static_cast<const FWorldItem*>(Object)->Item();
				return LiesAbout(*Object) && (!Lessons.KeepsLying(Item) || 2 < Lying[Item]);
			});
			Oldest = Spare != List.end() ? *Spare : nullptr;
		}
		if (Oldest != nullptr && Oldest->bAppeared)
		{
			Oldest->Vanish();
		}
		else if (Oldest != nullptr)
		{
			Oldest->EndTask();
		}
	}

	FWorldItem* FRefinedObjects::MakeWorldItem(int32 Item, int8 Grade, std::array<float, 2> Place,
		std::array<float, 2> Speed)
	{
		if (Items == nullptr)
		{
			return nullptr;
		}
		std::unique_ptr<FWorldItem> Fresh;
		if (ItemKind(Item) == MandragoraKind)
		{
			Fresh = std::make_unique<FMandragora>(*Items, Registry, Generator, FMandragora::VariantOf(Item), false);
		}
		else
		{
			Fresh = std::make_unique<FWorldItem>(*Items, Registry, Generator, Item, Grade);
		}
		FWorldItem& Kept = *Fresh;
		Adopt(std::move(Fresh));
		Kept.Enter(Place, Speed);
		return &Kept;
	}

	FWorldItem* FRefinedObjects::MakeHeldItem(int32 Item)
	{
		const FSpriteAnimationSet* Sheet = Restaurant::IsServed(Item) ? Dishes
			: Restaurant::IsServedInCafe(Item) ? CafeDishes : Items;
		if (Sheet == nullptr)
		{
			return nullptr;
		}
		auto Fresh = std::make_unique<FWorldItem>(*Sheet, Registry, Generator, Item, int8{0}, true);
		FWorldItem& Kept = *Fresh;
		Adopt(std::move(Fresh));
		Kept.Enter({0.0f, 0.0f}, {0.0f, 0.0f});
		return &Kept;
	}

	FWorldItem* FRefinedObjects::LeaveItem(const FWorldItem& Fallen)
	{
		FWorldItem* Left = MakeWorldItem(Fallen.Item(), Fallen.Grade(), Fallen.Body.Motion.Position, {0.0f, 0.0f});
		if (Left != nullptr)
		{
			Left->FaceWay(Fallen.Facing());
			Left->TimesUsed = Fallen.TimesUsed;
			Left->bUsed = Fallen.bUsed;
			Left->bBreaksOnBounce = Fallen.bBreaksOnBounce;
		}
		return Left;
	}

	FRewardChest* FRefinedObjects::MakeChest(int32 Variant, std::array<float, 2> Place, std::array<float, 2> Speed)
	{
		if (Items == nullptr)
		{
			return nullptr;
		}
		auto Fresh = std::make_unique<FRewardChest>(*Items, Registry, Generator, Variant);
		FRewardChest& Kept = *Fresh;
		Adopt(std::move(Fresh));
		Kept.Enter(Place, Speed);
		return &Kept;
	}

	FRefinedObject* FRefinedObjects::Player() const
	{
		for (FRefinedObject* Object : List)
		{
			if (Object->IsPlayer() && !Object->Ended())
			{
				return Object;
			}
		}
		return nullptr;
	}
}

#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Effects/ItemGetEffect.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Npcs/RestaurantCook.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Props/Mandragora.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** How near an item must be for her to take it. */
		constexpr std::size_t ItemReach = 0xC9;
		/** How near a mandragora notices her. */
		constexpr std::size_t MandragoraNotice = 0xCA;
		/** The frames since her last pickup, set as she takes one. */
		constexpr int32 PickupFrames = 20;
		/** An item she has no room for ranks this much farther. */
		constexpr float NoRoom = 1000.0f;
		/** Contacts that keep an item from her: four of the contact word's bits. */
		constexpr uint32 Withheld = 0xF000u;
		/** Her action keeps her from taking items. */
		constexpr uint32 TakesNoItems = 1u << 6;

		/** The world item an object is, when nothing withholds it. */
		FWorldItem* ItemInView(FRefinedObject& Object)
		{
			return Object.IsWorldItem() && !Object.Ended() && (Object.Body.Motion.ContactFlags & Withheld) == 0
				? static_cast<FWorldItem*>(&Object) : nullptr;
		}
	}

	float FRefinedPlayer::ItemDistance(const FRefinedObject& Item) const
	{
		const float X = Body.Motion.Position[0], Y = Body.Motion.Position[1];
		const float Dx = X - NearerX(X, Item.Body.Motion.Position[0]), Dy = Y - Item.Body.Motion.Position[1];
		return std::sqrt(Dx * Dx + Dy * Dy);
	}

	float FRefinedPlayer::PickupReach() const
	{
		const float Reach = Parameters.Float(ItemReach);
		return HasEffect(EffectKind::Small) ? Reach * ShrunkScale : Reach;
	}

	void FRefinedPlayer::PollItems()
	{
		ReachedItem = nullptr;
		ReachedCoin = nullptr;
		bItemInReach = false;
		if (Objects == nullptr)
		{
			return;
		}
		const float Reach = PickupReach(), Notice = Parameters.Float(MandragoraNotice);
		float Nearest = 100000.0f, NearestCoin = 100000.0f, NearestMandragora = 100000.0f;
		for (FRefinedObject* Object : Objects->Objects())
		{
			FWorldItem* Item = ItemInView(*Object);
			if (Item == nullptr || (!Item->IsMandragora() && !Item->MayBeTaken()))
			{
				continue;
			}
			const float Distance = ItemDistance(*Item);
			if (Item->IsMandragora())
			{
				// Each nearer than the last notices her; only one at rest counts as an item.
				if (Distance < Notice && Distance < NearestMandragora)
				{
					static_cast<FMandragora*>(Item)->PlayerNear(*this);
					NearestMandragora = Distance;
				}
				if (Item->Action() != ObjectAction::Idle)
				{
					continue;
				}
			}
			if (Distance < Reach)
			{
				// Within her reach the nearest she has room for; one she has none for only when there is no other.
				const float Rank = Inventory.HasRoomFor(Item->Item(), Progress, Item->Grade()) ? Distance : Distance + NoRoom;
				bItemInReach = true;
				if (Rank < Nearest)
				{
					ReachedItem = Object;
				}
				Nearest = std::min(Rank, Nearest);
			}
			if (Distance < NearestCoin && Distance < Reach && Item->Kind() == 7)
			{
				NearestCoin = Distance;
				ReachedCoin = Object;
			}
		}
		if (bItemInReach)
		{
			return;
		}
		// With none in reach, the nearest anywhere.
		for (FRefinedObject* Object : Objects->Objects())
		{
			if (const FWorldItem* Item = ItemInView(*Object); Item != nullptr && Item->MayBeTaken())
			{
				const float Distance = ItemDistance(*Item);
				if (Distance < Nearest)
				{
					Nearest = Distance;
					ReachedItem = Object;
				}
			}
		}
	}

	bool FRefinedPlayer::CollectItem(FRefinedObject* Object)
	{
		if (((ActionFlags | ActionHistory) & TakesNoItems) != 0 || Object == nullptr || !Object->IsWorldItem()
			|| (Objects != nullptr && Objects->Lessons.NoPickUp()))
		{
			return false;
		}
		auto& Item = static_cast<FWorldItem&>(*Object);
		if (Item.Ended() || !Item.MayBeTaken() || PickupReach() < ItemDistance(Item))
		{
			return false;
		}
		if (!ReceiveItem(Item.Item(), Item.Grade(), Item.Body.Motion.Position))
		{
			return false;
		}
		Item.Taken();
		PickupTimer = PickupFrames;
		// A coin rings where it lay; anything else sounds of her taking it.
		constexpr int32 TakenSound = 100857;
		if (Item.Kind() == FWorldItem::CoinKind)
		{
			Item.PlaySound(FWorldItem::CoinSound);
		}
		else
		{
			PlaySound(TakenSound);
		}
		return true;
	}

	bool FRefinedPlayer::ReceiveItem(int32 Item, int8 Grade, std::array<float, 2> Place)
	{
		FInventoryItem Taken;
		Taken.Item = Item;
		Taken.Grade = Grade;
		FPickupContext Context;
		Context.Position = Place;
		FPickupFeedback Feedback;
		if (Objects != nullptr)
		{
			Context.Round = Settings().Round;
			Context.Shooting = Objects->Flown();
			Context.Expanded = Settings().bSecondGame;
			Context.Rewards = Settings().Options.Port.Rewards;
			// The item's icon rises from where it was taken and homes on her.
			Feedback.ShowPickup = [this](bool bMoney, const FInventoryItem& Shown, std::optional<std::array<float, 2>> At)
			{
				MakeItemGetEffect(*Objects, bMoney, Shown.Item, Shown.Grade, At.value_or(Body.Motion.Position));
			};
			Feedback.HoldsUp = [this] { TakeRewardToHoldUp(); };
			Feedback.FoundText = [this](int32 Texts) { Objects->Trophies.FindText(Texts); };
			Feedback.ShowMessage = [this](int32 Message, int32 Refused)
			{
				constexpr int32 NoticeFrames = 60;
				FMessageDialog& Notice = Objects->Screens.Message;
				Notice.Dismiss();
				Notice.ShowFor(Message, NoticeFrames, Refused);
				Notice.LetStagePlay();
			};
			// Once Gwendolyn's story is under way, what she gets tells how much her bag holds; equipment, how it is worn.
			Feedback.NotifyPlayer = [this](const FInventoryItem& Got)
			{
				Objects->Lessons.TookItem(Got);
				constexpr int32 EquipmentKind = 4;
				if (0 < Settings().GwendolynChapter)
				{
					Objects->Tips.Ask(*Objects, Tip::BagSize);
				}
				if (ItemKind(Got.Item) == EquipmentKind)
				{
					Objects->Tips.Ask(*Objects, Tip::Equipment);
				}
			};
		}
		return Inventory.Receive(Taken, Progress, Context, Parameters, Feedback);
	}

	void FRefinedPlayer::Forget(const FRefinedObject& Gone)
	{
		FRefinedObject::Forget(Gone);
		std::erase(StageTargets, &Gone);
		if (ReachedBody == &Gone)
		{
			ReachedBody = nullptr;
		}
		if (Cook == &Gone)
		{
			Cook = nullptr;
		}
		if (ReachedItem == &Gone)
		{
			ReachedItem = nullptr;
		}
		if (ReachedCoin == &Gone)
		{
			ReachedCoin = nullptr;
		}
		if (InHand == &Gone)
		{
			InHand = nullptr;
		}
		if (Objects != nullptr)
		{
			std::ranges::replace_if(Objects->Screens.Seeds.InHands,
				[&Gone](const FWorldItem* Seed) { return Seed == &Gone; }, nullptr);
		}
	}
}

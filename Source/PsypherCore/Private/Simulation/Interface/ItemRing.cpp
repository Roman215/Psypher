#include "Simulation/Interface/ItemView.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The first loose place of her bag, and the fixed places of the mandragoras and of the seeds. */
		constexpr int32 FirstLoose = 34, FirstMandragora = 5, LastMandragora = 9, FirstSeed = 10, LastSeed = 16;
		/** The fixed places of the keys: a chest's, then each door's. */
		constexpr int32 FirstKey = 17, LastKey = 32;
		/** A ring's items at most, and once a material, an accessory or a potion has been met in her bag. */
		constexpr std::size_t RingItems = 10, RingItemsAfter = 8;
		/** The kinds of item the rings are sorted by. */
		constexpr int32 FoodKind = 1, MoreFoodKind = 2, MaterialKind = 3, AccessoryKind = 4, PotionKind = 6;
		/** The frames it fades in or out over, a turn takes and a change of category takes. */
		constexpr uint32 FadeFrames = 10;
		float SpreadAt(uint32 Age) { return static_cast<float>(Age) * 100.0f / static_cast<float>(FadeFrames); }
		/** The frames it waits for her pose's mark before opening anyway. */
		constexpr uint32 MarkWait = 300;
		/** Her pose's event that lets the ring open. */
		constexpr uint32 OpenEvent = 0;
		/** Its level-1 steps while it runs: still, turning back, turning on, changing category. */
		constexpr uint16 Still = 0, TurningBack = 1, TurningOn = 2, Changing = 3;

		int32 CategoryOf(int32 Item, std::size_t& Capacity)
		{
			switch (ItemKind(Item))
			{
			case FoodKind:
				return ItemRingKind::Food;
			case MaterialKind:
				Capacity = RingItemsAfter;
				return ItemRingKind::Material;
			case AccessoryKind:
				Capacity = RingItemsAfter;
				return ItemRingKind::Accessory;
			case PotionKind:
				Capacity = RingItemsAfter;
				return ItemRingKind::Potion;
			default:
				return ItemRingKind::Other;
			}
		}
	}

	const FItemRingCategory* FItemRing::Shown() const
	{
		if (Rings.empty())
		{
			return nullptr;
		}
		const int32 Last = static_cast<int32>(Rings.size()) - 1;
		return &Rings[static_cast<std::size_t>(Category < 0 ? 0 : std::min(Category, Last))];
	}

	FPlayerInventory& FItemView::Shown(FRefinedPlayer& Player) const { return Player.Inventory; }

	int32 FItemRing::FrontPlace() const
	{
		const FItemRingCategory* Ring = Shown();
		if (Ring == nullptr || Ring->Places.empty())
		{
			return -1;
		}
		const int32 Last = static_cast<int32>(Ring->Places.size()) - 1;
		const int32 Index = Last <= Place ? Last : Place;
		return 0 <= Index ? Ring->Places[static_cast<std::size_t>(Index)] : -1;
	}

	void FItemRing::Add(int32 Kind, int32 BagPlace, std::size_t Capacity)
	{
		const auto Found = std::ranges::find_if(Rings, [Kind, Capacity](const FItemRingCategory& Ring)
		{
			return Ring.Kind == Kind && Ring.Places.size() < Capacity;
		});
		if (Found != Rings.end())
		{
			Found->Places.push_back(BagPlace);
			return;
		}
		Rings.push_back({Kind, {BagPlace}});
	}

	void FItemRing::AddFixed(int32 Kind, int32 First, int32 Last)
	{
		FItemRingCategory Ring{Kind, {}};
		for (int32 BagPlace = First; BagPlace <= Last; ++BagPlace)
		{
			Ring.Places.push_back(BagPlace);
		}
		Rings.push_back(std::move(Ring));
	}

	void FItemRing::Rebuild(const FPlayerInventory& Bag)
	{
		Rings.clear();
		const int32 Count = static_cast<int32>(Bag.Items().size());
		switch (Listing)
		{
		case EMenuMode::Seeds:
			AddFixed(ItemRingKind::Seed, FirstSeed, LastSeed);
			break;
		case EMenuMode::Food:
			for (int32 BagPlace = FirstLoose; BagPlace < Count; ++BagPlace)
			{
				const int32 Kind = ItemKind(Bag.Items()[static_cast<std::size_t>(BagPlace)].Item);
				if (Kind == FoodKind || Kind == MoreFoodKind)
				{
					Add(Kind == FoodKind ? ItemRingKind::Food : ItemRingKind::Other, BagPlace, RingItems);
				}
			}
			AddFixed(ItemRingKind::Mandragora, FirstMandragora, LastMandragora);
			break;
		case EMenuMode::Keys:
		{
			// One ring, though she hold none.
			FItemRingCategory Ring;
			for (int32 BagPlace = FirstKey; BagPlace <= LastKey; ++BagPlace)
			{
				const FInventoryItem* Record = Bag.RecordAt(BagPlace);
				if (Record != nullptr && FPlayerInventory::Present(*Record)
					&& (Record->Item == ItemNumber::ChestKey || std::ranges::find(RoundKeys, Record->Item) != RoundKeys.end()))
				{
					Ring.Places.push_back(BagPlace);
				}
			}
			bNoKeys = Ring.Places.empty();
			Rings.push_back(std::move(Ring));
			break;
		}
		default:
		{
			// A ring holds ten until her bag's order reaches a material, an accessory or a potion, then eight: the size
			// is never set back for the items after it.
			std::size_t Capacity = RingItems;
			for (int32 BagPlace = FirstLoose; BagPlace < Count; ++BagPlace)
			{
				const int32 Kind = CategoryOf(Bag.Items()[static_cast<std::size_t>(BagPlace)].Item, Capacity);
				Add(Kind, BagPlace, Capacity);
			}
			AddFixed(ItemRingKind::Mandragora, FirstMandragora, LastMandragora);
			AddFixed(ItemRingKind::Seed, FirstSeed, LastSeed);
			break;
		}
		}
		std::ranges::stable_sort(Rings, {}, &FItemRingCategory::Kind);
	}

	void FItemRing::Refresh(const FPlayerInventory& Bag)
	{
		const FItemRingCategory* Ring = Shown();
		const int32 Last = Ring != nullptr ? static_cast<int32>(Ring->Places.size()) - 1 : 9;
		if (Last < Place)
		{
			Place = Last;
		}
		if (Place == -1)
		{
			Place = 0;
		}
		if (static_cast<int32>(Rings.size()) <= Category)
		{
			Category = static_cast<int32>(Rings.size()) - 1;
		}
		if (WantedKind != -1)
		{
			const auto Found = std::ranges::find(Rings, WantedKind, &FItemRingCategory::Kind);
			Category = Found != Rings.end() ? static_cast<int32>(Found - Rings.begin()) : 0;
			WantedKind = -1;
		}
		Ring = Shown();
		if (Ring == nullptr)
		{
			return;
		}
		// A stack she has none of is not left at the front: the next takes its place, each in its turn.
		for (int32 Index = 0; Index < static_cast<int32>(Ring->Places.size()); ++Index)
		{
			const FInventoryItem* Record = Bag.RecordAt(Ring->Places[static_cast<std::size_t>(Index)]);
			if (Record != nullptr && FPlayerInventory::Stacks(*Record) && Record->Count == 0 && Index == Place)
			{
				Place = Place < Last ? Place + 1 : 0;
			}
		}
	}

	void FItemRing::Reset(const FRefinedPlayer& Player)
	{
		Rebuild(Player.Inventory);
		Refresh(Player.Inventory);
	}

	void FItemRing::Narrow(const FRefinedPlayer& Player, EMenuMode Mode)
	{
		const FItemRingCategory* Ring = Shown();
		if (Mode == EMenuMode::Food && Ring != nullptr && Ring->Kind == ItemRingKind::Other)
		{
			// Among the other things, the one at the front is turned to again: the rings before it may go.
			ShowPlace(Player, FrontPlace());
			return;
		}
		if (Mode == EMenuMode::Selling)
		{
			// What is gone may have moved the rings: one of the same kind is turned to.
			WantedKind = Ring != nullptr ? Ring->Kind : -1;
		}
		if (Mode != EMenuMode::Mixing)
		{
			Reset(Player);
		}
	}

	void FItemRing::ResetTo(const FRefinedPlayer& Player, int32 Kind)
	{
		WantedKind = Kind;
		Reset(Player);
	}

	void FItemRing::TurnTo(int32 Kind)
	{
		const auto Found = std::ranges::find(Rings, Kind, &FItemRingCategory::Kind);
		if (Found != Rings.end())
		{
			PendingCategory = static_cast<int32>(Found - Rings.begin());
			bChangeAsked = true;
		}
	}

	bool FItemRing::ShowPlace(const FRefinedPlayer& Player, int32 BagPlace)
	{
		Rebuild(Player.Inventory);
		for (std::size_t Ring = 0; Ring < Rings.size(); ++Ring)
		{
			const std::vector<int32>& Places = Rings[Ring].Places;
			const auto Found = std::ranges::find(Places, BagPlace);
			if (Found != Places.end())
			{
				PendingCategory = static_cast<int32>(Ring);
				PendingPlace = static_cast<int32>(Found - Places.begin());
				bChangeAsked = true;
				return true;
			}
		}
		return false;
	}

	void FItemRing::TakePending(const FPlayerInventory& Bag)
	{
		if (PendingCategory == -1)
		{
			return;
		}
		Category = PendingCategory;
		if (PendingPlace != -1)
		{
			Place = PendingPlace;
		}
		PendingCategory = -1;
		Rebuild(Bag);
		Refresh(Bag);
	}

	void FItemRing::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.Steps()[1] == 0)
		{
			// It waits for her pose's mark, or opens anyway after a while.
			if (Sequence.OnEntry(1, true))
			{
				Frame.PlaySound(MenuSound::Decided);
			}
			if (Frame.Player.PoseReached(OpenEvent) || MarkWait < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			return;
		}
		if (Sequence.Steps()[1] != 1)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			Frame.PlaySound(MenuSound::RingChanges);
			PendingCategory = Category;
			Spread = Turns = 0.0f;
			return;
		}
		if (Sequence.OnEntry(2, true))
		{
			// Its rings are made the frame after it begins to fade in.
			TakePending(Frame.Player.Inventory);
			return;
		}
		if (FadeFrames <= Sequence.Ages()[2])
		{
			Sequence.SetStep(0, ScreenStep::Running);
			return;
		}
		Spread = SpreadAt(Sequence.Ages()[2]);
	}

	void FItemRing::WhileRunning(FScreenFrame& Frame)
	{
		FItemMenu& Menu = *Owner;
		const int32 Count = static_cast<int32>(Rings.size());
		if (Menu.bInputsFree)
		{
			// The category before or after, round the ends.
			if (Frame.Repeated(ELogicalInput::MenuBack))
			{
				bChangeAsked = true;
				PendingCategory = (Category == 0 ? Count : Category) - 1;
				Menu.bReady = false;
			}
			else if (Frame.Repeated(ELogicalInput::MenuNext))
			{
				bChangeAsked = true;
				PendingCategory = Category < Count - 1 ? Category + 1 : 0;
				Menu.bReady = false;
			}
		}
		switch (Sequence.Steps()[1])
		{
		case Still:
			Sequence.OnEntry(1, true);
			if (bChangeAsked)
			{
				Menu.bReady = false;
				bChangeAsked = false;
				Frame.PlaySound(MenuSound::RingChanges);
				Sequence.SetStep(1, Changing);
				Sequence.StopRepeating = true;
				break;
			}
			if (Menu.bInputsFree)
			{
				Turn(Frame);
			}
			break;
		case TurningBack:
		case TurningOn:
			if (Sequence.OnEntry(1, true))
			{
				Frame.PlaySound(MenuSound::RingTurns);
			}
			ShowTurn(Sequence.Steps()[1] == TurningOn ? 1.0f : -1.0f, Sequence.Ages()[1]);
			if (FadeFrames <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Still);
				Sequence.StopRepeating = true;
			}
			break;
		case Changing:
			if (Sequence.OnEntry(1, true))
			{
				Spread = 0.0f;
			}
			if (Sequence.OnEntry(2, true))
			{
				TakePending(Frame.Player.Inventory);
				break;
			}
			if (Sequence.Ages()[2] < FadeFrames)
			{
				Spread = SpreadAt(Sequence.Ages()[2]);
				break;
			}
			Menu.bReady = true;
			Sequence.SetStep(1, Still);
			break;
		default:
			break;
		}
	}

	void FItemRing::ShowTurn(float Way, uint32 Age)
	{
		const FItemRingCategory* Ring = Shown();
		const std::size_t Count = Ring != nullptr ? Ring->Places.size() : 10;
		const float Part = (0 < Count ? 360.0f / static_cast<float>(Count) : 360.0f) * Way;
		Turns = Age < FadeFrames ? Part + Part * static_cast<float>(Age) / -static_cast<float>(FadeFrames) : 0.0f;
	}

	void FItemRing::Turn(FScreenFrame& Frame)
	{
		// The way she faces turns the ring on; the other way, back. Up held turns it back, down on.
		const bool bFacesLeft = Frame.Player.Facing() <= 0.0f;
		const bool bAhead = Frame.Repeated(bFacesLeft ? ELogicalInput::MenuLeft : ELogicalInput::MenuRight);
		const bool bBehind = Frame.Repeated(bFacesLeft ? ELogicalInput::MenuRight : ELogicalInput::MenuLeft);
		const bool bUp = Frame.Held(ELogicalInput::MenuUp), bDown = Frame.Held(ELogicalInput::MenuDown);
		const FItemRingCategory* Ring = Shown();
		if (bAhead || bDown)
		{
			const int32 Last = Ring != nullptr ? static_cast<int32>(Ring->Places.size()) - 1 : 9;
			Place = Place != Last ? Place + 1 : 0;
			Sequence.SetStep(1, TurningOn);
		}
		else if (bBehind || bUp)
		{
			const int32 Items = Ring != nullptr ? static_cast<int32>(Ring->Places.size()) : 10;
			Place = (Place != 0 ? Place : Items) - 1;
			Sequence.SetStep(1, TurningBack);
		}
	}

	void FItemRing::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			bChangeAsked = false;
			return;
		}
		Spread = 100.0f - SpreadAt(Sequence.Ages()[1]);
		if (FadeFrames <= Sequence.Ages()[1])
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}
}

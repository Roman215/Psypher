#include "Simulation/PlayerInventory.h"

#include "Formats/RefinedParameters.h"
#include "Foundation/SaveArchive.h"
#include "Simulation/Data/InventoryData.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The first accessory's item. */
		constexpr int32 FirstEquipment = 250;

		const InventoryData::FRange& Definition(int32 Item)
		{
			return *std::ranges::lower_bound(InventoryData::Ranges,Item,{},&InventoryData::FRange::Last);
		}

		int32 StackLimit(const FInventoryItem& Item)
		{
			return Item.StackLimitOverride == -1 ? Definition(Item.Item).StackLimit : Item.StackLimitOverride;
		}

		int32 SortKey(const FInventoryItem& Item)
		{
			return Item.Item*1000000 + Item.Grade*10000 + Item.SortDetail;
		}

		constexpr int32 PotionKind = 6;

		/** It is spent as it is used, so that several of it may lie together: fruits and meals, meats, the material, the
		 * potions, and the bones, cores and stems. */
		bool MayLieTogether(const FInventoryItem& Item)
		{
			constexpr int32 FruitKind = 1, MeatKind = 2, MaterialKind = 3, RemainsKind = 15;
			if (Item.Item <= 0 || 0 < StackLimit(Item) || Item.StackLimitOverride != -1)
			{
				return false;
			}
			const int32 Kind = Definition(Item.Item).Kind;
			return Kind == FruitKind || Kind == MeatKind || Kind == MaterialKind || Kind == PotionKind || Kind == RemainsKind;
		}

		/** One is worth the other in every way; how often it was used tells only of a potion. */
		bool AreAlike(const FInventoryItem& One, const FInventoryItem& Other)
		{
			return One.Item == Other.Item && One.Grade == Other.Grade && One.SortDetail == Other.SortDetail
				&& (One.Uses == Other.Uses || Definition(One.Item).Kind != PotionKind);
		}

		/** So many in a record that holds none aside: one alone has no count. */
		void HoldTogether(FInventoryItem& Item, int32 Count)
		{
			Item.Count = Item.WorkingCount = 1 < Count ? Count : 0;
			Item.Flags &= static_cast<uint8>(~1u);
		}

		/** The first of the items that are texts. */
		constexpr int32 FirstText = 643;

		void CollectText(int32 Item, FInventoryProgress& Progress, const FPickupFeedback& Feedback)
		{
			Progress.RecordText(Item);
			if (Feedback.FoundText)
			{
				Feedback.FoundText(Progress.TextsFound());
			}
		}
	}

	void FInventoryProgress::FindEquipment(int32 Item)
	{
		if (const auto Found = static_cast<std::size_t>(Item - FirstEquipment); Found < EquipmentFound.size())
		{
			EquipmentFound.set(Found);
		}
	}

	bool FInventoryProgress::HasFoundEquipment(int32 Item) const
	{
		const auto Found = static_cast<std::size_t>(Item - FirstEquipment);
		return Found < EquipmentFound.size() && EquipmentFound.test(Found);
	}

	std::optional<int32> FInventoryProgress::TextPlace(int32 Item)
	{
		const auto Text = static_cast<std::size_t>(Item - FirstText);
		return Text < std::size(InventoryData::TextSlots) ? std::optional<int32>(InventoryData::TextSlots[Text]) : std::nullopt;
	}

	void FInventoryProgress::RecordText(int32 Item)
	{
		if (const std::optional<int32> Place = TextPlace(Item))
		{
			const auto Slot = static_cast<std::size_t>(*Place);
			++TextCopies[Slot];
			TextFound[Slot] = 1;
		}
	}

	int32 FInventoryProgress::TextsFound() const
	{
		return static_cast<int32>(std::ranges::count_if(TextFound, [](uint8 Found) { return Found != 0; }));
	}

	bool FInventoryProgress::HasFurtherPages(int32 Item) const
	{
		const std::optional<int32> Place = TextPlace(Item);
		if (!Place)
		{
			return false;
		}
		// Two runs of them are single pages, whole with the first found.
		const auto Slot = static_cast<std::size_t>(*Place);
		const bool bSinglePage = (6 <= Slot && Slot < 32) || (102 <= Slot && Slot < 162);
		return !bSinglePage && 1 < TextCopies[Slot];
	}

	void FInventoryProgress::LosePages()
	{
		constexpr int32 FirstKept = 730, SecondKept = 748;
		for (std::size_t Slot = 0; Slot < TextFound.size(); ++Slot)
		{
			if ((6 <= Slot && Slot < 32) || 102 <= Slot || Slot == InventoryData::TextSlots[FirstKept - FirstText]
				|| Slot == InventoryData::TextSlots[SecondKept - FirstText])
			{
				continue;
			}
			TextFound[Slot] = TextCopies[Slot] = 0;
		}
	}

	int32 FInventoryProgress::NextPendingSkill(int32 Player) const
	{
		if (Player < 0 || Player >= 5) { return -1; }
		const int32 First = Player*22;
		for (int32 Slot = First; Slot < First+22; ++Slot)
		{
			if (!Acquired.Indexed[Slot] && Pending[Slot]) { return Slot; }
		}
		return -1;
	}

	void FInventoryProgress::IncreaseSkillLevel(int32 Slot)
	{
		if (Slot < 0 || static_cast<std::size_t>(Slot) >= Acquired.Indexed.size()) { return; }
		Acquired.Indexed[Slot] = static_cast<uint8>(std::min<int32>(Acquired.Indexed[Slot]+1,InventoryData::SkillLimits[Slot]));
		Pending[Slot] = 0;
	}

	void FInventoryProgress::KeepChestKeys(int32 Round, const FPlayerInventory& Bag)
	{
		if (Round >= 1 && Round <= 8)
		{
			SmallKeys[static_cast<std::size_t>(Round - 1)] = static_cast<uint8>(Bag.CountItem(632));
		}
	}

	FPlayerInventory::FPlayerInventory()
	{
		Records.reserve(98);
		for (const auto Item : InventoryData::FixedItems) { Records.push_back({Item}); }
		for (std::size_t I = 5; I <= 16; ++I) { Records[I].Flags = 1; }
	}

	int32 FPlayerInventory::Capacity(const FInventoryProgress& Progress)
	{
		int32 Total = 66;
		for (std::size_t I = 0; I < std::size(InventoryData::BagExpansions); ++I)
		{
			if (Progress.Acquired.PlayerFlags & (1u << I)) { Total += InventoryData::BagExpansions[I]; }
		}
		return Total;
	}

	int32 FPlayerInventory::Growth(int32 Item)
	{
		constexpr int32 FirstBag = 371;
		const auto Bag = static_cast<std::size_t>(Item - FirstBag);
		return Bag < std::size(InventoryData::BagExpansions) ? InventoryData::BagExpansions[Bag] : 0;
	}

	uint32 FPlayerInventory::CountItem(int32 Item) const
	{
		uint32 Count = 0;
		for (const auto& Entry : Records)
		{
			if (Entry.Item != Item) { continue; }
			if (StackLimit(Entry) > 0) { return static_cast<uint32>(Entry.Count); }
			Count += static_cast<uint32>(Pieces(Entry));
		}
		return Count;
	}

	void FPlayerInventory::SetCount(int32 Item, int32 Count)
	{
		const auto Found = std::find_if(Records.begin(), Records.end(),
			[Item](const FInventoryItem& Entry) { return Entry.Item == Item; });
		if (Found != Records.end())
		{
			Found->Count = std::min(std::max(Count, 0), LimitOf(*Found));
		}
	}

	uint16 FPlayerInventory::FreeSerial() const
	{
		std::bitset<256> Used;
		for (const auto& Entry : Records) { if (Entry.Serial < Used.size()) { Used.set(Entry.Serial); } }
		for (uint16 I = 1; I < Used.size(); ++I)
		{
			if (!Used.test(I)) { return I; }
		}
		return 0;
	}

	FInventoryItem* FPlayerInventory::RoomBeside(const FInventoryItem& Item)
	{
		if (MostTogether < 2 || !MayLieTogether(Item))
		{
			return nullptr;
		}
		const auto Found = std::find_if(Records.begin()+std::size(InventoryData::FixedItems),Records.end(),
			[&](const FInventoryItem& Entry) { return Entry.Item == Item.Item && AreAlike(Entry,Item) && Pieces(Entry) < MostTogether; });
		return Found != Records.end() ? &*Found : nullptr;
	}

	const FInventoryItem* FPlayerInventory::RoomBeside(const FInventoryItem& Item) const
	{
		return const_cast<FPlayerInventory*>(this)->RoomBeside(Item);
	}

	void FPlayerInventory::PourTogether()
	{
		const FInventoryItem* Hers = ChosenItem();
		uint16 InHand = Hers != nullptr ? Hers->Serial : uint16{0};
		for (std::size_t At = std::size(InventoryData::FixedItems); At < Records.size(); ++At)
		{
			for (std::size_t Next = At + 1; Next < Records.size() && SortKey(Records[Next]) == SortKey(Records[At]);)
			{
				FInventoryItem& Into = Records[At];
				FInventoryItem& From = Records[Next];
				const int32 Poured = std::min(MostTogether - Pieces(Into), Pieces(From));
				if (Poured <= 0 || !MayLieTogether(Into) || !AreAlike(Into, From))
				{
					++Next;
					continue;
				}
				HoldTogether(Into, Pieces(Into) + Poured);
				if (Poured < Pieces(From))
				{
					HoldTogether(From, Pieces(From) - Poured);
					++Next;
					continue;
				}
				if (From.Serial == InHand)
				{
					InHand = Into.Serial;
				}
				Records.erase(Records.begin() + static_cast<std::ptrdiff_t>(Next));
			}
		}
		if (InHand != 0)
		{
			Chosen = static_cast<int32>(std::ranges::find(Records, InHand, &FInventoryItem::Serial) - Records.begin());
		}
	}

	void FPlayerInventory::InsertLoose(FInventoryItem& Item, bool bNumbered)
	{
		if (FInventoryItem* Beside = RoomBeside(Item))
		{
			HoldTogether(*Beside, Pieces(*Beside) + 1);
			Item.Serial = Beside->Serial;
			return;
		}
		if (LiesTogether(Item))
		{
			HoldTogether(Item, 1);
		}
		Item.Serial = bNumbered ? FreeSerial() : uint16{0};
		// The first record emptied among the loose ones takes it, or a new one after them all.
		const auto Emptied = std::find_if(Records.begin()+std::size(InventoryData::FixedItems),Records.end(),
			[](const FInventoryItem& Entry) { return Entry.Item == 0; });
		if (Emptied != Records.end()) { *Emptied = Item; }
		else { Records.push_back(Item); }
	}

	bool FPlayerInventory::MayStore(const FInventoryItem& Item, int32 Most) const
	{
		if (!Stacks(Item))
		{
			return static_cast<int32>(Records.size()) < Most || RoomBeside(Item) != nullptr;
		}
		const auto Stack = std::ranges::find(Records, Item.Item, &FInventoryItem::Item);
		return Stack != Records.end() && Stack->Count < LimitOf(*Stack);
	}

	void FPlayerInventory::TakeWorkingCounts()
	{
		for (FInventoryItem& Entry : Records)
		{
			Entry.WorkingCount = Entry.Count;
		}
	}

	bool FPlayerInventory::Store(FInventoryItem Item, bool bNumbered)
	{
		if (StackLimit(Item) <= 0)
		{
			InsertLoose(Item, bNumbered);
			return true;
		}
		const auto Stack = std::ranges::find(Records,Item.Item,&FInventoryItem::Item);
		if (Stack == Records.end() || Stack->Count >= LimitOf(*Stack)) { return false; }
		++Stack->Count;
		Stack->WorkingCount = Stack->Count;
		Stack->Flags &= static_cast<uint8>(~1u);
		return true;
	}

	void FPlayerInventory::Refresh()
	{
		const FInventoryItem* Hers = 1 < MostTogether ? ChosenItem() : nullptr;
		const uint16 InHand = Hers != nullptr ? Hers->Serial : uint16{0};
		// The records emptied where they were go first.
		std::erase_if(Records, [](const FInventoryItem& Entry) { return Entry.Item == 0; });
		for (auto& Entry : Records)
		{
			Entry.WorkingCount = Entry.Count;
			Entry.Flags &= static_cast<uint8>(~1u);
		}
		const auto First = Records.begin()+std::size(InventoryData::FixedItems);
		for (auto It = First; It != Records.end(); ++It)
		{
			if (It != First && SortKey(*It) < SortKey(*(It-1)))
			{
				const auto Where = std::upper_bound(First,It,SortKey(*It),
					[](int32 Key, const FInventoryItem& Other) { return Key < SortKey(Other); });
				std::rotate(Where,It,It+1);
			}
		}
		if (1 < MostTogether)
		{
			// The records are no more those of the original, whose chosen one is left where it was.
			if (InHand != 0)
			{
				Chosen = static_cast<int32>(std::ranges::find(Records, InHand, &FInventoryItem::Serial) - Records.begin());
			}
			PourTogether();
		}
	}

	FInventoryItem* FPlayerInventory::ChosenItem()
	{
		return 0 <= Chosen && static_cast<std::size_t>(Chosen) < Records.size()
			? &Records[static_cast<std::size_t>(Chosen)] : nullptr;
	}

	FInventoryItem* FPlayerInventory::PartChosen()
	{
		FInventoryItem* Record = ChosenItem();
		if (Record == nullptr || !LiesTogether(*Record))
		{
			return Record;
		}
		FInventoryItem One = *Record;
		HoldTogether(One, 1);
		One.Serial = FreeSerial();
		HoldTogether(*Record, Pieces(*Record) - 1);
		Records.push_back(One);
		Chosen = static_cast<int32>(Records.size()) - 1;
		return &Records.back();
	}

	void FPlayerInventory::TakeOneChosen()
	{
		FInventoryItem* Record = ChosenItem();
		if (Record == nullptr)
		{
			return;
		}
		TakeOneAt(Chosen);
	}

	void FPlayerInventory::TakeOne(FInventoryItem& Item)
	{
		if (Stacks(Item))
		{
			// There may be more than the stack would take now: the player's option had room for them.
			Item.WorkingCount = Item.Count - 1;
			Item.Flags &= static_cast<uint8>(~1u);
			Item.Count = std::max(Item.Count - 1, 0);
			return;
		}
		if (1 < Item.Count)
		{
			HoldTogether(Item, Item.Count - 1);
			return;
		}
		Item = FInventoryItem{};
	}

	void FPlayerInventory::TakeOneAt(int32 Place)
	{
		FInventoryItem* Record = RecordAt(Place);
		if (Record == nullptr)
		{
			return;
		}
		const bool bStays = Stacks(*Record) || LiesTogether(*Record);
		TakeOne(*Record);
		if (!bStays)
		{
			Records.erase(Records.begin() + Place);
		}
	}

	FInventoryItem* FPlayerInventory::RecordAt(int32 Place)
	{
		return 0 <= Place && static_cast<std::size_t>(Place) < Records.size()
			? &Records[static_cast<std::size_t>(Place)] : nullptr;
	}

	const FInventoryItem* FPlayerInventory::RecordAt(int32 Place) const
	{
		return 0 <= Place && static_cast<std::size_t>(Place) < Records.size()
			? &Records[static_cast<std::size_t>(Place)] : nullptr;
	}

	namespace
	{
		/** The last item with a definition. */
		constexpr int32 LastDefined = 0x34D;
		constexpr int32 AccessoryKind = 4, KeyKind = 8;

		/** A record's stack limit as the menu's checks read it: none known for an item past the definitions. */
		std::optional<int32> MenuStackLimit(const FInventoryItem& Item)
		{
			if (Item.StackLimitOverride != -1)
			{
				return Item.StackLimitOverride;
			}
			if (Item.Item < 0 || LastDefined < Item.Item)
			{
				return std::nullopt;
			}
			return Definition(Item.Item).StackLimit;
		}
	}

	bool FPlayerInventory::Stacks(const FInventoryItem& Item)
	{
		return 0 < StackLimit(Item);
	}

	int32 FPlayerInventory::Pieces(const FInventoryItem& Item) { return Stacks(Item) ? Item.Count : std::max(Item.Count, 1); }

	int32 FPlayerInventory::LimitOf(const FInventoryItem& Item) const
	{
		return Stacks(Item) ? std::max({StackLimit(Item), StacksHold, MostTogether}) : MostTogether;
	}

	bool FPlayerInventory::Present(const FInventoryItem& Item)
	{
		const std::optional<int32> Limit = MenuStackLimit(Item);
		if (!Limit)
		{
			return true;
		}
		return 0 < *Limit ? Item.Count != 0 : Item.Item != 0;
	}

	bool FPlayerInventory::IsWorn(const FInventoryItem& Item) const
	{
		if (Item.Item < 1 || LastDefined < Item.Item || Definition(Item.Item).Kind != AccessoryKind || Item.Serial == 0)
		{
			return false;
		}
		return std::ranges::find(Worn, Item.Serial) != Worn.end();
	}

	bool FPlayerInventory::MayDiscard(const FInventoryItem& Item) const
	{
		if (1 <= Item.Item && Item.Item <= LastDefined && Definition(Item.Item).Kind == KeyKind)
		{
			return false;
		}
		return Present(Item) && !IsWorn(Item);
	}

	void FPlayerInventory::PutInOrder()
	{
		Refresh();
	}

	bool FPlayerInventory::HasRoomFor(int32 Item, const FInventoryProgress& Progress, int8 Grade) const
	{
		if (Item <= 0 || Item > InventoryData::Ranges[std::size(InventoryData::Ranges)-1].Last) { return false; }
		const auto& Def = Definition(Item);
		const auto Stack = std::ranges::find(Records,Item,&FInventoryItem::Item);
		const bool Stackable = Def.StackLimit > 0;
		const bool FullStack = Stackable && Def.Kind != 7 && (Stack == Records.end() || Stack->Count >= LimitOf(*Stack));
		const bool Exempt = Def.Kind == 5 || (Def.Kind >= 8 && Def.Kind <= 13) || RoomBeside({Item, Grade}) != nullptr;
		return !(FullStack || (!Stackable && !Exempt && Records.size() >= static_cast<std::size_t>(Capacity(Progress))));
	}

	bool FPlayerInventory::Receive(FInventoryItem Item, FInventoryProgress& Progress, const FPickupContext& Context,
		const FRefinedParameters& Parameters, const FPickupFeedback& Feedback)
	{
		if (Item.Item <= 0 || Item.Item > InventoryData::Ranges[std::size(InventoryData::Ranges)-1].Last) { return false; }
		const auto& Def = Definition(Item.Item);
		const auto Stack = std::ranges::find(Records,Item.Item,&FInventoryItem::Item);
		const bool Stackable = StackLimit(Item) > 0;
		const bool FullStack = Stackable && Def.Kind != 7 && (Stack == Records.end() || Stack->Count >= LimitOf(*Stack));
		const bool Exempt = Def.Kind == 5 || (Def.Kind >= 8 && Def.Kind <= 13) || RoomBeside(Item) != nullptr;
		if (FullStack || (!Stackable && !Exempt && Records.size() >= static_cast<std::size_t>(Capacity(Progress))))
		{
			if (Feedback.ShowMessage) { Feedback.ShowMessage(Stackable ? 744 : 743,Item.Item); }
			return false;
		}

		if (Item.Item == 414 || Item.Item == 416)
		{
			const int32 Value = MoneyTaken.Of(Context.Expanded ? Parameters.Int(Item.Item == 414 ? 6674 : 6675) : (Item.Item == 414 ? 1 : 10),
				Context.Rewards.Of(EReward::Money));
			Gold = std::clamp(static_cast<int32>(static_cast<uint32>(Gold)+static_cast<uint32>(Value)),0,999999);
			if (Feedback.ShowPickup) { Feedback.ShowPickup(true,Item,Context.Position); }
			return true;
		}
		if (Item.Item == 615)
		{
			if (Context.Round >= 1 && Context.Round <= 8 && !Progress.HasAreaMap(Context.Round))
			{
				Progress.AreaMaps.set(Context.Round-1);
				if (Feedback.RefreshMap) { Feedback.RefreshMap(); }
			}
		}
		else if (Def.Kind == 5) { Progress.Acquired.PlayerFlags |= static_cast<uint8>(1u << (Item.Item-371)); }
		else if (Def.Kind == 9)
		{
			const int32 Slot = EncounterAcquisitionSlot(Item.Item);
			if (Slot >= 0) { Progress.Pending[Slot] = 1; }
			// The two skill banks are adjacent. An unmapped prism writes the last acquired level.
			else { Progress.Acquired.Indexed.back() = 1; }
		}
		else if (Def.Kind >= 10 && Def.Kind <= 13)
		{
			CollectText(Item.Item,Progress,Feedback);
			if (Def.Kind == 10 && !Progress.Acquired.Counts[Item.Item-573]) { Progress.Acquired.Counts[Item.Item-573] = 1; }
			if (Def.Kind == 11) { Progress.Acquired.Counts[Item.Item-694] = 1; }
		}
		else if (!Def.StackLimit) { InsertLoose(Item); }
		else
		{
			if (Stack == Records.end()) { return false; }
			if (Store(Item))
			{
				if (Item.Item == 632 && Context.Round >= 1 && Context.Round <= 8)
				{
					Progress.SmallKeys[Context.Round-1] = static_cast<uint8>(Stack->Count);
				}
			}
			else if (Def.Kind != 7) { return false; }
			if (Def.Kind == 7)
			{
				for (int32 Times = HalvesOf(Context.Rewards.Of(EReward::Coins)) / 2; 1 < Times && Store(Item); --Times) {}
			}
		}

		if (!(Def.Kind == 9 && Context.RoundBoss && Context.SceneCleared))
		{
			if (IsDirectStageReward(Item.Item) && Def.Kind >= 8 && Def.Kind <= 11 && !Context.Shooting && Feedback.HoldsUp)
			{
				Feedback.HoldsUp();
			}
			if (Feedback.ShowPickup) { Feedback.ShowPickup(false,Item,Context.Position); }
		}
		Refresh();
		if (Feedback.NotifyPlayer) { Feedback.NotifyPlayer(Item); }
		return true;
	}

	bool FPlayerInventory::TakeRecords(std::vector<FInventoryItem> Kept)
	{
		if (Kept.size() < std::size(InventoryData::FixedItems)
			|| !std::equal(std::begin(InventoryData::FixedItems), std::end(InventoryData::FixedItems), Kept.begin(),
				[](int32 Fixed, const FInventoryItem& Record) { return Record.Item == Fixed; }))
		{
			return false;
		}
		Records = std::move(Kept);
		return true;
	}

	void FPlayerInventory::Exchange(FSaveArchive& Archive)
	{
		constexpr std::size_t MostRecords = 4096;
		Archive.Value(Gold);
		Archive.List(Records, MostRecords, [&](FInventoryItem& Record)
		{
			Archive.Value(Record.Item);
			Archive.Value(Record.Grade);
			Archive.Value(Record.SortDetail);
			Archive.Value(Record.Serial);
			Archive.Value(Record.Count);
			Archive.Value(Record.StackLimitOverride);
			Archive.Value(Record.WorkingCount);
			Archive.Value(Record.Flags);
			Archive.Value(Record.Uses);
		});
		Archive.Value(Worn);
		Archive.Value(Chosen);
		if (Archive.Reads() && !Archive.Failed())
		{
			CountWorn();
		}
	}
}

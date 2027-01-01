#pragma once

#include "Simulation/ArrangementDrops.h"
#include "Simulation/Player/Skills.h"

#include <bitset>
#include <functional>
#include <optional>

namespace Psypher
{
	struct FRefinedParameters;
	class FSaveArchive;

	/** The bonuses an accessory gives, by the game's numbers of their kinds (each read where its rule is). */
	namespace EquipmentBonus
	{
		constexpr int32 PowRecovery = 1, PhozonWorth = 2, DropRate = 3, WalkSpeed = 4;
		/** A bad state wears off faster: burn, freeze, poison, curse. */
		constexpr int32 BurnRecovery = 5, FreezeRecovery = 6, PoisonRecovery = 7, CurseRecovery = 8;
		/** The bad states an attack gives take less hold. */
		constexpr int32 StatusWard = 9;
		/** Items and coins drawn to her. */
		constexpr int32 ItemPull = 10;
		/** A share of the damage she deals comes back to her as hit points. */
		constexpr int32 StrikeHeal = 11;
		constexpr int32 MostHitPoints = 12, Damage = 13, DamageVoid = 14;
		/** She eats faster (no accessory gives it). */
		constexpr int32 EatingSpeed = 15;
		/** Her attack grows as her hit points fall. */
		constexpr int32 AttackWhenHurt = 16;
		/** Risen from a fall, the accessory used up. */
		constexpr int32 Revive = 17;
		/** She weighs more: a stronger fall, no knockback. */
		constexpr int32 Heavy = 18;
		constexpr int32 MostPhozonPoints = 19, FoodHeal = 20;
		/** Her damage grows as her hit points fall. */
		constexpr int32 DamageWhenHurt = 21;
		constexpr int32 Attack = 22, Defence = 23, Luck = 24, Endurance = 25;
		/** Healing past her most hit points is kept. */
		constexpr int32 Overheal = 26;
		/** While she eats: half the damage, and no flinch nor down from a strike. */
		constexpr int32 MealGuard = 27;
		/** Her stock spent a phozon at a time for more damage. */
		constexpr int32 StockDamage = 28;
		/** No bonus (an accessory's second when it has one). */
		constexpr int32 None = 30;
	}

	struct FInventoryItem
	{
		int32 Item = 0;
		int8 Grade = 0;
		int16 SortDetail = 0;
		uint16 Serial = 0;
		/** How many a stack holds: always told for the kinds the game stacks; for the others 0 is one alone, 2 or more those the
		 * player's option has put together. */
		int32 Count = 0, StackLimitOverride = -1;
		int32 WorkingCount = 0;
		uint8 Flags = 0;
		/** The times a potion of it has been drunk. */
		int32 Uses = 0;
	};

	struct FInventoryProgress
	{
		FEncounterAcquisitions Acquired;
		std::array<uint8,190> Pending{};
		/** The abilities her tree showed open to be learned when it last closed. */
		std::array<uint8,190> AbilityMarks{};
		std::array<uint8,163> TextFound{}, TextCopies{};
		/** The shelf's place of the game's artworks, which its story told whole lays there. */
		static constexpr std::size_t Artworks = 162;
		std::bitset<8> AreaMaps;
		std::array<uint8,8> SmallKeys{};
		/** The tutorials done, by the game's numbers. */
		std::bitset<96> TutorialsDone;
		/** The hints told, by the game's numbers; and how often the one against guards has come up since it was. */
		std::bitset<54> HintsTold;
		uint8 GuardReminders = 0;
		/** The travelling cook has greeted each character; he has thanked her for the whole of his recipes. */
		std::bitset<5> CookGreeted;
		bool bCookThanked = false;
		/** How often she has eaten each dish at a table (by its recipe, from the first), counted to four. */
		std::array<uint8, 61> DishesEaten{};
		/** How often a mandragora has struck, to a hundred, and the phozons taken of foes', to three thousand. */
		int32 MandragoraBlows = 0, PhozonsTaken = 0;
		/** The accessories she has come across, by their items from the first; some merchants sell only those. */
		std::bitset<121> EquipmentFound;
		PSYPHERCORE_API void FindEquipment(int32 Item);
		PSYPHERCORE_API bool HasFoundEquipment(int32 Item) const;
		/** The item menu shows her whole bag first, as she last left it, rather than the ring. */
		bool bShowsWholeBag = false;
		/** Each character may look into the others' item boxes too. */
		bool bAllBoxesOpen = false;
		/** The skill menu's shortcuts, each character's. */
		FSkillShortcuts Shortcuts{};
		/** The place the skill menu sorts each skill by; each character's top of its window and row chosen in it. */
		std::array<uint8, 190> SkillOrder{};
		std::array<uint8, 5> SkillMenuTop{}, SkillMenuRow{};
		/** A text of several pages of which more than one has been found. */
		PSYPHERCORE_API bool HasFurtherPages(int32 Item) const;
		/** A text's place on the bookshelf (none: the item is no text); and a page of it found. */
		PSYPHERCORE_API static std::optional<int32> TextPlace(int32 Item);
		PSYPHERCORE_API void RecordText(int32 Item);
		/** How many of the texts have been found. */
		PSYPHERCORE_API int32 TextsFound() const;
		/** The texts' pages found gone, but for the texts of a single page and two that are found but once. */
		PSYPHERCORE_API void LosePages();
		/** How many chest keys of a round's she had when she left it; those in a bag kept for a round (the story's alone). */
		int32 ChestKeysOf(int32 Round) const { return Round >= 1 && Round <= 8 ? SmallKeys[static_cast<std::size_t>(Round - 1)] : 0; }
		PSYPHERCORE_API void KeepChestKeys(int32 Round, const class FPlayerInventory& Bag);
		bool HasAreaMap(int32 Round) const { return Round >= 1 && Round <= 8 && AreaMaps.test(Round-1); }
		PSYPHERCORE_API int32 NextPendingSkill(int32 Player) const;
		/** The skill screen calls this after authorizing a new skill or a paid level increase. */
		PSYPHERCORE_API void IncreaseSkillLevel(int32 Slot);
	};

	struct FPickupContext
	{
		int32 Round = 0;
		bool Shooting = false, RoundBoss = false, SceneCleared = false, Expanded = false;
		std::optional<std::array<float,2>> Position;
		FRewardRates Rewards;
	};

	struct FPickupFeedback
	{
		std::function<void(int32 Message, int32 Item)> ShowMessage;
		std::function<void()> RefreshMap;
		/** A text found: so many of them are. */
		std::function<void(int32 Texts)> FoundText;
		/** Taken to be held up for all to see. */
		std::function<void()> HoldsUp;
		/** Both lists request effect 505, allocation class 2. */
		std::function<void(bool Gold, const FInventoryItem&, std::optional<std::array<float,2>>)> ShowPickup;
		std::function<void(const FInventoryItem&)> NotifyPlayer;
	};

	class PSYPHERCORE_API FPlayerInventory
	{
	public:
		FPlayerInventory();
		std::span<const FInventoryItem> Items() const { return Records; }
		static int32 Capacity(const FInventoryProgress& Progress);
		/** How much more a bigger bag holds. */
		static int32 Growth(int32 Item);
		/** The records an item box holds: its fixed ones, and room for four pages of loose ones. */
		static constexpr int32 BoxCapacity = 162;
		uint32 CountItem(int32 Item) const;
		/** The first record of an item given a count, held to none and to its stack's limit (none: nothing). */
		void SetCount(int32 Item, int32 Count);
		/** There is room for an item: a stack not yet full (money always), or a free place for one that does not stack
		 * (some kinds need none). */
		bool HasRoomFor(int32 Item, const FInventoryProgress& Progress, int8 Grade = 0) const;
		bool Receive(FInventoryItem Item, FInventoryProgress& Progress, const FPickupContext& Context,
			const FRefinedParameters& Parameters, const FPickupFeedback& Feedback = {});

		int32 Gold = 0;
		/** How many of an item that the game does not stack may share a record (1: none, as in the original), and at least how many
		 * those hold that it does: the player's option, not kept with a saved game. */
		int32 MostTogether = 1;
		/** How many the game's own stacks hold here at least, beside what each kind's holds. */
		int32 StacksHold = 1;

		// The accessories she wears (Items/Equipment.cpp).
		/** Her three places for accessories: the serial of the one worn in each, or 0. */
		std::array<uint16, 3> Worn{};
		/** The record of a serial (an item of her bag's), or none. */
		const FInventoryItem* FindSerial(uint16 Serial) const;
		/** An item of hers worn in a place, what her accessories give counted anew; false past the third place or for
		 * an item that is no accessory. Nothing else is taken off for it. */
		bool Wear(const FInventoryItem& Item, int32 Place);
		/** The first place holding an item taken off, what her accessories give counted anew; false when none holds
		 * it or it is no accessory. */
		bool TakeOff(const FInventoryItem& Item);
		/** An item of a serial gone from her bag (and from any place it was worn in, its bonuses left as counted). */
		void Remove(uint16 Serial);
		/** Her worn accessories give a bonus of a kind (EquipmentBonus), as last counted. */
		bool HasBonus(int32 Kind) const { return static_cast<uint32>(Kind) < 32u && (BonusKinds & (1u << Kind)) != 0; }
		/** What the accessories worn now give of a kind; a rate (DropRate) from one, each adding what it is above. */
		float BonusValue(int32 Kind) const;
		/** The resistance her worn accessories add, as last counted. */
		float Resistance() const { return WornResistance; }
		/** Her worn accessories' bonuses that rise her from a fall (Revive), three at most. */
		int32 Revives() const;
		/** The accessory worn in a place, or none. */
		const FInventoryItem* WornIn(int32 Place) const;
		/** What her accessories give counted anew: the resistance and the kinds. */
		void CountWorn();

		// The item chosen for her hands (Player/PlayerItemAction.cpp).
		/** The place in her bag of the item chosen for her hands (the item ring's choice), -1 for none. */
		int32 Chosen = -1;
		/** The chosen item's record, or none (a place past her bag's). */
		FInventoryItem* ChosenItem();
		/** The chosen item's record for one of it to be changed: taken out of those it lies with into a record of its own
		 * after all the others, which is the chosen one from then on. */
		FInventoryItem* PartChosen();
		/** One of the chosen item taken from her bag: a stack's count less one (the record kept, even at none); an item
		 * that does not stack, emptied and taken out. */
		void TakeOneChosen();

		// Her bag as the item menu reads it (Interface/ItemMenu.cpp).
		/** The record at a place of her bag, or none past it. */
		FInventoryItem* RecordAt(int32 Place);
		const FInventoryItem* RecordAt(int32 Place) const;
		/** The item keeps a count in one record. */
		static bool Stacks(const FInventoryItem& Item);
		/** How many there are of it in the record. */
		static int32 Pieces(const FInventoryItem& Item);
		/** The record holds several of an item that the game does not stack. */
		static bool LiesTogether(const FInventoryItem& Item) { return !Stacks(Item) && 1 < Item.Count; }
		/** There is one to take: a stack with a count, any other record with an item. */
		static bool Present(const FInventoryItem& Item);
		/** It is a stack with as many as it holds here, or as many together as may be. */
		bool IsFull(const FInventoryItem& Item) const { return LimitOf(Item) <= Item.Count; }
		/** It may be thrown away: there, no key item, and not worn. */
		bool MayDiscard(const FInventoryItem& Item) const;
		/** An accessory of hers is worn in one of her places. */
		bool IsWorn(const FInventoryItem& Item) const;
		/** The fixed records' working counts taken from their counts, then every record's and the loose ones put in
		 * order, as the item menu does while it opens. */
		void PutInOrder();

		// What the menu's pallets hold of her bag (Items/BagRecords.cpp).
		/** It is laid on a pallet, or mixed into. */
		static bool OnPallet(const FInventoryItem& Item) { return (Item.Flags & 1) != 0; }
		/** One of a record laid on a pallet, as many of it as given there with it: the record is set aside once they are
		 * all it has. */
		static void SetAside(FInventoryItem& Item, int32 Times);
		static void PutBack(FInventoryItem& Item);
		/** Every record taken off whatever pallet it was on. */
		void ClearPallets();
		/** Nothing of those that lie together is set aside any more. */
		void FreeTogether();
		/** A stack with nothing left of it, or nothing left to lay. */
		static bool Exhausted(const FInventoryItem& Item);
		/** It is eaten: a fruit or a meal, the meats, the mandragoras; the egg is not. */
		static bool IsFood(const FInventoryItem& Item);
		/** It may be mixed into, as far as the item goes. */
		static bool MayMix(const FInventoryItem& Item);
		/** The first record of an item (of a grade), or -1. */
		int32 PlaceOf(int32 Item) const;
		int32 PlaceOf(int32 Item, int8 Grade) const;
		/** An item put in her bag as it is, its order left for later: one more of its stack (false when that is full), or
		 * a loose record of its own, whatever room there is (numbered, unless it goes into an item box). */
		bool Store(FInventoryItem Item, bool bNumbered = true);
		/** There is room for one of a record: its stack here is not full, or fewer than so many records are kept. */
		bool MayStore(const FInventoryItem& Item, int32 Most) const;
		/** Every fixed or loose record's working count taken from its count. */
		void TakeWorkingCounts();
		/** One of a record used up: a stack's count less one, any other record emptied where it is. */
		static void TakeOne(FInventoryItem& Item);
		/** One of the record at a place taken from her bag, the record with it unless it stacks. */
		void TakeOneAt(int32 Place);
		/** The first of her three places for accessories with none worn in it, or the place one is worn in; -1 for none. */
		int32 FreePlace() const;
		int32 WornPlace(const FInventoryItem& Item) const;
		/** Records kept elsewhere taken for these, the fixed ones first as they always are (else: false, and nothing is taken). */
		bool TakeRecords(std::vector<FInventoryItem> Kept);
		/** All of it written to a saved game, or read from one, what her accessories give then counted. */
		void Exchange(FSaveArchive& Archive);

	private:
		std::vector<FInventoryItem> Records;
		uint32 BonusKinds = 0;
		float WornResistance = 0.0f;
		FRatedCount MoneyTaken;
		/** How many of a record's item may be in it. */
		int32 LimitOf(const FInventoryItem& Item) const;
		void InsertLoose(FInventoryItem& Item, bool bNumbered = true);
		void Refresh();
		/** The first loose record that has room for one more of an item, or none. */
		FInventoryItem* RoomBeside(const FInventoryItem& Item);
		const FInventoryItem* RoomBeside(const FInventoryItem& Item) const;
		/** Records of the same item poured into one another as far as they go; hers in hand stays the chosen one. */
		void PourTogether();
		uint16 FreeSerial() const;
	};

	/** What an item box holds: more in a stack than a bag. */
	class FBoxInventory final : public FPlayerInventory
	{
	public:
		FBoxInventory() { StacksHold = 99; }
	};
}

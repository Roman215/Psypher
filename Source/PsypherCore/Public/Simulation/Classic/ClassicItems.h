#pragma once

#include "Foundation/Types.h"

#include <array>
#include <cstddef>
#include <optional>

namespace Psypher { class FSaveArchive; }

namespace Psypher::Simulation
{
	/** The kinds of the Classic game's items, as they lie about. */
	namespace ClassicItemKind { constexpr uint8 Bag = 0x67, Coin = 0x68, Bottle = 0x6D, Thing = 0x6F; }

	/** Some of the items, by their numbers. */
	namespace ClassicItem { constexpr uint16 FirstCoin = 0x19, Phial = 0x3C, Map = 0x43; }

	/** How an item is used. */
	enum class EClassicUse : uint8 { PutDown, Eaten, Drunk, Thrown, ThrownStraight, Planted, Poured, Worn, Mixed, Not, Kept, Read, Opened };

	/** An item by its number: the messages that name it and tell of it, what it costs, its number among those of its kind, the
	 * grade it comes with, how it is used, its own number in mixing, and the life's experience in it. */
	struct FClassicItemRecord
	{
		int16 Name, Tells, Worth, Number;
		uint8 Grade, Use, Mixing;
		uint16 Experience;
		uint8 Kind;
	};
	/** A thing by its number: the bites there are in it, how long one is chewed, how it is used, whether nothing is left of it in
	 * the end, the life a bite gives, the item it is, and how it looks (-1: not at all). */
	struct FClassicThingRecord
	{
		uint8 Bites, Chewed, Use;
		bool bEnds;
		int16 Mends;
		uint16 Item;
		int16 Drawing;
	};
	/** What a kind of foe leaves: one of some items, each with its chance in a hundred and its degree. */
	struct FClassicLeavings
	{
		struct FEntry
		{
			float Chance = 0.0f;
			uint16 Item = 0;
			uint8 Degree = 0;
		};
		uint16 Foe;
		std::array<FEntry, 8> Entries;
	};

	/** None of that number: null. */
	PSYPHERCORE_API const FClassicItemRecord* FindClassicItem(int32 Item);
	/** None: null. */
	const FClassicLeavings* FindClassicLeavings(int32 Foe);

	/** An item as it is had: which it is, its number among its kind's, and how much is left of it. */
	struct FClassicCarried
	{
		uint16 Item = 0;
		uint8 Number = 0;
		uint8 Grade = 0;
		/** She wears it (a save keeps that). */
		bool bWorn = false;
		/** It has been off the ground since it last stood there, as what is worn is, or what was held for a bite or a draught:
		 * put down at once, it is not seen to stand at first. No save keeps it. */
		bool bAloft = false;

		/** The things that grow, by their numbers; and the egg, out of which a chick comes where it is planted. */
		static constexpr uint8 FirstSeed = 9, LastSeed = 15, Egg = 0x3C;

		/** One as it comes, whole; what is in a phial is by the degree too (none of that number: nothing). */
		PSYPHERCORE_API static std::optional<FClassicCarried> Of(uint16 Item, int32 Degree = 1);
		/** A thing by its own number. */
		static FClassicCarried OfThing(uint8 Number);
		PSYPHERCORE_API bool IsSeed() const;
		/** How it looks, lying still: every bite leaves less of it (it is eaten up: -1). */
		PSYPHERCORE_API int32 Drawing() const;
		/** What is drawn over that: the tens of a phial's number (none: -1). And the draughts in it, where they are told (else 0). */
		PSYPHERCORE_API int32 Tens() const;
		PSYPHERCORE_API int32 DraughtsTold() const;
		/** How it is used as it is now: what cannot be eaten of a fruit is thrown. */
		PSYPHERCORE_API EClassicUse How() const;
		/** Which mix it is (none, a phial among them: -1); and the drawing a mix is drunk or poured with. */
		PSYPHERCORE_API int32 Mix() const;
		/** A phial; and the number it mixes by: a phial's own, else that of its kind. */
		PSYPHERCORE_API bool IsPhial() const;
		PSYPHERCORE_API int32 MixesBy() const;
		PSYPHERCORE_API int32 DrunkDrawing() const;
		/** Whether more of the same may share a place with it, where that is chosen: what is used up, but nothing worn, read or opened. */
		PSYPHERCORE_API bool LiesTogether() const;

		/** What comes of the bite taken off it last: the steps it is chewed for, the life it gives, and what is learnt by it. */
		struct FBite
		{
			int32 ChewedFor, Life, Learnt;
		};
		PSYPHERCORE_API FBite Bite() const;
		/** Which way it looks as it is bitten by somebody who looks to a side. */
		PSYPHERCORE_API float LooksTo(float Side) const;
		void IsBitten()
		{
			Grade = static_cast<uint8>(Grade - (0 < Grade ? 1 : 0));
			bAloft = true;
		}
		/** That bite is eaten: whether there is still something of it; of some fruits their seed or their core is left. */
		PSYPHERCORE_API bool IsLeft();

		void Exchange(FSaveArchive& Archive);

		friend bool operator==(const FClassicCarried&, const FClassicCarried&) = default;
	};

	/** A place in a bag: what lies on top in it, and so many more under that, all alike and as they came. */
	struct FClassicBagPlace
	{
		std::optional<FClassicCarried> Top;
		FClassicCarried Under;
		uint8 More = 0;

		/** One more of the same, where no more than so many lie together (else false); and as many as go of another place's. */
		bool Joins(const FClassicCarried& What, int32 Most);
		void JoinedBy(FClassicBagPlace& Other, int32 Most);
		/** Back onto those it was taken off (not such a one: false). */
		bool LiesOn(const FClassicCarried& What);
		void Exchange(FSaveArchive& Archive);
	};

	/** A bag: so many places, each for one item, or for some of the same where that is chosen. */
	class FClassicBag
	{
	public:
		static constexpr std::size_t Most = 8;

		FClassicBag() = default;
		/** One of so many places. */
		explicit FClassicBag(std::size_t Places) : Room(Places) {}

		/** None: there is no such bag. */
		std::size_t Places() const { return Room; }
		PSYPHERCORE_API std::size_t Count() const;
		const std::optional<FClassicCarried>& At(std::size_t Place) const { return Held[Place].Top; }
		/** What lies under that (nothing: null), and how many there are in the place in all. */
		const FClassicCarried* Under(std::size_t Place) const { return Held[Place].More != 0 ? &Held[Place].Under : nullptr; }
		int32 HowMany(std::size_t Place) const { return Held[Place].Top ? 1 + Held[Place].More : 0; }
		/** Which of the bags there are it is, by its looks. */
		uint8 Kind() const { return Looks; }
		/** To others of its kind, or into the first free place (none: false). */
		bool Put(const FClassicCarried& What);
		/** Back into the place it was taken from where each thing keeps its place and that is free, else into the first free one
		 * (none: false). */
		PSYPHERCORE_API bool PutBack(const FClassicCarried& What, std::size_t Place, bool bPlacesKept);

		/** The place that is chosen, and what is there (nothing: null); another, so many places on, round and round. */
		std::size_t Chosen() const { return Choice; }
		FClassicCarried* InHand() { return Held[Choice].Top ? &*Held[Choice].Top : nullptr; }
		const FClassicCarried* InHand() const { return Held[Choice].Top ? &*Held[Choice].Top : nullptr; }
		PSYPHERCORE_API void Turn(int32 By);
		/** What is chosen, or at a place, taken out; all after it move up, unless each is to keep its place. */
		std::optional<FClassicCarried> TakeOut(bool bPlacesKept) { return TakeOut(Choice, bPlacesKept); }
		PSYPHERCORE_API std::optional<FClassicCarried> TakeOut(std::size_t Place, bool bPlacesKept);
		/** In order: things, what is in bottles, bags; each by its number, and the whole before what is bitten. */
		PSYPHERCORE_API void Sort();
		/** All in it moves up into the first places. */
		PSYPHERCORE_API void CloseGaps();
		void Exchange(FSaveArchive& Archive);

	private:
		friend class FClassicBags;

		const FClassicCarried* InPlace(std::size_t Place) const { return Held[Place].Top ? &*Held[Place].Top : nullptr; }

		std::size_t Room = 0;
		std::size_t Choice = 0;
		uint8 Looks = 0;
		/** So many of the same share a place. */
		int32 Together = 1;
		std::array<FClassicBagPlace, Most> Held;
	};

	/** A player's bags, of which one is open. */
	class FClassicBags
	{
	public:
		static constexpr std::size_t Most = 6;
		/** The looks of the bag with the most places. */
		static constexpr uint8 LargestLooks = 3;

		const std::array<FClassicBag, Most>& All() const { return Bags; }
		FClassicBag& Bag(std::size_t Which) { return Bags[Which]; }
		std::size_t Opened() const { return Open; }
		FClassicBag& Now() { return Bags[Open]; }
		const FClassicBag& Now() const { return Bags[Open]; }
		/** How many she has; and another opened, so many on, round and round. */
		PSYPHERCORE_API std::size_t Count() const;
		PSYPHERCORE_API void TurnTo(int32 By);
		/** One more (she has them all: false). */
		PSYPHERCORE_API bool Add(std::size_t Places, uint8 Looks = LargestLooks);
		/** So many of the same share a place from now on; what lies there stays. */
		PSYPHERCORE_API void LieTogether(int32 HowMany);
		/** The next that holds anything is opened, round from the open one (none does: it stays). */
		PSYPHERCORE_API void OpenNextHolding();
		/** To others of its kind, into the open one, or the next after it with room (none: false). */
		PSYPHERCORE_API bool Put(const FClassicCarried& What);
		/** What is worn of what they hold (none: null). */
		PSYPHERCORE_API FClassicCarried* Worn();
		/** One of what they hold taken out of its bag, as from the bag itself. */
		PSYPHERCORE_API void TakeOut(const FClassicCarried& Thing, bool bPlacesKept);
		/** Two of them changed about, with all they hold. */
		PSYPHERCORE_API void Swap(std::size_t One, std::size_t Other);
		/** What lies in one place goes to its like in a bag, as much of it as there is room for: whether it all did. */
		PSYPHERCORE_API bool Joins(std::size_t Into, std::size_t From, std::size_t Place);
		/** What lies in two places, of one bag or of two, changed about; nothing in one leaves the other free, and to its like the second goes. */
		PSYPHERCORE_API void SwapPlaces(std::size_t BagOfOne, std::size_t One, std::size_t BagOfOther, std::size_t Other, bool bPlacesKept);
		/** One is no more, with what it holds, and those after it move up: the open one is then the next by its number. */
		PSYPHERCORE_API void Remove(std::size_t Which);
		/** In each all moves up into the first places; and all they hold put in order, from the first place of the first on. */
		PSYPHERCORE_API void CloseGaps();
		PSYPHERCORE_API void SortAll();
		void Exchange(FSaveArchive& Archive);

	private:
		std::array<FClassicBag, Most> Bags;
		std::size_t Open = 0;
		int32 Together = 1;
	};

	/** Her coins, by their five kinds: a bag of five places, a coin of each kind in the place it came to the first time she had
	 * any, where it stays. What she pays a seller is counted out of them until the deal is done. */
	class FClassicPurse
	{
	public:
		static constexpr std::size_t Kinds = 5;
		static constexpr int32 MostOfKind = 999;
		/** The kinds that change is given in: the tens and the ones. */
		static constexpr std::size_t Tens = 3, Ones = 4;

		int32 Count(std::size_t Kind) const { return Coins[Kind]; }
		/** What they are all worth; what one of a kind is. */
		PSYPHERCORE_API int32 Worth() const;
		PSYPHERCORE_API static int32 WorthOf(std::size_t Kind);
		/** One more (she has as many as she can of its kind: false). */
		PSYPHERCORE_API bool Put(std::size_t Kind);
		/** So many of a kind, at most as many as she can have. */
		PSYPHERCORE_API void Set(std::size_t Kind, int32 Count);
		/** Coins worth so much more: the tens of it in tens, the rest in ones. */
		PSYPHERCORE_API void Receive(int32 Worth);
		/** Its places as a bag, as the ring turns them; the kind of what lies in one (none: -1). */
		const FClassicBag& Places() const { return Bag; }
		FClassicBag& Places() { return Bag; }
		PSYPHERCORE_API int32 KindAt(std::size_t Place) const;

		/** So many of a kind paid out, as many as she has of it (false: she had not so many). */
		PSYPHERCORE_API bool Pay(std::size_t Kind, int32 Count);
		/** So many of a kind back, as many as were paid of it; all back; what was paid is spent. */
		PSYPHERCORE_API void TakeBack(std::size_t Kind, int32 Count);
		PSYPHERCORE_API void GiveBack();
		void Settle()
		{
			PaidWorth = 0;
			PaidOfKind = {};
		}
		/** What is paid out, and how many of a kind. */
		int32 Paid() const { return PaidWorth; }
		int32 PaidOf(std::size_t Kind) const { return PaidOfKind[Kind]; }
		void Exchange(FSaveArchive& Archive);

	private:
		std::array<int32, Kinds> Coins{};
		FClassicBag Bag{Kinds};
		int32 PaidWorth = 0;
		std::array<int32, Kinds> PaidOfKind{};
	};
}

#include "Simulation/Classic/ClassicItems.h"

#include "Foundation/SaveArchive.h"
#include "Simulation/Classic/Data/ClassicItemData.h"

#include <algorithm>
#include <iterator>
#include <span>
#include <utility>
#include <vector>

namespace Psypher::Simulation
{
	namespace
	{
		/** The drawings of the bags and of the phials, and the first number of a phial. */
		constexpr int32 FirstBag = 0x230, OfEachBag = 4, FirstPhial = 0x1F3, FirstOfMany = 0x1FD;
		constexpr int32 PhialsFrom = 26, MixedOfTen = 10;
		constexpr int32 CoinInABag = 0x263, OfEachCoin = 3;
		constexpr uint8 FullOfDraughts = 3;

		/** Some things by their numbers: one whose stone is its seed, and how it looks with each bite; one whose first bite gives
		 * more; one that looks the same until it is drunk. */
		constexpr uint8 Napple = 0, Muggle = 1, SeedOfMuggle = 0xB, Tart = 0x10, Milk = 0x36;
		constexpr std::array<int16, 3> MuggleBitten{226, 228, 233};
		/** The things that look the same way, whoever has them: from which number to which. */
		constexpr uint8 NeverTurned[][2] = {{4, 4}, {9, 15}, {28, 51}, {56, 255}};
		constexpr int32 FirstOfTart = 1000, ForEachBite = 2;

		const FClassicThingRecord* ThingOf(const FClassicCarried& What)
		{
			const FClassicItemRecord* Record = FindClassicItem(What.Item);
			return Record != nullptr && Record->Kind == ClassicItemKind::Thing ? &ClassicItemData::Things[What.Number] : nullptr;
		}

		/** Where each kind comes in a bag put in order. */
		int32 Rank(const FClassicItemRecord& Record)
		{
			switch (Record.Kind)
			{
				case ClassicItemKind::Thing: return 0;
				case ClassicItemKind::Bottle: return 1;
				case ClassicItemKind::Bag: return 2;
				default: return -1;
			}
		}

		/** Whether the second of two belongs before the first. */
		bool ComesAfter(const FClassicCarried& One, const FClassicCarried& Other)
		{
			const FClassicItemRecord &Record = *FindClassicItem(One.Item), &Next = *FindClassicItem(Other.Item);
			if (Rank(Record) != Rank(Next)) { return Rank(Next) < Rank(Record); }
			if (Record.Kind == ClassicItemKind::Bag) { return Other.Item < One.Item; }
			if (Record.Kind == ClassicItemKind::Bottle && One.Item != Other.Item) { return Other.Item < One.Item; }
			return One.Number != Other.Number ? Other.Number < One.Number : One.Grade < Other.Grade;
		}

		bool AreAlike(const FClassicCarried& One, const FClassicCarried& Other)
		{
			return One.Item == Other.Item && One.Number == Other.Number && One.Grade == Other.Grade && One.LiesTogether() && Other.LiesTogether();
		}

		/** Places in order: what lies in the later of them goes to its like in the earlier ones. */
		void Gather(std::span<FClassicBagPlace> Places, int32 Together)
		{
			for (std::size_t Into = 0; Into < Places.size(); ++Into)
			{
				for (FClassicBagPlace& Other : Places.subspan(Into + 1)) { Places[Into].JoinedBy(Other, Together); }
			}
		}
	}

	const FClassicItemRecord* FindClassicItem(int32 Item)
	{
		return 0 < Item && Item < static_cast<int32>(std::size(ClassicItemData::Items)) ? &ClassicItemData::Items[Item] : nullptr;
	}

	const FClassicLeavings* FindClassicLeavings(int32 Foe)
	{
		const auto Found = std::ranges::find(ClassicItemData::Left, Foe, &FClassicLeavings::Foe);
		return Found == std::end(ClassicItemData::Left) ? nullptr : Found;
	}

	std::optional<FClassicCarried> FClassicCarried::Of(uint16 Item, int32 Degree)
	{
		const FClassicItemRecord* Record = FindClassicItem(Item);
		if (Record == nullptr) { return {}; }
		FClassicCarried Made{Item, static_cast<uint8>(Record->Number), Record->Grade};
		if (Record->Kind == ClassicItemKind::Thing) { Made.Grade = ClassicItemData::Things[Made.Number].Bites; }
		// The game joins the tens of the degree to the ones of the number bit by bit.
		else if (Item == ClassicItem::Phial) { Made.Number = static_cast<uint8>(((Degree - 1) * MixedOfTen | (Made.Number - PhialsFrom) % MixedOfTen) + PhialsFrom); }
		return Made;
	}

	FClassicCarried FClassicCarried::OfThing(uint8 Number)
	{
		const FClassicThingRecord& Thing = ClassicItemData::Things[Number];
		return {Thing.Item, Number, Thing.Bites};
	}

	bool FClassicCarried::IsSeed() const { return ThingOf(*this) != nullptr && FirstSeed <= Number && Number <= LastSeed; }

	int32 FClassicCarried::Drawing() const
	{
		const FClassicItemRecord* Record = FindClassicItem(Item);
		if (Record == nullptr) { return -1; }
		switch (Record->Kind)
		{
			case ClassicItemKind::Bag: return Number * OfEachBag + FirstBag;
			case ClassicItemKind::Coin: return Number * OfEachCoin + CoinInABag;
			case ClassicItemKind::Bottle:
			{
				if (PhialsFrom <= Number)
				{
					const int32 Mixed = Number - PhialsFrom;
					return Mixed < MixedOfTen ? FirstPhial + Mixed : FirstOfMany + Mixed % MixedOfTen;
				}
				const int32 Full = ClassicItemData::Mixes[Number][0];
				return Record->Use == static_cast<uint8>(EClassicUse::Drunk) && Grade < FullOfDraughts ? Full + FullOfDraughts - Grade : Full;
			}
			default: break;
		}
		const FClassicThingRecord& Thing = ClassicItemData::Things[Number];
		if (Thing.Use == static_cast<uint8>(EClassicUse::Worn) || Number == Milk) { return Thing.Drawing; }
		if (Grade == 0 && Thing.bEnds) { return -1; }
		const int32 Gone = Thing.Bites - Grade;
		return Number == Muggle ? MuggleBitten[static_cast<std::size_t>(Gone)] : Gone * ForEachBite + Thing.Drawing;
	}

	int32 FClassicCarried::Tens() const
	{
		constexpr int32 First = 0x206;
		return Item == ClassicItem::Phial && PhialsFrom + MixedOfTen <= Number ? First + (Number - PhialsFrom) / MixedOfTen : -1;
	}

	int32 FClassicCarried::DraughtsTold() const
	{
		const FClassicItemRecord* Record = FindClassicItem(Item);
		return Record != nullptr && Record->Kind == ClassicItemKind::Bottle && 1 < Grade ? Grade : 0;
	}

	EClassicUse FClassicCarried::How() const
	{
		if (const FClassicThingRecord* Thing = ThingOf(*this))
		{
			const bool bCore = Grade == 0 && !Thing->bEnds && Thing->Mends != 0;
			return bCore ? EClassicUse::Thrown : static_cast<EClassicUse>(Thing->Use);
		}
		const FClassicItemRecord* Record = FindClassicItem(Item);
		return Record == nullptr ? EClassicUse::Not : static_cast<EClassicUse>(Record->Use);
	}

	int32 FClassicCarried::Mix() const
	{
		const FClassicItemRecord* Record = FindClassicItem(Item);
		return Record != nullptr && Record->Kind == ClassicItemKind::Bottle && Number < PhialsFrom ? Number : -1;
	}

	int32 FClassicCarried::DrunkDrawing() const { return 0 <= Mix() ? ClassicItemData::Mixes[Number][1] : -1; }

	FClassicCarried::FBite FClassicCarried::Bite() const
	{
		const FClassicThingRecord* Thing = ThingOf(*this);
		if (Thing == nullptr || Thing->Mends == 0) { return {Thing == nullptr ? 0 : Thing->Chewed, 0, 0}; }
		const bool bFirst = Grade + 1 == Thing->Bites;
		return {Thing->Chewed, Number == Tart && bFirst ? FirstOfTart : Thing->Mends, ClassicItemData::Items[Thing->Item].Experience};
	}

	float FClassicCarried::LooksTo(float Side) const
	{
		constexpr float Right = 1.0f;
		if (std::ranges::any_of(NeverTurned, [this](const auto& Each) { return Each[0] <= Number && Number <= Each[1]; })) { return Right; }
		return (Number == Napple && (Grade == 0 || Grade == 2)) || (Number == Muggle && Grade == 1) ? -Side : Side;
	}

	bool FClassicCarried::IsLeft()
	{
		const FClassicThingRecord* Thing = ThingOf(*this);
		if (Thing == nullptr) { return false; }
		if (Grade == 0 && Number == Muggle)
		{
			Number = SeedOfMuggle;
			Grade = 1;
		}
		return 0 < Grade || !Thing->bEnds;
	}

	void FClassicCarried::Exchange(FSaveArchive& Archive)
	{
		Archive.Value(Item);
		Archive.Value(Number);
		Archive.Value(Grade);
		Archive.Value(bWorn);
		const FClassicItemRecord* Record = FindClassicItem(Item);
		const std::size_t Numbers = Record == nullptr ? 0 : Record->Kind == ClassicItemKind::Thing ? std::size(ClassicItemData::Things) : 256;
		if (!Archive.Reads()) { return; }
		if (Numbers <= Number || (bWorn && How() != EClassicUse::Worn)) { Archive.Fail(); }
		else if (const FClassicThingRecord* Thing = ThingOf(*this); Thing != nullptr && Thing->Bites < Grade) { Archive.Fail(); }
	}

	bool FClassicCarried::IsPhial() const
	{
		const FClassicItemRecord* Record = FindClassicItem(Item);
		return Record != nullptr && Record->Kind == ClassicItemKind::Bottle && PhialsFrom <= Number;
	}

	int32 FClassicCarried::MixesBy() const
	{
		if (IsPhial()) { return Number - PhialsFrom; }
		const FClassicItemRecord* Record = FindClassicItem(Item);
		return Record == nullptr ? 0 : Record->Mixing;
	}

	bool FClassicCarried::LiesTogether() const
	{
		switch (How())
		{
			case EClassicUse::Eaten:
			case EClassicUse::Drunk:
			case EClassicUse::Thrown:
			case EClassicUse::ThrownStraight:
			case EClassicUse::Planted:
			case EClassicUse::Poured:
			case EClassicUse::Mixed: return !bWorn;
			default: return false;
		}
	}

	bool FClassicBagPlace::Joins(const FClassicCarried& What, int32 Most)
	{
		if (!Top || Most <= 1 + More || !AreAlike(More != 0 ? Under : *Top, What)) { return false; }
		if (More++ == 0) { Under = What; }
		return true;
	}

	void FClassicBagPlace::JoinedBy(FClassicBagPlace& Other, int32 Most)
	{
		while (Other.Top && Joins(Other.More != 0 ? Other.Under : *Other.Top, Most))
		{
			if (Other.More != 0) { --Other.More; }
			else { Other.Top.reset(); }
		}
	}

	bool FClassicBagPlace::LiesOn(const FClassicCarried& What)
	{
		constexpr uint8 AtMost = 98;
		if (!Top || AtMost <= More || Top->Item != What.Item || Top->Number != What.Number || !AreAlike(*Top, More != 0 ? Under : *Top)) { return false; }
		Under = *Top;
		Top = What;
		++More;
		return true;
	}

	void FClassicBagPlace::Exchange(FSaveArchive& Archive)
	{
		Archive.Maybe(Top, [&Archive](FClassicCarried& What) { What.Exchange(Archive); });
		Archive.Value(More);
		if (More == 0) { return; }
		Under.Exchange(Archive);
		if (Archive.Reads() && !Archive.Failed() && (!Top || !Under.LiesTogether())) { Archive.Fail(); }
	}

	std::size_t FClassicBag::Count() const
	{
		return static_cast<std::size_t>(std::ranges::count_if(Held, [](const FClassicBagPlace& Each) { return Each.Top.has_value(); }));
	}

	bool FClassicBag::Put(const FClassicCarried& What)
	{
		const std::span There = std::span(Held).first(Room);
		if (std::ranges::any_of(There, [&](FClassicBagPlace& Each) { return Each.Joins(What, Together); })) { return true; }
		const auto Free = std::ranges::find_if(There, [](const FClassicBagPlace& Each) { return !Each.Top; });
		if (Free == There.end()) { return false; }
		Free->Top = What;
		return true;
	}

	bool FClassicBag::PutBack(const FClassicCarried& What, std::size_t Place, bool bPlacesKept)
	{
		if (bPlacesKept && Place < Room && !Held[Place].Top)
		{
			Held[Place].Top = What;
			return true;
		}
		// What was begun on and lay on others of its kind left no place free as it was taken.
		return Put(What) || (1 < Together && std::ranges::any_of(Held, [&What](FClassicBagPlace& Each) { return Each.LiesOn(What); }));
	}

	void FClassicBag::Turn(int32 By)
	{
		if (Count() == 0)
		{
			Choice = 0;
			return;
		}
		const int32 To = static_cast<int32>(Choice) + By;
		Choice = To < 0 ? Room - 1 : static_cast<std::size_t>(To) % Room;
	}

	std::optional<FClassicCarried> FClassicBag::TakeOut(std::size_t From, bool bPlacesKept)
	{
		FClassicBagPlace& It = Held[From];
		if (It.More != 0)
		{
			--It.More;
			return std::exchange(It.Top, It.Under);
		}
		std::optional<FClassicCarried> Taken = std::exchange(It.Top, std::nullopt);
		if (Taken && !bPlacesKept)
		{
			for (std::size_t Place = From; Place + 1 < Most; ++Place)
			{
				if (!Held[Place].Top) { std::swap(Held[Place], Held[Place + 1]); }
			}
		}
		if (Count() == 0) { Choice = 0; }
		return Taken;
	}

	void FClassicBag::CloseGaps()
	{
		std::ranges::stable_partition(std::span(Held).first(Room), [](const FClassicBagPlace& Each) { return Each.Top.has_value(); });
	}

	void FClassicBag::Sort()
	{
		CloseGaps();
		const std::span There = std::span(Held).first(Count());
		std::ranges::stable_sort(There, [](const FClassicBagPlace& One, const FClassicBagPlace& Other) { return ComesAfter(*Other.Top, *One.Top); });
		Gather(There, Together);
		CloseGaps();
	}

	void FClassicBag::Exchange(FSaveArchive& Archive)
	{
		Archive.Index(Room, Most);
		Archive.Index(Choice, Most - 1);
		Archive.Within(Looks, uint8{0}, FClassicBags::LargestLooks);
		for (FClassicBagPlace& Each : Held) { Each.Exchange(Archive); }
	}

	std::size_t FClassicBags::Count() const
	{
		return static_cast<std::size_t>(std::ranges::count_if(Bags, [](const FClassicBag& Bag) { return Bag.Places() != 0; }));
	}

	void FClassicBags::TurnTo(int32 By)
	{
		const std::size_t There = Count();
		const int32 To = static_cast<int32>(Open) + By;
		Open = There == 0 ? 0 : To < 0 ? There - 1 : static_cast<std::size_t>(To) % There;
	}

	bool FClassicBags::Add(std::size_t Places, uint8 Looks)
	{
		const auto Free = std::ranges::find(Bags, std::size_t{0}, &FClassicBag::Room);
		if (Free == Bags.end()) { return false; }
		*Free = {};
		Free->Room = std::min(Places, FClassicBag::Most);
		Free->Looks = Looks;
		Free->Together = Together;
		return true;
	}

	void FClassicBags::LieTogether(int32 HowMany)
	{
		Together = HowMany;
		for (FClassicBag& Bag : Bags) { Bag.Together = HowMany; }
	}

	bool FClassicBags::Put(const FClassicCarried& What)
	{
		for (std::size_t After = 0; After < Bags.size(); ++After)
		{
			FClassicBag& Bag = Bags[(Open + After) % Bags.size()];
			if (std::ranges::any_of(Bag.Held, [&](FClassicBagPlace& Each) { return Each.Joins(What, Together); })) { return true; }
		}
		for (std::size_t After = 0; After < Bags.size(); ++After)
		{
			if (Bags[(Open + After) % Bags.size()].Put(What)) { return true; }
		}
		return false;
	}

	FClassicCarried* FClassicBags::Worn()
	{
		for (FClassicBag& Bag : Bags)
		{
			for (FClassicBagPlace& Each : Bag.Held)
			{
				if (Each.Top && Each.Top->bWorn) { return &*Each.Top; }
			}
		}
		return nullptr;
	}

	void FClassicBags::TakeOut(const FClassicCarried& Thing, bool bPlacesKept)
	{
		for (FClassicBag& Bag : Bags)
		{
			for (std::size_t Place = 0; Place < FClassicBag::Most; ++Place)
			{
				if (Bag.InPlace(Place) == &Thing)
				{
					Bag.TakeOut(Place, bPlacesKept);
					return;
				}
				if (Bag.Under(Place) == &Thing)
				{
					--Bag.Held[Place].More;
					return;
				}
			}
		}
	}

	void FClassicBags::Swap(std::size_t One, std::size_t Other)
	{
		std::swap(Bags[One], Bags[Other]);
		Bags[One].Choice = Bags[Other].Choice = 0;
	}

	bool FClassicBags::Joins(std::size_t Into, std::size_t From, std::size_t Place)
	{
		FClassicBagPlace& What = Bags[From].Held[Place];
		for (FClassicBagPlace& Each : Bags[Into].Held)
		{
			if (&Each != &What) { Each.JoinedBy(What, Together); }
		}
		return !What.Top;
	}

	void FClassicBags::SwapPlaces(std::size_t BagOfOne, std::size_t One, std::size_t BagOfOther, std::size_t Other, bool bPlacesKept)
	{
		FClassicBagPlace &Its = Bags[BagOfOne].Held[One], &Laid = Bags[BagOfOther].Held[Other];
		const int32 Before = Its.More;
		if (&Its != &Laid) { Its.JoinedBy(Laid, Together); }
		if (Its.More == Before) { std::swap(Its, Laid); }
		if (bPlacesKept) { return; }
		Bags[BagOfOne].CloseGaps();
		Bags[BagOfOther].CloseGaps();
	}

	void FClassicBags::Remove(std::size_t Which)
	{
		Bags[Which] = {};
		for (std::size_t Bag = Which; Bag + 1 < Most && Bags[Bag + 1].Places() != 0; ++Bag) { Swap(Bag, Bag + 1); }
		TurnTo(0);
	}

	void FClassicBags::CloseGaps()
	{
		for (FClassicBag& Bag : Bags) { Bag.CloseGaps(); }
	}

	void FClassicBags::SortAll()
	{
		std::vector<FClassicBagPlace> All;
		for (FClassicBag& Bag : Bags)
		{
			for (FClassicBagPlace& Each : Bag.Held)
			{
				if (Each.Top) { All.push_back(std::exchange(Each, {})); }
			}
			Bag.Choice = 0;
		}
		std::ranges::stable_sort(All, [](const FClassicBagPlace& One, const FClassicBagPlace& Other) { return ComesAfter(*Other.Top, *One.Top); });
		Gather(All, Together);
		std::size_t Into = 0, Place = 0;
		for (const FClassicBagPlace& Each : All)
		{
			if (!Each.Top) { continue; }
			while (Bags[Into].Room <= Place)
			{
				++Into;
				Place = 0;
			}
			Bags[Into].Held[Place++] = Each;
		}
	}

	void FClassicBags::Exchange(FSaveArchive& Archive)
	{
		for (FClassicBag& Bag : Bags) { Bag.Exchange(Archive); }
		Archive.Index(Open, Most - 1);
	}

	void FClassicBags::OpenNextHolding()
	{
		const std::size_t There = Count();
		for (std::size_t Step = 1; Step < There; ++Step)
		{
			const std::size_t Next = (Open + Step) % There;
			if (Bags[Next].Count() != 0)
			{
				Open = Next;
				return;
			}
		}
	}

	int32 FClassicPurse::WorthOf(std::size_t Kind) { return ClassicItemData::Items[ClassicItem::FirstCoin + Kind].Worth; }

	int32 FClassicPurse::Worth() const
	{
		int32 All = 0;
		for (std::size_t Kind = 0; Kind < Kinds; ++Kind) { All += Coins[Kind] * WorthOf(Kind); }
		return All;
	}

	bool FClassicPurse::Put(std::size_t Kind)
	{
		if (MostOfKind <= Coins[Kind]) { return false; }
		Set(Kind, Coins[Kind] + 1);
		return true;
	}

	void FClassicPurse::Set(std::size_t Kind, int32 Count)
	{
		Coins[Kind] = std::clamp(Count, 0, MostOfKind);
		// Its coin stays in its place once it came, though none of it is left.
		const auto Item = static_cast<uint16>(ClassicItem::FirstCoin + Kind);
		for (std::size_t Place = 0; Place < Bag.Places(); ++Place)
		{
			if (Bag.At(Place) && Bag.At(Place)->Item == Item) { return; }
		}
		if (0 < Coins[Kind]) { (void)Bag.Put(*FClassicCarried::Of(Item)); }
	}

	void FClassicPurse::Receive(int32 Worth)
	{
		if (Worth <= 0) { return; }
		const int32 Tenth = Worth / 10, Rest = Worth - Tenth * 10;
		if (0 < Tenth) { Set(Tens, Count(Tens) + Tenth); }
		if (0 < Rest) { Set(Ones, Count(Ones) + Rest); }
	}

	int32 FClassicPurse::KindAt(std::size_t Place) const
	{
		const std::optional<FClassicCarried>& What = Bag.At(Place);
		return What ? What->Item - ClassicItem::FirstCoin : -1;
	}

	bool FClassicPurse::Pay(std::size_t Kind, int32 Count)
	{
		const int32 Paying = std::min(Count, Coins[Kind]);
		Set(Kind, Coins[Kind] - Paying);
		PaidWorth += WorthOf(Kind) * Paying;
		PaidOfKind[Kind] += Paying;
		return Paying == Count;
	}

	void FClassicPurse::TakeBack(std::size_t Kind, int32 Count)
	{
		const int32 Back = std::min(Count, PaidOfKind[Kind]);
		Set(Kind, Coins[Kind] + Back);
		PaidWorth -= WorthOf(Kind) * Back;
		PaidOfKind[Kind] -= Back;
	}

	void FClassicPurse::GiveBack()
	{
		for (std::size_t Kind = 0; Kind < Kinds; ++Kind) { TakeBack(Kind, PaidOfKind[Kind]); }
		PaidWorth = 0;
	}

	void FClassicPurse::Exchange(FSaveArchive& Archive)
	{
		for (int32& Each : Coins) { Archive.Within(Each, 0, MostOfKind); }
		Bag.Exchange(Archive);
	}
}

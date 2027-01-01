#include "Foundation/SaveArchive.h"
#include "Foundation/Sha1.h"
#include "Simulation/Classic/ClassicChain.h"
#include "Simulation/Classic/ClassicCook.h"
#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicMixing.h"
#include "Simulation/Classic/ClassicShots.h"
#include "Support/ClassicEncounter.h"
#include "Support/ClassicItemCases.h"
#include "Support/ClassicQuietFight.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"

#include <cmath>

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	/** A fight of which only the row of her blows counts. */
	struct FRowOf final : Tests::FQuietFight
	{
		void Resisted(const FClassicCharacter& Of, EClassicAilment Which) override { Resists.emplace_back(&Of, Which); }
		void Said(int32 Message) override { Last = Message; }
		void Read(uint16 Item) override { Reads.push_back(Item); }
		void ClockBack() override { ++ClocksBack; }
		void Met(const FClassicCharacter&) override { Blows.Add(); }
		void WasStruck() override { Blows.Break(); }
		int32 Chain() const override { return Blows.Count(); }
		bool IsAtHome() const override { return bAtHome; }
		bool AreDoorsOpen() const override { return bDoorsOpen; }

		FClassicChain Blows;
		bool bAtHome = false, bDoorsOpen = false;
		int32 Last = 0;
		int32 ClocksBack = 0;
		/** What she read, in turn. */
		std::vector<uint16> Reads;
		/** Who was kept from which ailment, in turn. */
		std::vector<std::pair<const FClassicCharacter*, EClassicAilment>> Resists;
	};

	/** An encounter with things that lie about, or that she has in her bags. */
	struct FAmongThings : Tests::FEncounter
	{
		FRowOf Row;
		bool bLooks = false, bBoard = false;

		FAmongThings(std::function<FClassicArt(const FClassicArtFiles&)> FindArt, const Tests::FClassicItemCase& Case)
			: FEncounter(std::move(FindArt), std::string(Case.Words), Case.Kinds, Case.Variant, Case.Apart, Case.Levels, Case.Who)
		{
			for (int32 Blow = 0; Blow < Case.Row; ++Blow) { Row.Blows.Add(); }
			World.Fight = &Row;
			AilsComing(std::string(Case.Ails));
			std::istringstream Things{std::string(Case.Things)};
			for (std::string Thing; std::getline(Things, Thing, ';');)
			{
				std::istringstream Parts(Thing);
				std::string What;
				Parts >> What;
				int32 Item = 0, Count = 0, Degree = 0;
				float Off = 0.0f;
				// Seen: the screen shows the ground as it is, as the oracle's views were made to. Its middle, at 0 here, is
				// (300, 224) on the original's screen, put on and taken off again as it was there.
				if (What == "seen")
				{
					World.OnScreen = World.FromScreen = [](const std::array<float, 2>& At)
					{
						const std::array<float, 2> Seen{At[0] + 300.0f, At[1] + 224.0f};
						return std::array{Seen[0] - 300.0f, Seen[1] - 224.0f};
					};
					continue;
				}
				// The play area's number: "area 8". The oracle's harness makes her standing, where her coming in would not put her
				// down in the area whose ground holds nothing.
				if (What == "area")
				{
					Parts >> World.Area;
					Her->bStands = true;
					continue;
				}
				// A flag's bit set, by its number: "bit 46".
				if (What == "bit")
				{
					std::string Number;
					Parts >> Number;
					Flags.SetBit(std::stoi(Number, nullptr, 16), true);
					continue;
				}
				if (What == "home")
				{
					Row.bAtHome = true;
					Pad.BeAtHome(true);
					continue;
				}
				if (What == "open")
				{
					Row.bDoorsOpen = true;
					continue;
				}
				// Her bags' board is told too.
				if (What == "board")
				{
					bBoard = true;
					continue;
				}
				// The blows until luck is with one of hers: "luck 0".
				if (What == "luck")
				{
					Parts >> Count;
					Her->SetLuck(Count);
					continue;
				}
				if (What == "has")
				{
					bLooks = true;
					Parts >> Item >> Degree;
					Her->Bags.Put(*FClassicCarried::Of(static_cast<uint16>(Item), Degree));
					continue;
				}
				if (What == "item")
				{
					Parts >> Item >> Degree >> Off;
					FClassicItem::LetFall(World, Flags, *Her, static_cast<uint16>(Item), Degree)->Place[0] += Off;
					continue;
				}
				// A chest over one dead, or a battle's ("won"), which comes ahead of her by a draw: then moved so far.
				Parts >> Off;
				FClassicChest& Chest = What == "won" ? FClassicChest::Won(World, Flags, *Her) : FClassicChest::Come(World, Flags, *Her);
				Chest.Place[0] += Off;
				while (Parts >> Item >> Count >> Degree) { Chest.Hold(static_cast<uint16>(Item), Count, Degree); }
			}
		}

		std::string Carried() const
		{
			std::string Told = " | bags ";
			const char* Between = "";
			char Text[48];
			for (const FClassicBag& Bag : Her->Bags.All())
			{
				if (Bag.Places() == 0) { continue; }
				Told += Between;
				Between = "";
				for (std::size_t Place = 0; Place < Bag.Places(); ++Place)
				{
					if (!Bag.At(Place)) { continue; }
					const FClassicCarried& Each = *Bag.At(Place);
					std::snprintf(Text, sizeof(Text), "%s%x:%d:%d%s", Between, Each.Item, Each.Number, Each.Grade,
						Each.bWorn ? ":w" : "");
					Told += Text;
					Between = " ";
				}
				Between = " / ";
			}
			Told += " | coins";
			for (std::size_t Kind = 0; Kind < FClassicPurse::Kinds; ++Kind) { Told += ' ' + std::to_string(Her->Purse.Count(Kind)); }
			Told += " | row " + std::to_string(Row.Chain());
			if (bLooks)
			{
				const FClassicItemRing& Ring = Her->Ring();
				const int32 State = Ring.IsShut() ? 0 : Ring.IsOpen() ? 2 : Ring.IsMixing() ? 3 : Ring.IsAnswered() ? 8 : Ring.MakesWay() ? 9 : 1;
				std::snprintf(Text, sizeof(Text), " | ring %d %d %d bag %d at %d %d", State, Ring.Out(), Ring.Turned(), static_cast<int32>(Her->Bags.Opened()),
					static_cast<int32>(Her->Bags.All()[0].Chosen()), static_cast<int32>(Her->Bags.All()[1].Chosen()));
				Told += Text;
				std::snprintf(Text, sizeof(Text), " life %d %d", Her->LifeLevel(), Her->LifeExperience());
				Told += Text;
			}
			if (bBoard)
			{
				constexpr int32 GoneThere = 1, ComesThere = 3, HearsThere = 4, ClosesThere = 5, NoneThere = -128;
				const FClassicBagBoard& Board = Her->Board();
				const int32 State = Board.IsGone() ? GoneThere : Board.IsOpen() ? HearsThere : Board.IsClosing() ? ClosesThere : ComesThere;
				const FClassicBagBoard::FAt At = Board.IsGone() ? FClassicBagBoard::FAt{0, 0} : Board.Chosen();
				const auto& Held = Board.Picked();
				std::snprintf(Text, sizeof(Text), " | board %d at %d:%d holds %d:%d", State, static_cast<int32>(At.Bag), At.Place,
					Held ? static_cast<int32>(Held->Bag) : NoneThere, Held ? Held->Place : NoneThere);
				Told += Text;
			}
			return Told;
		}

		/** With what she has: who else is there in no order when she looks into her bags. */
		std::string All() const
		{
			std::string Told = Line();
			if (bLooks)
			{
				constexpr std::string_view Between = " | ";
				std::vector<std::string> Parts;
				for (std::size_t At = 0; At != std::string::npos;)
				{
					const std::size_t Next = Told.find(Between, At);
					Parts.push_back(Told.substr(At, Next == std::string::npos ? Next : Next - At));
					At = Next == std::string::npos ? Next : Next + Between.size();
				}
				std::ranges::sort(Parts.begin() + 1, Parts.end());
				Told.clear();
				for (const std::string& Part : Parts) { Told += (Told.empty() ? "" : " | ") + Part; }
			}
			return Told + Carried();
		}

		template <typename FTell>
		void Go(const Tests::FClassicItemCase& Case, FTell&& Tell)
		{
			Play(std::string(Case.Script), [&](int32 Index) { Tell(Index, All()); }, !bLooks);
		}
	};
}

TEST_CASE("What lies about in Classic told step by step", "[.][ClassicItemTrace][GameData]")
{
	const std::string Asked = Tests::EnvironmentValue("PSYPHER_CLASSIC_ITEMS").value_or("");
	const auto Case = std::ranges::find(Tests::ClassicItemCases, Asked, &Tests::FClassicItemCase::Name);
	if (Case == Tests::ClassicItemCases.end()) { Tests::SkipTest("no case in PSYPHER_CLASSIC_ITEMS"); }
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	FAmongThings Stage(Arts.Find(), *Case);
	Stage.Go(*Case, [&Stage](int32 Index, const std::string& Line)
	{
		FLibraryRand Next = Stage.World.Random;
		std::printf("%d %s\nnext %u\n", Index, Line.c_str(), Next.Next());
	});
}

TEST_CASE("What lies about in Classic falls, is struck and is taken in every step as the original's", "[Simulation][ClassicItems][GameData]")
{
	// The board and the mixing go by their drawings, which each release numbers in its own way.
	const auto Id = GENERATE(EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America, EReleaseId::PlayStation4America, EReleaseId::PlayStation4Japan);
	PSYPHER_REQUIRE_RELEASE(Release, Id);
	INFO("release " << ReleaseName(Id));
	Tests::FClassicArtOf Arts(Release);
	for (const Tests::FClassicItemCase& Case : Tests::ClassicItemCases)
	{
		INFO(Case.Name);
		FAmongThings Stage(Arts.Find(), Case);
		std::string Told;
		Stage.Go(Case, [&Told](int32, const std::string& Line) { Told += Line + '\n'; });
		const std::string Digest = FSha1::ToHex(FSha1::Hash({reinterpret_cast<const uint8*>(Told.data()), Told.size()})).substr(0, 16);
		if (Case.Digest == "-")
		{
			// What the port does not yet do: its digest is shown, not held.
			WARN(Case.Name << " waits: " << Digest);
			continue;
		}
		CHECK(Digest == Case.Digest);
	}
}

TEST_CASE("Classic's Overload doubles her blows, and Mercedes's shots", "[Simulation][ClassicItems][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	for (const auto& [Who, Apart] : {std::pair{"", 100.0f}, std::pair{"mercedes", 350.0f}})
	{
		INFO("she: " << Who);
		// The first blow that meets, struck the same way each time.
		const auto Takes = [&Arts, Who, Apart](bool bCharmed)
		{
			const Tests::FClassicItemCase Case{"", {ClassicFoeKinds::ElfKnight, 0}, 0, "20 3:S 40", "", Apart, {20, 20}, "", 0, "", "-", Who};
			FAmongThings Stage(Arts.Find(), Case);
			if (bCharmed)
			{
				const FLibraryRand Before = Stage.World.Random;
				FClassicCharm::Cast(Stage.World, Stage.Flags, *Stage.Her, ClassicCharm::Doubles);
				Stage.World.Random = Before;
			}
			const int32 Whole = Stage.Who(1)->Life();
			int32 Taken = 0;
			Stage.Go(Case, [&](int32, const std::string&) { if (Taken == 0) { Taken = Whole - Stage.Who(1)->Life(); } });
			return Taken;
		};
		const int32 Once = Takes(false);
		CHECK(0 < Once);
		CHECK(Takes(true) == Once * 2);
	}
}

TEST_CASE("Classic's mix that turns the clock back does so once as a draught of it is poured", "[Simulation][ClassicItems][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	// Poured as the oracle's case of the mix that lets phozons go, whose steps are held.
	const Tests::FClassicItemCase Case{"she pours a mix that turns the clock back", {0, 0}, 0, "20 1:T 60 1:O 500", "", 0.0f, {0, 0}, "", 0,
		"has 59 1", "-"};
	FAmongThings Stage(Arts.Find(), Case);
	const auto Draughts = [&Stage]
	{
		for (const auto& Bag : Stage.Her->Bags.All())
		{
			for (std::size_t Place = 0; Place < Bag.Places(); ++Place)
			{
				if (Bag.At(Place)) { return static_cast<int32>(Bag.At(Place)->Grade); }
			}
		}
		return 0;
	};
	const int32 Before = Draughts();
	Stage.Go(Case, [](int32, const std::string&) {});
	CHECK(Stage.Row.ClocksBack == 1);
	CHECK(Draughts() == Before - 1);
}

TEST_CASE("Classic's bags take what there is room for, from the open one on, and keep it in a saved game", "[Simulation][ClassicItems]")
{
	FClassicBags Bags;
	const auto Is = [](uint16 Item, int32 Degree = 1) { return *FClassicCarried::Of(Item, Degree); };
	CHECK_FALSE(Bags.Put(Is(1)));
	CHECK(Bags.Add(3));
	CHECK(Bags.Add(2));
	for (int32 Count = 0; Count < 5; ++Count) { CHECK(Bags.Put(Is(1))); }
	CHECK_FALSE(Bags.Put(Is(1)));
	CHECK(Bags.All()[0].Count() == 3);
	CHECK(Bags.All()[1].Count() == 2);
	CHECK(Bags.Add(8));
	CHECK(Bags.Put(Is(ClassicItem::Phial, 3)));
	CHECK_FALSE(FClassicCarried::Of(0));

	FClassicPurse Purse;
	for (int32 Count = 0; Count < FClassicPurse::MostOfKind; ++Count) { CHECK(Purse.Put(2)); }
	CHECK_FALSE(Purse.Put(2));
	CHECK(Purse.Put(0));
	CHECK(Purse.Worth() == FClassicPurse::MostOfKind * FindClassicItem(ClassicItem::FirstCoin + 2)->Worth + FindClassicItem(ClassicItem::FirstCoin)->Worth);

	FSaveArchive Written;
	Bags.Exchange(Written);
	Purse.Exchange(Written);
	const std::vector<uint8> Bytes = Written.TakeWritten();
	FSaveArchive Read(Bytes);
	FClassicBags BagsAgain;
	FClassicPurse PurseAgain;
	BagsAgain.Exchange(Read);
	PurseAgain.Exchange(Read);
	REQUIRE(Read.IsThrough());
	CHECK(PurseAgain.Worth() == Purse.Worth());
	for (std::size_t Number = 0; Number < FClassicBags::Most; ++Number)
	{
		CHECK(BagsAgain.All()[Number].Places() == Bags.All()[Number].Places());
		for (std::size_t Place = 0; Place < FClassicBag::Most; ++Place) { CHECK(BagsAgain.All()[Number].At(Place) == Bags.All()[Number].At(Place)); }
	}
}

TEST_CASE("Classic's bags change about, one is taken away from among them, and all are put in order at once", "[Simulation][ClassicItems]")
{
	constexpr uint16 Apple = 1, Napple = 2, Phial = ClassicItem::Phial;
	const auto Is = [](uint16 Item) { return *FClassicCarried::Of(Item, 1); };
	const auto At = [](const FClassicBags& Bags, std::size_t Bag, std::size_t Place)
	{
		const std::optional<FClassicCarried>& Thing = Bags.All()[Bag].At(Place);
		return Thing ? Thing->Item : uint16{0};
	};
	FClassicBags Bags;
	CHECK(Bags.Add(3, 0));
	CHECK(Bags.Add(5, 1));
	CHECK(Bags.Add(8, 3));
	for (const uint16 Item : {Phial, Napple, Apple, Phial, Apple}) { CHECK(Bags.Put(Is(Item))); }

	Bags.Swap(0, 1);
	CHECK(Bags.All()[0].Places() == 5);
	CHECK(Bags.All()[0].Kind() == 1);
	CHECK(At(Bags, 0, 0) == Phial);
	CHECK(At(Bags, 1, 2) == Apple);

	// A place taken: the two change about. A free one: the thing goes there, and only where each keeps its place it leaves a gap.
	Bags.SwapPlaces(0, 1, 1, 1, false);
	CHECK(At(Bags, 0, 1) == Napple);
	CHECK(At(Bags, 1, 1) == Apple);
	Bags.SwapPlaces(2, 0, 1, 0, true);
	CHECK(At(Bags, 2, 0) == Phial);
	CHECK(At(Bags, 1, 0) == 0);
	CHECK(At(Bags, 1, 1) == Apple);
	Bags.CloseGaps();
	CHECK(At(Bags, 1, 0) == Apple);

	// All of them together, from the first bag on: things before bottles.
	Bags.SortAll();
	const std::array<uint16, 5> InOrder{Napple, Apple, Apple, Phial, Phial};
	for (std::size_t Place = 0; Place < InOrder.size(); ++Place) { CHECK(At(Bags, 0, Place) == InOrder[Place]); }
	CHECK(Bags.All()[1].Count() == 0);
	CHECK(Bags.All()[2].Count() == 0);

	Bags.SwapPlaces(2, 0, 0, 4, false);
	Bags.Remove(0);
	CHECK(Bags.Count() == 2);
	CHECK(Bags.All()[0].Places() == 3);
	CHECK(Bags.All()[1].Places() == 8);
	CHECK(At(Bags, 1, 0) == Phial);
	CHECK(Bags.All()[2].Places() == 0);
	CHECK(Bags.Add(6, 2));
	CHECK(Bags.All()[2].Kind() == 2);
}

TEST_CASE("On the board of Classic's bags one laid into a full bag is emptied and what is held stays held, or neither where that is mended", "[Simulation][ClassicItems][GameData]")
{
	constexpr std::size_t Places = 8;
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	for (const bool bMended : {false, true})
	{
		CAPTURE(bMended);
		Tests::FEncounter Encounter(Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
		FClassicPlayer& Her = *Encounter.Her;
		Encounter.World.Mends.bBoardKeepsAll = bMended;
		REQUIRE(Her.Bags.Count() == 2);
		REQUIRE(Her.Bags.All()[0].Places() == Places);
		for (std::size_t Count = 0; Count < Places + 2; ++Count) { REQUIRE(Her.Bags.Put(*FClassicCarried::Of(1))); }
		REQUIRE(Her.Bags.All()[1].Count() == 2);
		const auto Play = [&](const std::string& Script) { Encounter.Play(Script, [](int32) {}, false); };
		// The second bag picked up, and laid on a place of the first.
		Play("20 1:R2 150 1:U 4 1:O 4 1:D 4 1:R 4 1:O 4");
		REQUIRE(Her.Board().IsOpen());
		CHECK(Her.Bags.All()[0].Count() == Places);
		CHECK(Her.Bags.All()[1].Count() == (bMended ? 2 : 0));
		CHECK(Her.Board().Picked().has_value() == bMended);
		// A thing picked up as the board is closed by its button.
		if (!bMended) { Play("1:O 4"); }
		REQUIRE(Her.Board().Picked().has_value());
		Play("1:R2 150");
		REQUIRE(Her.Board().IsGone());
		CHECK(Her.Board().Picked().has_value() == !bMended);
	}
}

TEST_CASE("In Classic's bags so many of the same share a place where that is chosen, and what is begun on lies on the others", "[Simulation][ClassicItems]")
{
	constexpr uint16 Apple = 1, Napple = 2, Phial = ClassicItem::Phial, Bag = 0x1E;
	constexpr int32 Most = 3;
	const auto Is = [](uint16 Item) { return *FClassicCarried::Of(Item, 1); };
	const auto Lie = [](const FClassicBags& Bags, std::size_t Which)
	{
		std::vector<std::pair<uint16, int32>> There;
		const FClassicBag& Of = Bags.All()[Which];
		for (std::size_t Place = 0; Place < FClassicBag::Most; ++Place) { if (Of.At(Place)) { There.emplace_back(Of.At(Place)->Item, Of.HowMany(Place)); } }
		return There;
	};
	using FLies = std::vector<std::pair<uint16, int32>>;
	FClassicBags Bags;
	CHECK(Bags.Add(3));
	Bags.LieTogether(Most);
	CHECK(Bags.Add(3));
	for (int32 Count = 0; Count < 4; ++Count) { CHECK(Bags.Put(Is(Apple))); }
	CHECK(Bags.Put(Is(Phial)));
	CHECK(Bags.Put(Is(Apple)));
	CHECK(Lie(Bags, 0) == FLies{{Apple, 3}, {Apple, 2}, {Phial, 1}});
	// The other bag is full of others: it goes to its like all the same.
	Bags.TurnTo(1);
	CHECK(Bags.Put(Is(Apple)));
	CHECK(Lie(Bags, 0) == FLies{{Apple, 3}, {Apple, 3}, {Phial, 1}});
	CHECK(Bags.Put(Is(Apple)));
	CHECK(Lie(Bags, 1) == FLies{{Apple, 1}});
	Bags.TurnTo(1);

	// The one on top is bitten; no other joins it, the others stay whole, and a whole one is found under it.
	FClassicBag& First = Bags.Bag(0);
	First.InHand()->IsBitten();
	REQUIRE(First.Under(0) != nullptr);
	CHECK(*First.Under(0) == Is(Apple));
	CHECK(FindWholeClassicItem(Bags, Apple) == First.Under(0));
	Bags.TakeOut(*First.Under(0), false);
	CHECK(First.HowMany(0) == 2);
	const std::optional<FClassicCarried> Bitten = First.TakeOut(0, false);
	REQUIRE(Bitten);
	CHECK(Bitten->Grade < Is(Apple).Grade);
	CHECK(Lie(Bags, 0) == FLies{{Apple, 1}, {Apple, 3}, {Phial, 1}});
	// With no place free it is laid back on those it came off.
	CHECK(First.PutBack(*Bitten, 0, false));
	CHECK(Lie(Bags, 0) == FLies{{Apple, 2}, {Apple, 3}, {Phial, 1}});
	CHECK(First.At(0) == Bitten);

	// A saved game keeps them as they lie.
	FSaveArchive Written;
	Bags.Exchange(Written);
	const std::vector<uint8> Bytes = Written.TakeWritten();
	FSaveArchive Read(Bytes);
	FClassicBags Again;
	Again.Exchange(Read);
	REQUIRE(Read.IsThrough());
	CHECK(Lie(Again, 0) == Lie(Bags, 0));
	CHECK(Again.All()[0].At(0)->Grade == Bitten->Grade);
	CHECK(*Again.All()[0].Under(0) == Is(Apple));

	// Laid on its like it joins it, as much as there is room for; put in order, all of a kind lie in as few places as they can.
	Bags.SwapPlaces(1, 0, 0, 0, false);
	CHECK(Lie(Bags, 0) == FLies{{Apple, 1}, {Apple, 3}, {Phial, 1}});
	CHECK(Lie(Bags, 1) == FLies{{Apple, 2}});
	CHECK(Bags.Put(Is(Napple)));
	Bags.SortAll();
	CHECK(Lie(Bags, 0) == FLies{{Napple, 1}, {Apple, 3}, {Apple, 2}});
	CHECK(Lie(Bags, 1) == FLies{{Apple, 1}, {Phial, 1}});
	CHECK(Bags.All()[1].At(0) == Bitten);

	// No bags, rings nor what is to be read; and each by itself again from now on, what lies there staying.
	CHECK_FALSE(Is(Bag).LiesTogether());
	Bags.LieTogether(1);
	CHECK(Bags.Put(Is(Apple)));
	CHECK(Lie(Bags, 1) == FLies{{Apple, 1}, {Phial, 1}, {Apple, 1}});
}

TEST_CASE("Classic's phial mixes by the numbers: with a phial they multiply, by a recipe she knows it makes a mix, else they add", "[Simulation][ClassicItems]")
{
	FClassicFlags Flags;
	const auto PhialOf = [](int32 Number)
	{
		FClassicCarried Phial = *FClassicCarried::Of(ClassicItem::Phial);
		Phial.Number = static_cast<uint8>(Number + 26);
		return Phial;
	};
	constexpr uint16 FirstMix = 0x22, ItsThing = 0x14;
	const FClassicCarried Thing = *FClassicCarried::Of(ItsThing), Mix = *FClassicCarried::Of(FirstMix);
	CHECK_FALSE(MixClassic(Thing, PhialOf(3), Flags));

	const std::optional<FClassicMixed> Phials = MixClassic(PhialOf(34), PhialOf(5), Flags);
	REQUIRE(Phials);
	CHECK(Phials->Made.IsPhial());
	CHECK(Phials->Number == 70);
	CHECK(Phials->Made.MixesBy() == 70);
	CHECK(Phials->Letter == -1);

	// Twenty and the first recipe's thing make the first mix once she knows it, at the second degree; till then the numbers add.
	CHECK(MixClassic(PhialOf(20), Thing, Flags)->Number == (20 + FindClassicItem(ItsThing)->Mixing) % 100);
	Flags.SetBit(FirstMix + 0x24, true);
	const std::optional<FClassicMixed> Known = MixClassic(PhialOf(20), Thing, Flags);
	REQUIRE(Known);
	CHECK(Known->Made.Item == FirstMix);
	CHECK(Known->Letter == 0);
	CHECK(Known->Degree == 2);
	CHECK(Known->Number == -1);
	CHECK(MixClassic(PhialOf(21), Thing, Flags)->Number == (21 + FindClassicItem(ItsThing)->Mixing) % 100);

	// A mix no recipe takes multiplies.
	CHECK(MixClassic(PhialOf(7), Mix, Flags)->Number == 7 * FindClassicItem(FirstMix)->Mixing % 100);
}

TEST_CASE("Classic's saved bags keep what she wears, and no save marks as worn what cannot be", "[Simulation][ClassicItems]")
{
	// A ring of strength; and an apple.
	constexpr uint16 Ring = 76, Apple = 1;
	const auto Again = [](FClassicBags& Bags, FClassicBags& Into)
	{
		FSaveArchive Written;
		Bags.Exchange(Written);
		const std::vector<uint8> Bytes = Written.TakeWritten();
		FSaveArchive Read(Bytes);
		Into.Exchange(Read);
		return Read.IsThrough();
	};
	FClassicBags Bags;
	REQUIRE(Bags.Add(2));
	FClassicCarried Worn = *FClassicCarried::Of(Ring);
	REQUIRE(Worn.How() == EClassicUse::Worn);
	Worn.bWorn = Worn.bAloft = true;
	REQUIRE(Bags.Put(*FClassicCarried::Of(Apple)));
	REQUIRE(Bags.Put(Worn));
	FClassicBags BagsAgain;
	REQUIRE(Again(Bags, BagsAgain));
	REQUIRE(BagsAgain.Worn() != nullptr);
	CHECK(BagsAgain.Worn()->Item == Ring);
	CHECK_FALSE(BagsAgain.Worn()->bAloft);
	CHECK_FALSE(BagsAgain.All()[0].At(0)->bWorn);

	FClassicBags Wrong;
	REQUIRE(Wrong.Add(1));
	FClassicCarried Fruit = *FClassicCarried::Of(Apple);
	Fruit.bWorn = true;
	REQUIRE(Wrong.Put(Fruit));
	FClassicBags WrongAgain;
	CHECK_FALSE(Again(Wrong, WrongAgain));
}

TEST_CASE("Classic's fight is told each time what she wears keeps an ailment off", "[Simulation][ClassicItems][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto Case = std::ranges::find(Tests::ClassicItemCases, std::string_view("she wears a ring that keeps off poison, and poison comes, then the cold"),
		&Tests::FClassicItemCase::Name);
	REQUIRE(Case != Tests::ClassicItemCases.end());
	FAmongThings Stage(Arts.Find(), *Case);
	Stage.Go(*Case, [](int32, const std::string&) {});
	FClassicPlayer& Her = *Stage.Her;
	using FResist = std::pair<const FClassicCharacter*, EClassicAilment>;
	// The poison is kept off; the cold is not.
	REQUIRE(Stage.Row.Resists == std::vector<FResist>{{&Her, EClassicAilment::Poison}});
	CHECK(Her.Ailment(EClassicAilment::Poison) == 0);
	CHECK(Her.Ailment(EClassicAilment::Freeze) != 0);
	Her.SetAilment(EClassicAilment::Poison, 2);
	Her.SetAilment(EClassicAilment::Poison, 3);
	CHECK(Stage.Row.Resists.size() == 3);
	CHECK(Her.Ailment(EClassicAilment::Poison) == 0);
	// Nothing keeps off what she does not wear a ring for.
	Her.SetAilment(EClassicAilment::Curse, 1);
	CHECK(Her.Ailment(EClassicAilment::Curse) == 1);
	CHECK(Stage.Row.Resists.size() == 3);
}

TEST_CASE("Classic's fight is told what a foe's nature keeps off, but not of a flinge nor a burning", "[Simulation][ClassicItems][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto KeptOff = [&Arts](uint16 Kind)
	{
		FRowOf Row;
		Tests::FEncounter Encounter(Arts.Find(), "", {Kind, 0}, 0, 200.0f, {0, 0});
		Encounter.World.Fight = &Row;
		FClassicCharacter& Foe = *Encounter.Who(1);
		int32 Off = 0;
		for (const EClassicAilment Which : {EClassicAilment::Freeze, EClassicAilment::Flame, EClassicAilment::Poison})
		{
			Foe.SetAilment(Which, 1);
			if (Foe.Ailment(Which) == 0) { ++Off; }
		}
		Encounter.World.Fight = nullptr;
		return std::pair(Off, static_cast<int32>(Row.Resists.size()));
	};
	for (const uint16 Kind : {ClassicFoeKinds::Flinge, ClassicFoeKinds::Burning})
	{
		INFO(Kind);
		CHECK(0 < KeptOff(Kind).first);
		CHECK(KeptOff(Kind).second == 0);
	}
	const auto [Off, Told] = KeptOff(ClassicFoeKinds::Volcane);
	CHECK(0 < Off);
	CHECK(Told == Off);
}

TEST_CASE("Classic's recipe and map are read where she crouches over them, not bagged, and the fight is told of each", "[Simulation][ClassicItems][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto Reads = [&Arts](std::string_view Name, uint16 Item, int32 Says)
	{
		INFO(Name);
		const auto Case = std::ranges::find(Tests::ClassicItemCases, Name, &Tests::FClassicItemCase::Name);
		REQUIRE(Case != Tests::ClassicItemCases.end());
		FAmongThings Stage(Arts.Find(), *Case);
		Stage.Go(*Case, [](int32, const std::string&) {});
		CHECK(Stage.Row.Reads == std::vector<uint16>{Item});
		CHECK(Stage.Row.Last == Says);
		for (const auto& Bag : Stage.Her->Bags.All())
		{
			for (std::size_t Place = 0; Place < Bag.Places(); ++Place) { CHECK((!Bag.At(Place) || Bag.At(Place)->Item != Item)); }
		}
	};
	Reads("she crouches over a recipe and reads it", 107, 2);
	Reads("she crouches over the map and reads it", ClassicItem::Map, 9);
	Reads("she runs up to a recipe, crouches over it as she still goes, and stands still to read it", 107, 2);
}

TEST_CASE("A bottle of Classic's is seen in her hand until she has drunk, that of two mixes until they work", "[Simulation][ClassicItems][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	std::string DrinksOn = "20 1:T 60 1:O 40";
	for (int32 Each = 0; Each < 60; ++Each) { DrinksOn += " 3:O 3"; }
	const auto Seen = [&Arts](std::string_view Script, std::string_view Has)
	{
		const Tests::FClassicItemCase Drinks{"", {0, 0}, 0, Script, "", 0.0f, {0, 0}, "", 0, Has, "-"};
		FAmongThings Stage(Arts.Find(), Drinks);
		std::array<int32, 3> Steps{-1, -1, 0};
		Stage.Go(Drinks, [&](int32 Index, const std::string&)
		{
			if (!Stage.Her->ShowsHeld()) { return; }
			if (Steps[0] < 0) { Steps[0] = Index; }
			Steps[1] = Index;
			++Steps[2];
		});
		return Steps;
	};
	// The steps are the original's: first, last and how many.
	constexpr std::string_view Once = "20 1:T 60 1:O 260";
	CHECK(Seen(Once, "has 41 1") == std::array{82, 194, 113});
	CHECK(Seen(Once, "has 51 2") == std::array{82, 179, 98});
	CHECK(Seen(Once, "has 55 2") == std::array{82, 179, 98});
	// She drinks on from it unseen.
	CHECK(Seen(DrinksOn, "has 51 3") == std::array{82, 179, 98});
}

TEST_CASE("Classic's ring for more of phozons gives her a tenth more of what each teaches, one at least", "[Simulation][ClassicItems][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const Tests::FClassicItemCase Wears{"", {0, 0}, 0, "20 1:T 60 1:O 150", "", 0.0f, {0, 0}, "", 0, "has 87 1", "-"};
	FAmongThings Stage(Arts.Find(), Wears);
	Stage.Go(Wears, [](int32, const std::string&) {});
	FClassicPlayer& Her = *Stage.Her;
	REQUIRE(Her.IsUnder(ClassicWorn::Phozons));
	Her.TakePhozon({0.0f, 0.0f});
	CHECK(Her.Experience() == 11);
	Stage.World.Richness = 7;
	Her.TakePhozon({0.0f, 0.0f});
	CHECK(Her.Experience() == 11 + 70 + 7);
}

TEST_CASE("Classic's orbs of fire take a knight's blow for her: he burns, she is not hurt, and one orb is spent", "[Simulation][ClassicItems][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto Case = std::ranges::find(Tests::ClassicItemCases, std::string_view("she pours a mix whose flames go round her, a knight coming"),
		&Tests::FClassicItemCase::Name);
	REQUIRE(Case != Tests::ClassicItemCases.end());
	FAmongThings Stage(Arts.Find(), *Case);
	const FClassicPlayer& Her = *Stage.Her;
	const int32 Full = Her.Life();
	std::size_t Most = 0, Was = 0, Left = 0;
	int32 Spent = -1;
	bool bHurtWithOrbs = false, bBurnt = false;
	Stage.Go(*Case, [&](int32 Index, const std::string&)
	{
		const auto* Orbs = static_cast<const FClassicOrbs*>(Her.CharmOf(ClassicCharm::Orbs));
		const std::size_t Count = Orbs != nullptr ? Orbs->Count() : 0;
		bHurtWithOrbs = bHurtWithOrbs || (Count != 0 && Her.Life() != Full);
		if (Spent < 0 && Count + 1 == Was)
		{
			Spent = Index;
			Left = Count;
			const FClassicCharacter* Knight = Stage.Who(1);
			bBurnt = Knight != nullptr && Knight->Ailment(EClassicAilment::Flame) != 0;
		}
		Most = std::max(Most, Count);
		Was = Count;
	});
	CHECK(Most == 3);
	REQUIRE(0 <= Spent);
	CHECK(bBurnt);
	CHECK(Left == 2);
	CHECK_FALSE(bHurtWithOrbs);
}

namespace
{
	const FClassicCharacter* OozeOf(const FClassicWorld& World, bool bHers)
	{
		for (const auto& Actor : World.Actors())
		{
			const FClassicCharacter* Each = Actor->AsCharacter();
			if (Each != nullptr && Each->AsFoe() != nullptr && Each->AsFoe()->Kind() == ClassicFoeKinds::Ooze && Each->IsPlayers() == bHers) { return Each; }
		}
		return nullptr;
	}
}

TEST_CASE("Classic's mix O leaves an ooze of hers that holds a knight fast behind it and hurts him until it lets him go", "[Simulation][ClassicItems][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto Case = std::ranges::find(Tests::ClassicItemCases, std::string_view("she throws a mix that leaves an ooze of hers, which holds a knight coming"),
		&Tests::FClassicItemCase::Name);
	REQUIRE(Case != Tests::ClassicItemCases.end());
	FAmongThings Stage(Arts.Find(), *Case);
	bool bMade = false, bHeld = false, bBehind = true, bLetGo = false;
	int32 HeldWith = 0, LeftHeld = 0;
	Stage.Go(*Case, [&](int32, const std::string&)
	{
		const FClassicCharacter* Ooze = OozeOf(Stage.World, true);
		const FClassicCharacter* Knight = Stage.Who(1);
		bMade = bMade || Ooze != nullptr;
		if (Knight == nullptr) { return; }
		if (Knight->IsHeldFast())
		{
			if (!bHeld) { HeldWith = Knight->Life(); }
			bHeld = true;
			LeftHeld = Knight->Life();
			// Where the ooze draws him, at the whole numbers of its place.
			bBehind = bBehind && Ooze != nullptr && Knight->LayerShown() + 1 == Ooze->LayerShown()
				&& Knight->Place == std::array{std::trunc(Ooze->Place[0]), std::trunc(Ooze->Place[1])};
		}
		else { bLetGo = bLetGo || bHeld; }
	});
	CHECK(bMade);
	REQUIRE(bHeld);
	CHECK(bBehind);
	CHECK(LeftHeld < HeldWith);
	CHECK(bLetGo);
}

TEST_CASE("Classic's mix O is put down, not thrown, while eight oozes are about", "[Simulation][ClassicItems][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const Tests::FClassicItemCase Case{"eight oozes far off", {0, 0}, 0, "20 1:T 60 1:O 100", "", 0.0f, {0, 0}, "", 0, "has 48 1", "-"};
	FAmongThings Stage(Arts.Find(), Case);
	for (int32 Each = 0; Each < 8; ++Each) { Stage.World.Add(MakeClassicFoe(Stage.World, Stage.Flags, ClassicFoeKinds::Ooze, 0)).Place = {1000.0f + Each * 50.0f, 1000.0f}; }
	REQUIRE(ClassicOozesAbout(Stage.World) == 8);
	bool bPutDown = false, bThrown = false;
	Stage.Go(Case, [&](int32, const std::string&)
	{
		bPutDown = bPutDown || Stage.Her->State() == ClassicDoes::PutsDown;
		bThrown = bThrown || Stage.Her->State() == ClassicDoes::Throws;
	});
	CHECK(bPutDown);
	CHECK_FALSE(bThrown);
	CHECK(OozeOf(Stage.World, true) == nullptr);
}

TEST_CASE("Classic's coins, phozons and food give her as much as the player chose", "[Simulation][ClassicItems][Rewards][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto Coins = std::ranges::find(Tests::ClassicItemCases, std::string_view("coins walked over"), &Tests::FClassicItemCase::Name);
	REQUIRE(Coins != Tests::ClassicItemCases.end());
	const auto Purse = [&](ERewardRate Money, ERewardRate Others)
	{
		FAmongThings Stage(Arts.Find(), *Coins);
		Stage.World.Mends.Rewards.Set(EReward::Money, Money);
		Stage.World.Mends.Rewards.Set(EReward::Coins, Others);
		Stage.Go(*Coins, [](int32, const std::string&) {});
		std::vector<int32> Count;
		for (std::size_t Kind = 0; Kind < FClassicPurse::Kinds; ++Kind) { Count.push_back(Stage.Her->Purse.Count(Kind)); }
		return Count;
	};
	// Valentinian gold (she walks by it), Ariel's, commemorative; then Titanian gold and Ragnan silver, which are money and nothing else.
	CHECK(Purse(ERewardRate::Original, ERewardRate::Original) == std::vector{0, 1, 1, 3, 1});
	CHECK(Purse(ERewardRate::Quadruple, ERewardRate::Original) == std::vector{0, 1, 1, 12, 4});
	CHECK(Purse(ERewardRate::Original, ERewardRate::Double) == std::vector{0, 2, 2, 3, 1});
	const std::vector<int32> Halves = Purse(ERewardRate::OneAndAHalf, ERewardRate::Original);
	CHECK(Halves[3] + Halves[4] == 6);

	FAmongThings Stage(Arts.Find(), *Coins);
	FClassicPlayer& Her = *Stage.Her;
	FRewardRates& Rewards = Stage.World.Mends.Rewards;
	Rewards.Set(EReward::Phozons, ERewardRate::Triple);
	Her.TakePhozon({0.0f, 0.0f});
	CHECK(Her.Stock() == 30);
	CHECK(Her.Experience() == 10);
	Rewards = {};
	Rewards.Set(EReward::Experience, ERewardRate::Quadruple);
	Her.TakePhozon({0.0f, 0.0f});
	CHECK(Her.Stock() == 40);
	CHECK(Her.Experience() == 50);
	Her.LearnsOfLife(7);
	CHECK(Her.LifeExperience() == 7);
	Rewards = {};
	Rewards.Set(EReward::MostHitPoints, ERewardRate::Quadruple);
	Her.TakePhozon({0.0f, 0.0f});
	CHECK(Her.Experience() == 60);
	Her.LearnsOfLife(7);
	CHECK(Her.LifeExperience() == 7 + 28);
	Rewards.Set(EReward::MostHitPoints, ERewardRate::OneAndAHalf);
	Her.LearnsOfLife(5);
	Her.LearnsOfLife(5);
	CHECK(Her.LifeExperience() == 7 + 28 + 15);
}

TEST_CASE("Whom Classic's player defeats leaves something as many times as often as chosen, whoever would have left it too", "[Simulation][ClassicItems][Rewards][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto Leaves = [&Arts](uint32 Luck, ERewardRate Rate)
	{
		Tests::FEncounter Encounter(Arts.Find(), "", {ClassicFoeKinds::ElfKnight, 0}, 0, 90.0f, {20, 0});
		for (uint32 Each = 0; Each < Luck; ++Each) { (void)Encounter.World.Luck.Next(); }
		Encounter.World.Mends.Rewards.Set(EReward::Drops, Rate);
		Encounter.Who(1)->SetState(FClassicCharacter::Vanishes);
		bool bLeft = false;
		Encounter.Play("40", [&](int32)
		{
			bLeft = bLeft || std::ranges::any_of(Encounter.World.Actors(), [](const auto& Each) { return Each->AsCharacter() != nullptr && Each->AsCharacter()->IsChest(); });
		});
		REQUIRE(Encounter.Who(1) == nullptr);
		return bLeft;
	};
	constexpr uint32 Fights = 150;
	int32 Plain = 0, Rich = 0, Lost = 0;
	for (uint32 Luck = 0; Luck < Fights; ++Luck)
	{
		const bool bPlain = Leaves(Luck, ERewardRate::Original), bRich = Leaves(Luck, ERewardRate::Quadruple);
		Plain += bPlain ? 1 : 0;
		Rich += bRich ? 1 : 0;
		Lost += bPlain && !bRich ? 1 : 0;
	}
	CAPTURE(Plain, Rich);
	CHECK(0 < Plain);
	CHECK(Lost == 0);
	CHECK(2 * Plain < Rich);
	CHECK(Rich < static_cast<int32>(Fights) * 2 / 3);
}

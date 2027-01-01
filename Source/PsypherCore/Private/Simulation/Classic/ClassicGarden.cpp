#include "Simulation/Classic/ClassicGarden.h"

#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicPhozon.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <memory>
#include <span>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles MemoryArt{"ONMEMORY.MBP", "ONMEMORY.FTP"};
		constexpr uint8 LayerOfTrees = 2;
		constexpr FClassicKind TreeBody{.Unrest = 0}, FruitBody{.Life = 1, .Firmness = 0, .Unrest = 0, .Halt = 0};

		/** A stage of a tree: what is shown of it, and how it grows out of it; how long it lasts at the least, and the phozons it asks for. */
		struct FStage
		{
			int16 Waits, Grows;
			int16 Steps;
			uint8 Phozons;
			/** It bears; and then it stays until nothing is left on it. */
			bool bBears = false, bStays = false;
		};
		constexpr FStage Napples[]{{104, 106, 0, 1}, {107, 109, 0, 1}, {110, 112, 0, 1}, {113, 115, 0, 1}, {116, 118, 0, 2}, {119, 121, 0, 2},
			{122, 123, 0, 3}, {124, 133, 3000, 0, true, true}};
		constexpr FStage Barometzes[]{{135, 136, 0, 3}, {137, 138, 0, 4}, {139, 140, 0, 5}, {141, 142, 120, 0, true}, {143, 144, 300, 0, true}};
		constexpr FStage Muggles[]{{151, 152, 0, 1}, {153, 154, 0, 1}, {155, 156, 0, 1}, {157, 158, 0, 1}, {159, 160, 0, 2}, {161, 162, 60, 2},
			{163, 164, 2400, 0, true, true}};
		constexpr FStage Grapes[]{{151, 152, 0, 1}, {153, 166, 0, 1}, {167, 168, 0, 2}, {169, 170, 0, 2}, {171, 172, 0, 3}, {173, 174, 60, 3},
			{175, 176, 1800, 0, true, true}};
		constexpr FStage Mulberries[]{{178, 179, 0, 1}, {180, 181, 0, 1}, {182, 183, 0, 1}, {184, 185, 30, 1}, {186, 187, 30, 1, true},
			{186, 190, 3000, 0, true, true}};
		constexpr FStage Rosemiles[]{{192, 193, 90, 0}, {194, 195, 150, 0}, {196, 197, 210, 0}, {198, 199, 1500, 0, true}};
		constexpr FStage Rueworts[]{{201, 202, 30, 5}, {203, 204, 60, 10}, {205, 206, 180, 15}, {207, 208, 3600, 0, true, true}};
		constexpr std::span<const FStage> AllStages[]{Napples, Barometzes, Muggles, Grapes, Mulberries, Rosemiles, Rueworts};

		/** The phozons a tree asks for its second napple and for its third. */
		constexpr int32 ForNapple[]{3, 4};
		constexpr int32 MostNapples = 2;

		/** Where the two places of each are about it; the napple's are two corners of the box its drawing marks. */
		using FBeside = std::array<std::array<float, 2>, 2>;
		constexpr FBeside Beside[]{{}, {{{-52.0f, -130.0f}, {58.0f, -113.0f}}}, {{{-50.0f, -150.0f}, {}}}, {{{-50.0f, -150.0f}, {}}},
			{{{-65.0f, 5.0f}, {75.0f, -20.0f}}}, {}, {{{-10.0f, -100.0f}, {}}}};
		constexpr std::size_t NappleCorners[]{0, 3};

	}

	/** A fruit while it hangs on its tree: struck, it comes off. */
	class FClassicFruit final : public FClassicCharacter
	{
	public:
		enum EDoes : uint8 { IsNone, Hangs };

		FClassicFruit(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicTree& InTree)
			: FClassicCharacter(InWorld, InFlags, FruitBody), Tree(InTree)
		{
			UseArt(World.FindArt(MemoryArt));
			SetLayer(LayerOfTrees);
			SetAnimation(0);
			Owner = &InTree;
		}

	private:
		void Do() override
		{
			bHidden = State() != Hangs;
			bNoShadow = true;
			bGuards = true;
			Stance.bHeavy = true;
		}
		void Struck(FClassicCharacter*) override { Tree.LosesFruit(*this); }

		FClassicTree& Tree;
	};

	FClassicTree::FClassicTree(FClassicWorld& InWorld, const FClassicFlags& InFlags, ESort InSort)
		: FClassicCharacter(InWorld, InFlags, TreeBody), Sort(InSort)
	{
		UseArt(World.FindArt(MemoryArt));
		SetTeam(EClassicTeam::All);
		SetLayer(LayerOfTrees);
		SetState(Sort);
	}

	FClassicTree& FClassicTree::Plant(FClassicWorld& World, const FClassicFlags& Flags, ESort Sort, const FPoint& At)
	{
		auto& Made = static_cast<FClassicTree&>(World.Add(std::make_unique<FClassicTree>(World, Flags, Sort)));
		Made.Place = At;
		const std::size_t Count = Sort == Napple || Sort == Mulberry ? 2 : Sort == Barometz || Sort == Rosemile ? 0 : 1;
		for (std::size_t Which = 0; Which < Count; ++Which)
		{
			Made.Fruits[Which] = static_cast<FClassicFruit*>(&World.AddTo(Made, std::make_unique<FClassicFruit>(World, Flags, Made)));
		}
		return Made;
	}

	bool FClassicTree::IsLastStage() const { return Stage() + 1 == AllStages[Sort].size(); }

	int32 FClassicTree::AskedBy(std::size_t Stages) const
	{
		int32 All = 0;
		for (const FStage& Each : AllStages[Sort].first(Stages)) { All += Each.Phozons; }
		return All;
	}

	int32 FClassicTree::AskedByNapples(int32 Count)
	{
		int32 All = 0;
		for (int32 Number = 0; Number < std::min(Count, MostNapples); ++Number) { All += ForNapple[Number]; }
		return All;
	}

	int32 FClassicTree::AskedNow() const
	{
		const int32 All = AskedBy(AllStages[Sort].size());
		if (Sort != Napple || !AllStages[Sort][Stage()].bBears) { return All; }
		return All + AskedByNapples(Ripened + static_cast<int32>(std::ranges::count_if(Hanging, [](EHangs Each) { return Each != EHangs::Ripe; })));
	}

	void FClassicTree::IsFed()
	{
		Taken = std::max(Taken, AskedNow() + (Sort == Napple ? AskedByNapples(MostNapples) : 0));
	}

	void FClassicTree::TakePhozon(const FPoint&)
	{
		++Taken;
		if (AskedNow() <= Taken) { bDrawsPhozons = false; }
	}

	void FClassicTree::Do()
	{
		bGrips = true;
		Stance.bHeavy = Stance.bUnhurt = true;
		if (!GrowsOn()) { Waits(); }
		if (GrowsOn())
		{
			const uint8 Before = Beat();
			Grows();
			if (Beat() != Before || bGone) { return; }
		}
		if (!(GrowsOn() && IsLastStage()) && Taken < AskedNow()) { bDrawsPhozons = true; }
		ShowsFruits();
		LetsFall();
	}

	void FClassicTree::Bears()
	{
		constexpr std::size_t FirstOfMulberry = 4, SecondOfMulberry = 5;
		switch (Sort)
		{
			case Muggle:
			case Grape:
			case Ruewort: Hanging[0] = EHangs::Ripe; return;
			case Mulberry:
				if (Stage() == FirstOfMulberry) { Hanging[0] = EHangs::Ripe; }
				if (Stage() == SecondOfMulberry) { Hanging[1] = EHangs::Ripe; }
				return;
			default: return;
		}
	}

	bool FClassicTree::IsPicked() const
	{
		const bool bNone = std::ranges::all_of(Hanging, [](EHangs Each) { return Each == EHangs::Nothing; });
		return Sort == Napple ? MostNapples <= Ripened && bNone : Sort != Rosemile && bNone;
	}

	void FClassicTree::Waits()
	{
		const FStage& Now = AllStages[Sort][Stage()];
		bool bShown = true;
		if (BeatBegins())
		{
			Face(1.0f);
			if (Now.bBears) { Bears(); }
		}
		else { bShown = AnimationOver(); }
		if (bShown) { ChangeAnimation(Now.Waits); }
		if ((Now.bStays && IsPicked()) || (bShown && Now.Steps <= BeatSteps() && AskedBy(Stage() + 1) <= Taken))
		{
			EnterBeat(static_cast<uint8>(Beat() + 1));
			return;
		}
		if (Sort == Rosemile) { LetsPhozonsGo(); }
		if (Sort == Napple) { TendsNapples(); }
	}

	void FClassicTree::ShedsAll()
	{
		constexpr EFalls Spoilt[]{EFalls::Nothing, EFalls::Nothing, EFalls::RottenMuggle, EFalls::BadGrape, EFalls::OverripeMulberry, EFalls::Nothing, EFalls::Ruewort};
		if (Spoilt[Sort] == EFalls::Nothing) { return; }
		for (std::size_t Which = 0; Which < Places; ++Which)
		{
			if (Hanging[Which] == EHangs::Nothing) { continue; }
			Hanging[Which] = EHangs::Nothing;
			Falling[Which] = Spoilt[Sort];
		}
	}

	void FClassicTree::Grows()
	{
		constexpr int16 FirstLambs = 0x8E, SecondLambs = 0x90;
		constexpr std::size_t OfTheFirst = 3, OfTheSecond = 4, Drops = 1;
		const FStage& Now = AllStages[Sort][Stage()];
		if (BeatBegins())
		{
			SetAnimation(Now.Grows);
			if (Now.bStays) { ShedsAll(); }
		}
		if (AnimationOver())
		{
			if (IsLastStage()) { bGone = true; }
			else
			{
				// The next stage's waiting begins in this same step.
				EnterBeat(static_cast<uint8>(Beat() + 1));
				Again();
			}
			return;
		}
		if (Sort == Napple) { DropsNapples(); }
		if (Sort != Barometz) { return; }
		if (Stage() == OfTheFirst && Animation() == FirstLambs && KeyBegins(6, Drops)) { Falling[0] = EFalls::Lamb; }
		if (Stage() == OfTheSecond && Animation() == SecondLambs && KeyBegins(9, Drops)) { Falling[1] = EFalls::Lamb; }
	}

	void FClassicTree::TendsNapples()
	{
		constexpr int32 AfterRipe = 90, AfterBud = 60, ForBud = 2;
		if (!IsLastStage() || (UntilNext != 0 && --UntilNext != 0) || MostNapples <= Ripened) { return; }
		const int32 Left = Taken - AskedBy(AllStages[Sort].size());
		const auto Bud = std::ranges::find(Hanging, EHangs::Bud);
		const auto IsFree = [this](std::size_t Which) { return Hanging[Which] == EHangs::Nothing && Falling[Which] == EFalls::Nothing; };
		if (Bud != Hanging.end())
		{
			if (Left < AskedByNapples(Ripened + 1)) { return; }
			*Bud = EHangs::Ripe;
			UntilNext = AfterRipe;
			++Ripened;
			return;
		}
		if ((!IsFree(0) && !IsFree(1)) || Left < AskedByNapples(Ripened) + ForBud) { return; }
		UntilNext = AfterBud;
		Hanging[Pick({IsFree(0) ? 1 : 0, IsFree(1) ? 1 : 0})] = EHangs::Bud;
	}

	void FClassicTree::DropsNapples()
	{
		constexpr int16 Withers = 0x85;
		constexpr std::size_t Drops = 1;
		constexpr std::array<int32, Places> FallAt{10, 20};
		if (!IsLastStage() || Animation() != Withers) { return; }
		for (std::size_t Which = 0; Which < Places; ++Which)
		{
			if (!KeyBegins(FallAt[Which], Drops)) { continue; }
			if (Hanging[Which] == EHangs::Ripe)
			{
				Hanging[Which] = EHangs::Nothing;
				Falling[Which] = EFalls::WitheredNapple;
			}
			else if (Hanging[Which] == EHangs::Bud) { Hanging[Which] = EHangs::Ripe; }
			break;
		}
		if (TrackKey(Drops) <= FallAt[1]) { return; }
		for (std::size_t Which = 0; Which < Places; ++Which)
		{
			if (Hanging[Which] != EHangs::Ripe) { continue; }
			Hanging[Which] = EHangs::Nothing;
			Falling[Which] = EFalls::Napple;
		}
	}

	void FClassicTree::LetsPhozonsGo()
	{
		constexpr int32 Round = 240, First = 60, Second = 120, All = 12;
		constexpr float About = 40.0f, Down = 20.0f;
		constexpr FPoint From{-10.0f, -140.0f};
		const int32 Now = BeatSteps() % Round;
		if (!AllStages[Sort][Stage()].bBears || (Now != First && Now != Second) || All <= Given) { return; }
		if (FClassicPhozon* Phozon = FClassicPhozon::Come(World, Flags, FClassicPhozon::EOf::Fight))
		{
			const float Across = Between(-About, About);
			Phozon->Place = {Across + From[0] + Place[0], Between(-About, Down) + From[1] + Place[1]};
		}
		++Given;
	}

	std::optional<FClassicTree::FPoint> FClassicTree::PlaceOf(std::size_t Which) const
	{
		if (Sort == Napple) { return MarkedPoint(NappleCorners[Which]); }
		return FPoint{Beside[Sort][Which][0] + Place[0], Beside[Sort][Which][1] + Place[1]};
	}

	void FClassicTree::ShowsFruits()
	{
		constexpr int16 NappleRipe = 0x81, NappleBud = 0x7E;
		const bool bBears = AllStages[Sort][Stage()].bBears;
		for (std::size_t Which = 0; Which < Places; ++Which)
		{
			if (Fruits[Which] == nullptr) { continue; }
			FClassicFruit& Fruit = *Fruits[Which];
			// Where the drawing has no place for it, it is not there.
			const std::optional<FPoint> At = bBears && Hanging[Which] != EHangs::Nothing ? PlaceOf(Which) : std::nullopt;
			Fruit.SetState(At ? FClassicFruit::Hangs : FClassicFruit::IsNone);
			if (!At) { continue; }
			if (Sort == Napple) { Fruit.ChangeAnimation(Hanging[Which] == EHangs::Ripe ? NappleRipe : NappleBud); }
			Fruit.Place = *At;
		}
	}

	void FClassicTree::LosesFruit(const FClassicFruit& Which)
	{
		constexpr EFalls Fallen[]{EFalls::Napple, EFalls::Nothing, EFalls::Muggle, EFalls::Grape, EFalls::Mulberry, EFalls::Nothing, EFalls::Ruewort};
		constexpr std::array<int16, Places> MulberryShows{0xBC, 0xBD};
		for (std::size_t At = 0; At < Places; ++At)
		{
			if (Fruits[At] != &Which || Hanging[At] == EHangs::Nothing) { continue; }
			if (Hanging[At] == EHangs::Ripe) { Falling[At] = Fallen[Sort]; }
			else
			{
				Taken = std::max(Taken, AskedBy(AllStages[Sort].size()) + AskedByNapples(Ripened + 1));
				++Ripened;
			}
			Hanging[At] = EHangs::Nothing;
			if (Sort == Mulberry) { ChangeAnimation(MulberryShows[At]); }
		}
	}

	void FClassicTree::LetsFall()
	{
		constexpr uint8 Things[]{0, 0, 1, 2, 3, 4, 5, 6, 7, 8};
		for (std::size_t Which = 0; Which < Places; ++Which)
		{
			const EFalls What = Falling[Which];
			if (What == EFalls::Nothing || Sort == Rosemile) { continue; }
			const FPoint At = PlaceOf(Which).value_or(FPoint{});
			if (What != EFalls::Lamb)
			{
				FClassicItem::Comes(World, Flags, Things[static_cast<std::size_t>(What) - 1], At, Side);
				continue;
			}
			FClassicActor& Lamb = World.Add(MakeClassicSheep(World, Flags));
			Lamb.Place = At;
			Lamb.Face(Which == 0 ? -1.0f : 1.0f);
		}
		Falling = {};
	}

	void FClassicTree::Prepare(bool bHeld)
	{
		FClassicCharacter::Prepare(bHeld);
		// A mulberry's drawing has both its fruits, and the place of each when it is gone.
		constexpr int16 First = 0xBA, Last = 0xBD;
		constexpr uint8 BeforeSecond = 9;
		if (Sort != Mulberry || Animation() < First || Last < Animation()) { return; }
		const bool bFirst = Hanging[0] != EHangs::Nothing, bSecond = Hanging[1] != EHangs::Nothing;
		FSprite& Sprite = Picture.Sprite;
		Sprite.ShowTrack(0, true);
		Sprite.ShowTrack(1, bFirst);
		Sprite.ShowTrack(2, !bFirst);
		Sprite.ShowTrack(3, Beat() < BeforeSecond);
		Sprite.ShowTrack(4, Beat() == BeforeSecond || (BeforeSecond < Beat() && bSecond));
		Sprite.ShowTrack(5, BeforeSecond < Beat() && !bSecond);
	}

	bool FClassicTree::MayPlant(const FClassicWorld& World, const FClassicCarried& Seed)
	{
		constexpr std::ptrdiff_t MostSheep = 10;
		std::ptrdiff_t Trees = 0, Sheep = 0;
		for (const auto& Actor : World.Listed())
		{
			const FClassicCharacter* Who = Actor->AsCharacter();
			if (Who == nullptr) { continue; }
			Trees += Who->IsTree() ? 1 : 0;
			Sheep += Who->AsFoe() != nullptr && Who->AsFoe()->Kind() == ClassicFoeKinds::Sheep ? 1 : 0;
		}
		return Trees < Most && (SortOf(Seed) != Barometz || Sheep < MostSheep);
	}
}

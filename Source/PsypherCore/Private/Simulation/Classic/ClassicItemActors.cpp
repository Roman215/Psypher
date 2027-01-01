#include "Simulation/Classic/ClassicItemActors.h"

#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicShots.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <numbers>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles MemoryArt{"ONMEMORY.MBP", "ONMEMORY.FTP"};
		constexpr FClassicKind ItemBody{.Life = 3, .Firmness = 0, .Unrest = 0}, ChestBody{.Life = 8, .Unrest = 0};
		constexpr uint8 LayerOfItems = 6, LayerOfChests = 4;

		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		/** How much of its fall an item has back as it rebounds, the least of it, and what the ground leaves of its speed. */
		constexpr float Rebounds = 0.6f, LeastRebound = 1.0f, GroundLeaves = 0.5f;
		/** How it rises when it is let fall, and how fast a blow may fling it. */
		constexpr float RisesBy = -20.0f, MostFlung = 20.0f;
		constexpr int32 CalmAtLeast = 10, CalmStruckOut = 30;
		constexpr int32 SoundOfRebound = 0x1E, SoundOfCoin = 0x123;
		constexpr int32 CoinLying = 0x264, CoinFlying = 0x265, OfEachCoin = 3;
		/** The option by which a player's blows fling the items. */
		constexpr int32 ItemsAreStruck = 0x1B0;

		/** A bottle thrown: lying, flying, and from this on the work of the mix in it by its number. */
		enum EBottle : uint8 { BottleLies, BottleFlies, BottleWorks = 7 };
		/** How fast it is tossed, at an angle up of the least and some more by chance; or straight on; and how it turns as it flies. */
		constexpr float TossedAt = 12.0f, StraightAt = 10.0f, TurnsBy = 0.31415927f;
		constexpr uint32 TossedUp = 30;
		/** The mix that scatters coins: of which coin, and the chance of each of ten (in a hundred). */
		constexpr int32 ScattersCoins = 6;
		constexpr uint16 CoinScattered = 0x1C;
		constexpr std::array<uint32, 10> CoinChances{100, 70, 55, 40, 25, 15, 10, 10, 10, 5};
		constexpr float CoinsSpread = 6.0f;
		/** The mixes that leave a mist where they come down, and those that leave a row of bursts: how many more come after the first. */
		constexpr int32 LeavesCurse = 10, LeavesFeeding = 16, LeavesFlames = 13, LeavesPoison = 19;
		constexpr int32 MoreFlames = 20, MorePoison = 15;
		/** The mix that leaves one of her oozes where it comes down. */
		constexpr int32 LeavesOoze = 14;
		/** The burst of a bottle broken, on the ground and in the air. */
		constexpr int32 BurstsDown = 0x240, BurstsUp = 0x241;

		/** The blows a chest takes; how long it stays, by how hard the game is, and once it has been struck. */
		constexpr int32 LifeOfChest = 4, StaysOnceStruck = 180, BlinksFrom = 60, ForGood = -1;
		constexpr std::array<int32, 4> StaysFor{600, 300, 300, 300};
		constexpr float OverTheDead = 50.0f;
		/** How far ahead of her and over her a battle's chest may come, as bits of a draw each. */
		constexpr uint32 AheadOfHer = 0xFF, OverHer = 0xEF;
		constexpr int32 SoundOfChest = 0x127;
		/** The drawings of a chest over one who died. */
		constexpr int32 ChestRests = 0x27F, ChestStruck = 0x280, ChestFalls = 0x281, ChestLands = 0x282, ChestOpens = 0x283, ChestOpen = 0x284;
		/** The drawings of a battle's chest: at rest, shaken (and so broken), falling and landing, broken in the air (with its burst)
		 * and on landing so. */
		constexpr int32 WonRests = 0x274, WonShaken = 0x275, WonShakenOpen = 0x276, WonFalls = 0x277, WonLands = 0x278, WonFallsOpen = 0x279,
			WonBursts = 0x27A, WonLandsOpen = 0x27B;
		constexpr int32 GivenApart = 180;
		/** The spoilt fruits, by their numbers as things, and how each withers. */
		constexpr uint8 FirstSpoilt = 5;
		constexpr std::array<int32, 4> Withers{0xDB, 0xE6, 0xF1, 0xF8};

		/** How a thrown thing strikes, by its kind; how fast it flies, and for how long until it fades. */
		constexpr std::array<FClassicSkill, 3> ThrownSkills{{
			{5, 20, 180, 4, 0, 0, 10.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 15, 1, 1},
			{5, 0, 0, 0, 60, 3, 100.0f, {-5.0f, 0.0f}, {-5.0f, -10.0f}, 15, 1, 0},
			{5, 20, 180, 0, 60, 0x400, 5.0f, {-5.0f, 0.0f}, {-5.0f, -10.0f}, 15, 1, 0}}};
		constexpr FClassicKind ThrownBody{.Life = 100, .Unrest = 0};
		constexpr uint8 LayerOfThrown = 7;
		constexpr float ThrownAt = 10.0f;
		constexpr uint16 FliesFor = 121, FadesFor = 20;
		constexpr uint8 Molar = 0x3A, Bone = 0x45, GrapeCore = 2;
		constexpr FClassicIconFiles MemoryIcon{{"ONMEMORY_ICON.MBS", "ONMEMORY_ICON.FTX"}, 0};
	}

	FClassicItem::FClassicItem(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicCarried& InWhat)
		: FClassicCharacter(InWorld, InFlags, ItemBody), Is(InWhat)
	{
		UseArt(World.FindArt(MemoryArt));
		SetTeam(EClassicTeam::All);
		SetLayer(LayerOfItems);
		if (0 <= Is.Tens())
		{
			Tens.Use(World.FindArt(MemoryArt));
			Tens.Set(Is.Tens());
		}
	}

	FClassicItem& FClassicItem::Lies(FClassicWorld& World, const FClassicFlags& Flags, const FClassicCarried& What, const FPoint& At)
	{
		auto& Made = static_cast<FClassicItem&>(World.Add(std::make_unique<FClassicItem>(World, Flags, What)));
		Made.Order = World.ItemsFallen++;
		Made.Place = At;
		return Made;
	}

	FClassicItem* FClassicItem::LetFall(FClassicWorld& World, const FClassicFlags& Flags, const FClassicActor& By, uint16 Item, int32 Degree)
	{
		const std::optional<FClassicCarried> What = FClassicCarried::Of(Item, Degree);
		if (!What) { return nullptr; }
		FClassicItem& Made = Lies(World, Flags, *What, By.Place);
		Made.Lift(RisesBy);
		KeepTo(World);
		return &Made;
	}

	FClassicItem& FClassicItem::Comes(FClassicWorld& World, const FClassicFlags& Flags, uint8 Thing, const FPoint& At, float Towards)
	{
		auto& Made = static_cast<FClassicItem&>(World.Add(std::make_unique<FClassicItem>(World, Flags, FClassicCarried::OfThing(Thing))));
		Made.Place = At;
		Made.Face(Towards);
		if (0 <= Made.Withering()) { Made.SetAnimation(Made.Withering()); }
		return Made;
	}

	void FClassicItem::AllBecome(FClassicWorld& World, const FClassicFlags& Flags, uint16 Item)
	{
		const std::optional<FClassicCarried> What = FClassicCarried::Of(Item);
		if (!What) { return; }
		// Those made of them are left as they are.
		const std::size_t Before = World.Listed().size();
		for (std::size_t Index = 0; Index < Before; ++Index)
		{
			FClassicItem* Was = World.Listed()[Index]->AsItem();
			if (Was == nullptr || Was->bGone || Was->Holder != nullptr || FindClassicItem(Was->Is.Item)->Kind == ClassicItemKind::Coin) { continue; }
			FClassicItem& Made = Lies(World, Flags, *What, Was->Place);
			Made.Face(1.0f);
			Was->bGone = true;
		}
	}

	FClassicItem& FClassicItem::Mixed(FClassicWorld& World, const FClassicFlags& Flags, const FClassicCarried& What, const FPoint& OnScreen, uint8 ScreenLayer)
	{
		auto& Made = static_cast<FClassicItem&>(World.Add(std::make_unique<FClassicItem>(World, Flags, What)));
		Made.Place = OnScreen;
		Made.Layer = ScreenLayer;
		Made.bHidden = true;
		Made.SetAnimation(What.Drawing());
		return Made;
	}

	void FClassicItem::ComesDown(const FPoint& At, uint8 OnLayer, int32 Phozons)
	{
		Place = At;
		Layer = OnLayer;
		bHidden = false;
		if (0 < Phozons) { LetPhozonsGo(Phozons, Phozons, Place); }
		Order = World.ItemsFallen++;
		KeepTo(World);
	}

	int32 FClassicItem::Withering() const
	{
		const bool bSpoilt = FindClassicItem(Is.Item)->Kind == ClassicItemKind::Thing && FirstSpoilt <= Is.Number && Is.Number < FirstSpoilt + Withers.size();
		return bSpoilt ? Withers[Is.Number - FirstSpoilt] : -1;
	}

	FClassicItem& FClassicItem::PutDown(FClassicWorld& World, const FClassicFlags& Flags, const FClassicCarried& What, const FPoint& At)
	{
		FClassicItem& Made = Lies(World, Flags, What, At);
		// What leaves her hand was seen there, and shows at once: even when it is struck out after its own turn.
		Made.SetAnimation(What.Drawing());
		Made.SetTeam(EClassicTeam::Player);
		KeepTo(World);
		return Made;
	}

	FClassicItem& FClassicItem::HeldUp(FClassicWorld& World, const FClassicFlags& Flags, FClassicActor& By, const FClassicCarried& What)
	{
		FClassicItem& Made = Lies(World, Flags, What, By.Place);
		Made.HeldBy(&By);
		Made.Layer = By.Layer;
		Made.bHidden = true;
		KeepTo(World);
		return Made;
	}

	FClassicItem& FClassicItem::Shown(FClassicWorld& World, const FClassicFlags& Flags, FClassicActor& By, const FClassicCarried& What, const FPoint& At, uint8 ScreenLayer)
	{
		FClassicItem& Made = Lies(World, Flags, What, At);
		Made.HeldBy(&By);
		Made.Layer = ScreenLayer;
		Made.bNoShadow = true;
		return Made;
	}

	FClassicItem& FClassicItem::Given(FClassicWorld& World, const FClassicFlags& Flags, const FClassicCarried& What, const FPoint& At)
	{
		return Lies(World, Flags, What, At);
	}

	void FClassicItem::StruckOut(FClassicWorld& World, const FClassicFlags& Flags, const FClassicCarried& What, const FPoint& At, const FClassicCharacter* By)
	{
		FClassicItem& Made = PutDown(World, Flags, What, At);
		Made.Calm = CalmStruckOut;
		if (By != nullptr) { Made.SideWith(*By); }
	}

	void FClassicItem::KeepTo(FClassicWorld& World)
	{
		std::vector<FClassicItem*> About;
		for (const auto& Actor : World.Listed())
		{
			if (FClassicItem* Each = Actor->AsItem(); Each != nullptr && !Each->bGone && Each->Holder == nullptr) { About.push_back(Each); }
		}
		if (Most < About.size())
		{
			const auto Over = static_cast<std::ptrdiff_t>(About.size() - Most);
			std::ranges::partial_sort(About, About.begin() + Over, {}, &FClassicItem::Order);
			for (FClassicItem* Each : std::span(About).first(static_cast<std::size_t>(Over))) { Each->bGone = true; }
		}
	}

	void FClassicItem::Thrown(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& By, const FClassicCarried& What, const FPoint& At)
	{
		FClassicItem& Made = Lies(World, Flags, What, At);
		Made.SetAnimation(What.Drawing());
		Made.Owner = &By;
		const float Up = static_cast<float>((World.Random.Next() & 3u) + TossedUp) * -std::numbers::pi_v<float> / 180.0f;
		Made.Speed = {Cosf(Up) * TossedAt * By.Side, Sinf(Up) * TossedAt};
		Made.SideWith(By);
		Made.bMayBeTaken = false;
		if (What.How() == EClassicUse::ThrownStraight) { Made.Speed = {By.Side * StraightAt, 0.0f}; }
		Made.Face(By.Side);
		Made.SetState(BottleFlies);
	}

	bool FClassicItem::WorksThrown(int32 Mix)
	{
		return Mix == ScattersCoins || Mix == LeavesCurse || Mix == LeavesFlames || Mix == LeavesFeeding || Mix == LeavesPoison || Mix == LeavesOoze;
	}

	void FClassicItem::Do()
	{
		// It takes its drawing as it first acts: one made while all else stands shows none till then.
		if (Animation() < 0) { SetAnimation(Is.Drawing()); }
		if (Holder != nullptr) { return; }
		if (State() == BottleFlies) { return Flies(); }
		if (BottleWorks <= State()) { return Works(); }
		if (FindClassicItem(Is.Item)->Kind == ClassicItemKind::Coin) { Turns(); }
		else if (Animation() == Withering() && AnimationOver()) { ChangeAnimation(Is.Drawing()); }
		FallsAndRebounds();
	}

	void FClassicItem::Turns()
	{
		if (Landed() && JustStood()) { Sounds(SoundOfCoin); }
		ChangeAnimation(Is.Number * OfEachCoin + (Landed() ? CoinLying : CoinFlying));
	}

	void FClassicItem::FallsAndRebounds()
	{
		Stance.bHarmless = Stance.bPassesThrough = true;
		const float Up = std::fabs(Speed[1]) * Rebounds;
		if (Fall(Gravity, MostFall))
		{
			if (LeastRebound <= Up)
			{
				Sounds(SoundOfRebound);
				SetDown(0.0f);
				Lift(-Up, MostFall);
			}
			else { GoOverTo(EClassicTeam::All); }
		}
		if (Landed()) { SetAcross(std::fabs(Speed[0]) * GroundLeaves); }
		if (0 < Calm)
		{
			--Calm;
			Stance.bUntouched = true;
		}
		IsStruckByPlayers(Word(ItemsAreStruck) != 0);
	}

	void FClassicItem::Flies()
	{
		Stance.bHarmless = Stance.bPassesThrough = true;
		if (Fall(Gravity, MostFall))
		{
			GoOverTo(EClassicTeam::All);
			bMayBeTaken = true;
		}
		Tilt = static_cast<float>(Steps()) * TurnsBy * (Speed[0] <= 0.0f ? -1.0f : 1.0f);
		if (!Landed()) { return; }
		Stop();
		Tilt = 0.0f;
		SetState(static_cast<uint8>(BottleWorks + Is.Mix()));
	}

	void FClassicItem::Works()
	{
		const int32 Mix = State() - BottleWorks;
		if (Mix == LeavesCurse) { FClassicMist::Rise(World, Flags, Owner, FClassicMist::EKind::Curses, Place); }
		else if (Mix == LeavesFeeding) { FClassicMist::Rise(World, Flags, Owner, FClassicMist::EKind::Feeds, Place).Face(Side); }
		else if (Mix == LeavesFlames) { FClassicBursts::Burst(World, Flags, Owner, FClassicBursts::EKind::Flames, Place, Side, MoreFlames); }
		else if (Mix == LeavesPoison) { FClassicBursts::Burst(World, Flags, Owner, FClassicBursts::EKind::Poison, Place, Side, MorePoison); }
		else if (Mix == LeavesOoze)
		{
			if (std::unique_ptr<FClassicFoe> Ooze = MakeClassicFoe(World, Flags, ClassicFoeKinds::Ooze, HerOoze))
			{
				Ooze->Place = Place;
				World.Add(std::move(Ooze));
			}
		}
		else if (Mix == ScattersCoins && Begins())
		{
			int32 Coins = 0;
			for (const uint32 Chance : CoinChances) { Coins += World.Luck.Next() % 100u < Chance ? 1 : 0; }
			for (int32 Coin = 0; Coin < Coins; ++Coin)
			{
				if (FClassicItem* Made = LetFall(World, Flags, *this, CoinScattered, 1))
				{
					Made->Speed[0] = static_cast<float>(Coin) * CoinsSpread / static_cast<float>(Coins) - CoinsSpread * 0.5f;
				}
			}
		}
		Bursts();
	}

	void FClassicItem::Bursts()
	{
		FClassicEffect& Burst = World.Effects.emplace_back();
		Burst.Picture.Use(World.FindArt(MemoryArt));
		Burst.Picture.Set(Landed() ? BurstsDown : BurstsUp);
		Burst.Place = Place;
		Is.IsBitten();
		if (Is.Grade == 0)
		{
			bGone = true;
			return;
		}
		ChangeAnimation(Is.Drawing());
		Tilt = 0.0f;
		SetState(BottleLies);
	}

	void FClassicItem::Struck(FClassicCharacter* By)
	{
		if (Holder != nullptr) { return; }
		const FClassicSkill* With = By != nullptr ? By->Skill() : nullptr;
		Calm = std::max<int32>(CalmAtLeast, With != nullptr ? With->Calm : 0);
		ThrowByBlow(0.5f, 1.0f, false, true, {0.1f, 0.5f});
		Tilt = 0.0f;
		Face(1.0f);
		const float Fast = std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]);
		if (MostFlung < Fast) { Speed = {Speed[0] * (MostFlung / Fast), MostFlung / Fast * Speed[1]}; }
		if (By != nullptr) { SideWith(*By); }
	}

	std::span<FClassicPicture* const> FClassicItem::Over()
	{
		return Tens.Sprite.Set == nullptr ? std::span<FClassicPicture* const>() : std::span(OverIt);
	}

	void FClassicItem::Prepare(bool)
	{
		// Held up, it is where the hand is drawn in this very step: found on the screen, and back from there.
		if (Holder == nullptr) { return; }
		const std::optional<FPoint> Hand = Holder->MarkedPoint();
		if (Hand) { Place = World.OnScreen && World.FromScreen ? World.FromScreen(World.OnScreen(*Hand)) : *Hand; }
	}

	void FClassicItem::ShowOver(bool bHeld)
	{
		if (Tens.Sprite.Set != nullptr) { ShowWith(Tens, {}, bHeld); }
	}

	FClassicThrown::FClassicThrown(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& By, EKind InKind)
		: FClassicCharacter(InWorld, InFlags, ThrownBody), Of(InKind)
	{
		UseArt(World.FindArt(MemoryArt));
		SetIcon(MemoryIcon);
		Owner = &By;
		SetTeam(By.WhoseSide());
		SetLayer(LayerOfThrown);
		bNear = true;
	}

	void FClassicThrown::Throw(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& By, const FClassicCarried& What, const FPoint& At)
	{
		const bool bCore = What.Grade == 0;
		const EKind Kind = What.Number == Molar ? EKind::Breaks : What.Number == Bone || (bCore && GrapeCore < What.Number) ? EKind::Bone : EKind::Core;
		auto& Made = static_cast<FClassicThrown&>(World.Add(std::make_unique<FClassicThrown>(World, Flags, By, Kind)));
		Made.Place = At;
		// Right after the drawing of each thing comes that of it in flight.
		Made.SetAnimation(What.Drawing() + 1);
		Made.Face(By.Side);
	}

	void FClassicThrown::Do()
	{
		enum : uint8 { Flies, Fades = 2 };
		Stance.bPassesThrough = true;
		if (Part() == Flies)
		{
			if (Begins()) { Push(ThrownAt, ThrownAt); }
			StrikeWith(ThrownSkills[static_cast<std::size_t>(Of)]);
			if (Of == EKind::Breaks && (bHit || bHitGuard)) { bGone = true; }
			if (Steps() < FliesFor) { return; }
			Enter(Fades);
		}
		if (Begins()) { SetTint({1.0f, 1.0f, 1.0f, 0.0f}, FadesFor); }
		if (FadesFor <= Steps()) { bGone = true; }
	}

	void FClassicThrown::Struck(FClassicCharacter* By)
	{
		if (By == nullptr) { return; }
		SetTeam(By->WhoseSide());
		const float Fast = std::fabs(Speed[0]);
		Speed[0] = Place[0] <= By->Place[0] ? -Fast : Fast;
	}

	FClassicChest::FClassicChest(FClassicWorld& InWorld, const FClassicFlags& InFlags, EOf InOf)
		: FClassicCharacter(InWorld, InFlags, ChestBody), Of(InOf)
	{
		UseArt(World.FindArt(MemoryArt));
		SetLayer(LayerOfChests);
		HaveLife(LifeOfChest);
		if (Of == EOf::Battle)
		{
			SetAnimation(WonRests);
			Stays = StaysStruck = ForGood;
			return;
		}
		SetAnimation(ChestRests);
		Stays = StaysFor[static_cast<std::size_t>(std::clamp(Word(ClassicWord::Difficulty), 0, 3))];
		StaysStruck = StaysOnceStruck;
	}

	FClassicChest& FClassicChest::Won(FClassicWorld& World, const FClassicFlags& Flags, const FClassicActor& Her)
	{
		auto& Made = static_cast<FClassicChest&>(World.Add(std::make_unique<FClassicChest>(World, Flags, EOf::Battle)));
		const float Ahead = static_cast<float>(World.Random.Next() & AheadOfHer);
		const float Over = static_cast<float>(World.Random.Next() & OverHer);
		Made.Place = {Her.Place[0] + Ahead * Her.Side, Her.Place[1] - Over};
		return Made;
	}

	FClassicChest& FClassicChest::Come(FClassicWorld& World, const FClassicFlags& Flags, const FClassicActor& Dead)
	{
		auto& Made = static_cast<FClassicChest&>(World.Add(std::make_unique<FClassicChest>(World, Flags)));
		Made.Place = {Dead.Place[0], Dead.Place[1] - OverTheDead};
		return Made;
	}

	void FClassicChest::Do()
	{
		if (IsDead()) { Stance.bUnhurt = true; }
		switch (State())
		{
			case Rests: return LiesOrFalls();
			case IsStruck: return Of == EOf::Battle ? IsShaken() : IsThrown();
			case FliesOpen: return Of == EOf::Battle ? IsTossed() : IsThrown();
			case Opens: return GivesAll();
			default: return;
		}
	}

	void FClassicChest::LiesOrFalls()
	{
		enum : uint8 { Lies, Falls };
		enum : uint8 { Sinks, Lands };
		const bool bWon = Of == EOf::Battle;
		if (Part() == Lies)
		{
			if (Landed())
			{
				ChangeAnimation(bWon ? WonRests : ChestRests);
				if (0 < Stays)
				{
					const int32 Before = Stays--;
					bGone = Stays == 0;
					bHidden = Before <= BlinksFrom && (Stays & 2) != 0;
				}
				return;
			}
			Next();
		}
		if (Beat() == Sinks)
		{
			ChangeAnimation(bWon ? WonFalls : ChestFalls);
			if (!Fall(Gravity, MostFall)) { return; }
			EnterBeat(Lands);
		}
		ChangeAnimation(bWon ? WonLands : ChestLands);
		if (AnimationOver()) { Enter(Lies); }
	}

	void FClassicChest::Struck(FClassicCharacter* By)
	{
		if (IsDead()) { return; }
		const FClassicSkill* With = By != nullptr ? By->Skill() : nullptr;
		const bool bAtOnce = With != nullptr && (With->Ways & (FClassicSkill::Throws | FClassicSkill::BreaksGuards)) != 0;
		LifeLeft = bAtOnce ? 0 : LifeLeft - 1;
		// A battle's chest is shaken or tossed by turns of its clock.
		SetState(LifeLeft == 0 || (Of == EOf::Battle && (Steps() & 1) != 0) ? FliesOpen : IsStruck);
		Stays = StaysStruck;
	}

	void FClassicChest::IsShaken()
	{
		enum : uint8 { SetsOut, Slides, SlidesOpen };
		if (!bStands) { ChangeAnimation(WonFalls); }
		(void)Fall(Gravity, MostFall);
		if (Part() == SetsOut)
		{
			Sounds(SoundOfChest);
			ThrowByBlow(1.0f, 0.5f, true, true, {0.1f, 0.2f});
			Enter(IsDead() ? SlidesOpen : Slides);
		}
		const bool bOpens = Part() == SlidesOpen;
		ChangeAnimation(bOpens ? WonShakenOpen : WonShaken);
		if (Slow(0.3f)) { SetState(bOpens ? Opens : Rests); }
	}

	void FClassicChest::IsTossed()
	{
		enum : uint8 { SetsOut, Flies, Lands, FliesBroken, LandsBroken };
		if (Part() == SetsOut)
		{
			Sounds(SoundOfChest);
			ThrowByBlow(0.9f, 0.5f, false, true, {0.1f, 0.2f});
			Enter(IsDead() ? FliesBroken : Flies);
		}
		if (Speed[1] < 0.0f) { Stance.bUntouched = true; }
		if (Part() == Flies)
		{
			if (!bStands) { ChangeAnimation(WonFalls); }
			if (!Fall(Gravity, MostFall)) { return; }
			Next();
		}
		if (Part() == Lands)
		{
			Stop();
			ChangeAnimation(WonLands);
			if (AnimationOver()) { SetState(Rests); }
			return;
		}
		if (Part() == FliesBroken)
		{
			if (Begins())
			{
				FClassicEffect& Burst = World.Effects.emplace_back();
				Burst.Of = this;
				Burst.Picture.Use(World.FindArt(MemoryArt));
				Burst.Picture.Set(WonBursts);
				Burst.Place = Place;
				Burst.bMirrored = Side < 0.0f;
			}
			if (!bStands) { ChangeAnimation(WonFallsOpen); }
			if (!Fall(Gravity, MostFall)) { return; }
			Next();
		}
		Stop();
		ChangeAnimation(WonLandsOpen);
		if (AnimationOver()) { SetState(Opens); }
	}

	void FClassicChest::IsThrown()
	{
		enum : uint8 { SetsOut, Flies, Lands, Breaks };
		enum : uint8 { Rises, Sinks };
		if (Speed[1] < 0.0f) { Stance.bUntouched = true; }
		if (Part() == SetsOut)
		{
			Sounds(SoundOfChest);
			ThrowByBlow(0.9f, 0.7f, false, true, {0.1f, 0.2f});
			Next();
		}
		if (Part() == Flies)
		{
			if (Beat() == Rises)
			{
				ChangeAnimation(ChestStruck);
				if (AnimationOver()) { EnterBeat(Sinks); }
			}
			if (Beat() == Sinks) { ChangeAnimation(ChestFalls); }
			if (Fall(Gravity, MostFall)) { Next(); }
		}
		if (Part() == Lands)
		{
			Stop();
			ChangeAnimation(ChestLands);
			if (AnimationOver())
			{
				if (!IsDead()) { SetState(Rests); }
				else { Next(); }
			}
		}
		if (Part() != Breaks) { return; }
		ChangeAnimation(ChestOpens);
		if (!AnimationOver()) { return; }
		ChangeAnimation(ChestOpen);
		SetState(Opens);
	}

	void FClassicChest::GivesAll()
	{
		Stance.bUntouched = true;
		if (Part() == 0 && Begins())
		{
			int32 Given = 0;
			for (const FHeld& Each : Holds)
			{
				for (int32 Count = 0; Count < Each.Count; ++Count)
				{
					FClassicItem* Item = FClassicItem::LetFall(World, Flags, *this, Each.Item, Each.Degree);
					if (Item == nullptr) { continue; }
					const float Across = static_cast<float>(Given) * 0.5f + 0.5f;
					Item->Speed[0] += (Given & 1) != 0 ? -Across : Across;
					++Given;
				}
			}
		}
		if (GivenApart < Steps()) { Leave(0, 0); }
	}
}

#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <cmath>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/** A beast that does nobody harm, of which no more than ten are about: the oldest goes for another. */
	class FClassicLivestock : public FClassicFoe
	{
	protected:
		FClassicLivestock(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicFoeKind& InKind)
			: FClassicFoe(InWorld, InFlags, InKind)
		{
			constexpr uint8 LayerOfLivestock = 5;
			SetTeam(EClassicTeam::All);
			SetLayer(LayerOfLivestock);
			Press(FallsDown | SlowsDown | SlowsAloft);
			MakesRoom();
		}

		const FClassicLeavings* Leavings() const override { return nullptr; }
		void Reflect() override { ++Age; }
		/** It is gone, and its meat left. */
		void LeavesMeat(uint8 Thing)
		{
			constexpr float Jumps = -15.0f;
			FClassicItem::Comes(World, Flags, Thing, Place, 1.0f).Speed[1] = Jumps;
		}
		void Goes()
		{
			constexpr int32 SoundOfGoing = 0x135;
			Sounds(SoundOfGoing);
			bGone = true;
		}

	private:
		void MakesRoom()
		{
			constexpr int32 Most = 10;
			int32 Count = 0;
			FClassicLivestock* Oldest = nullptr;
			for (const auto& Actor : World.Listed())
			{
				FClassicCharacter* Each = Actor->AsCharacter();
				if (Each == nullptr || Each->AsFoe() == nullptr || Each->AsFoe()->Kind() != Kind()) { continue; }
				auto* Beast = static_cast<FClassicLivestock*>(Each);
				++Count;
				if (Oldest == nullptr || Oldest->Age < Beast->Age) { Oldest = Beast; }
			}
			if (Most <= Count) { Oldest->bGone = true; }
		}

		uint32 Age = 0;
	};

	/** A sheep, as it falls off the tree it grew on: it runs away from whoever is near. */
	class FClassicSheep final : public FClassicLivestock
	{
	public:
		FClassicSheep(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicLivestock(InWorld, InFlags, Livestock[0]) { SetState(FallsOff); }

	private:
		enum EDoes : uint8 { Flees, FallsOff, Stands, Turns, RunsOn, Staggers };
		enum EShows : int16 { Standing = 0x91, Running = 0x92, TurnsRound = 0x93, Tumbling = 0x94 };
		static constexpr uint8 LambChop = 0x19;

		void Choose() override { SetState(Flees); }
		int32 RestsFor() override { return 300; }
		void Struck(FClassicCharacter* By) override { Hurt(By, Staggers, Staggers); }
		void Reflect() override
		{
			FClassicLivestock::Reflect();
			Stance.bHarmless = Stance.bPassesThrough = true;
		}
		bool Carry(uint8 Number) override;
		bool FleesFrom();
		bool Tumbles(bool bStruck);
	};

	bool FClassicSheep::Carry(uint8 Number)
	{
		bool bOver = false;
		switch (Number)
		{
			case Flees: return FleesFrom();
			case FallsOff: return Tumbles(false);
			case Staggers: return Tumbles(true);
			case Stands:
				if (Beat() != 0) { break; }
				if (BeatBegins()) { Play(Standing); }
				else { bOver = AnimationOver(); }
				break;
			case Turns: bOver = TurnsAbout(TurnsRound); break;
			case RunsOn:
				StrikeWith(SheepBlow[0]);
				if (Beat() != 0) { break; }
				if (BeatBegins()) { Restart(Running); }
				if ((Presses() & AnyWay) == WayAhead()) { GoBy(SheepRuns); }
				else { bOver = true; }
				break;
			default: return false;
		}
		MoveBy(SheepRuns);
		return bOver;
	}

	bool FClassicSheep::FleesFrom()
	{
		enum : uint8 { Looks, Faces, Goes, Rests };
		static constexpr uint8 Moves[]{Flees, Turns, RunsOn, Stands};
		constexpr float Near = 600.0f, RunsFor = 1000.0f, Within = 1.0f;
		if (Part() == Looks)
		{
			int32 Left = 0, Right = 0;
			for (const auto& Actor : World.Listed())
			{
				const FClassicCharacter* Each = Actor->AsCharacter();
				if (Each == nullptr || Each == this || (!Each->IsFoes() && !Each->IsPlayers()) || Near <= OffTo(Each->Place[0])) { continue; }
				++(SideOf(Each->Place[0]) <= 0.0f ? Left : Right);
			}
			if (Left == 0 && Right == 0) { Enter(Rests); }
			else
			{
				Goal = {Place[0] + (Pick({Left, Right}) == 0 ? RunsFor : -RunsFor), Place[1]};
				Enter(Faces);
			}
		}
		if (Part() == Faces && Begins()) { Press(WayTo(Goal[0])); }
		if (Part() == Goes)
		{
			if (Begins()) { Hold(WayAhead() | GoesStraight); }
			LetGoOf((Goal[0] <= Place[0] + Within ? GoesRight : 0u) | (Place[0] - Within <= Goal[0] ? GoesLeft : 0u));
		}
		return (Part() == Rests && HasRested()) || Row(Moves);
	}

	bool FClassicSheep::Tumbles(bool bStruck)
	{
		enum : uint8 { IsBlown, Rises, Falls, IsDownAgain };
		static constexpr int16 Shows[]{Tumbling, Tumbling, Tumbling, Tumbling};
		if (Beat() == IsBlown && BeatBegins())
		{
			if (bStruck) { ThrowByBlow(0.4f, 0.4f, false, true, {0.1f, 0.05f}); }
			EnterBeat(bStruck ? Rises : Falls);
		}
		Blown(Shows);
		const bool bOver = Beat() == IsDownAgain;
		if (bOver && IsDead())
		{
			LeavesMeat(LambChop);
			Goes();
		}
		if (!bOver) { Press(KeepsFlying); }
		MoveBy(SheepRuns);
		return bOver;
	}

	/** A hen: a chick at first, that pecks up the seeds that lie about, grows of them, and lays eggs. */
	class FClassicHen final : public FClassicLivestock
	{
	public:
		FClassicHen(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicLivestock(InWorld, InFlags, Livestock[1])
		{
			bOtherWay = true;
			SetState(Rests);
		}

	private:
		enum EIs : uint8 { Chick, Grown, Hen };
		/** The first three are what each has in mind. */
		enum EDoes : uint8 { Rests, SeeksSeeds, SeeksToLay, Stands, Turns, Walks, Runs, GrowsUp, Pecks, Lays, IsStruck };
		enum EShows : int16
		{
			ChickStands = 0x41, ChickGrows = 0x43, GrownStands = 0x44, GrownWalks = 0x45, WalkEnds = 0x46, GrownRuns = 0x47, RunEnds = 0x48,
			GrownTurns = 0x49, GrownPecks = 0x4A, GrownReels = 0x4B, GrownGrows = 0x4D, HenStands = 0x4E, HenPecks = 0x50, HenLays = 0x52,
			HenReels = 0x53, HenWalks = 0x55, HenTurns = 0x56,
		};
		static constexpr uint16 LooksEvery = 30;
		/** The option by which they see also what lies behind them. */
		static constexpr int32 SeesBehind = 0x1AB;

		void Choose() override { SetState(Is); }
		void Struck(FClassicCharacter* By) override { LoseLife(By, IsStruck); }
		bool Carry(uint8 Number) override;
		bool GrowsThen();
		bool SeeksToEat();
		bool SeeksBeforeLaying();
		bool TurnsRound();
		bool GoesOn(bool bRuns);
		bool GrowsNow();
		bool PecksUp();
		bool LaysEgg();
		void Reels();

		/** The nearest seed that lies so far ahead of it, from one place to another (none: null). */
		FClassicItem* SeedWithin(float From, float To) const;
		/** One behind it, which it would have to turn for. */
		bool IsBehind(const FClassicItem& Seed, float Off) const;
		void GoesTo(float X, float Y) { Goal = {X, Y}; }
		/** It lets go as soon as it would come to a stand where it goes. */
		void StopsAt(const FClassicFoeMotion& By);
		int16 Of(int16 AsChick, int16 AsGrown, int16 AsHen) const { return Is == Hen ? AsHen : Is == Grown ? AsGrown : AsChick; }

		EIs Is = Chick;
		int32 Eaten = 0;
	};

	bool FClassicHen::Carry(uint8 Number)
	{
		bool bOver = false;
		switch (Number)
		{
			case Rests: return GrowsThen();
			case SeeksSeeds: return SeeksToEat();
			case SeeksToLay: return SeeksBeforeLaying();
			case Stands:
				if (Beat() != 0) { break; }
				if (BeatBegins()) { Play(Of(ChickStands, GrownStands, HenStands)); }
				else { bOver = AnimationOver(); }
				break;
			case Turns: bOver = TurnsRound(); break;
			case Walks: bOver = GoesOn(false); break;
			case Runs: bOver = GoesOn(true); break;
			case GrowsUp: bOver = GrowsNow(); break;
			case Pecks: bOver = PecksUp(); break;
			case Lays: bOver = LaysEgg(); break;
			case IsStruck: Reels(); break;
			default: return false;
		}
		MoveBy(HenWalksBy);
		return bOver;
	}

	bool FClassicHen::GrowsThen()
	{
		constexpr int32 GrowsAfter = 600;
		if (Part() == 0)
		{
			if (Begins()) { Until = GrowsAfter; }
			if (Steps() < Until)
			{
				Carry(Stands);
				return false;
			}
			Enter(1);
		}
		return Part() == 1 && Carry(GrowsUp);
	}

	FClassicItem* FClassicHen::SeedWithin(float From, float To) const
	{
		const float First = Side * From + Place[0], Last = Side * To + Place[0];
		FClassicItem* Nearest = nullptr;
		float Least = Boundless;
		for (const auto& Actor : World.Listed())
		{
			FClassicItem* Item = Actor->AsItem();
			if (Item == nullptr || !Item->bStands || !Item->What().IsSeed()) { continue; }
			const float X = Item->Place[0], Off = OffTo(X);
			if (Least <= Off || !((First <= X && X <= Last) || (Last <= X && X <= First))) { continue; }
			Nearest = Item;
			Least = Off;
		}
		return Nearest;
	}

	bool FClassicHen::IsBehind(const FClassicItem& Seed, float Off) const
	{
		const float Across = Seed.Place[0] - Place[0];
		return Off <= std::fabs(Across) && Across * Side < 0.0f;
	}

	void FClassicHen::StopsAt(const FClassicFoeMotion& By)
	{
		const float Fast = std::fabs(Speed[0]);
		if (OffTo(Goal[0]) < Fast * (Fast / By.Slows - 1.0f) * 0.5f) { Hold(0); }
	}

	bool FClassicHen::SeeksToEat()
	{
		enum : uint8 { WalksAbout, RunsThere, PecksThere, Grows, Waits, TurnsBack };
		static constexpr uint8 Moves[]{Walks, Runs, Pecks, GrowsUp, Stands, Turns};
		constexpr float Closest = 5.0f, PecksFrom = 45.0f, Sees = 200.0f, Before = 25.0f, Ahead = 100.0f;
		constexpr int32 EnoughToGrow = 3;
		FClassicItem* Seed = nullptr;
		if (Part() == WalksAbout)
		{
			if (Begins())
			{
				Hold(0);
				Seed = SeedWithin(Closest, PecksFrom);
				if (Seed != nullptr) { Enter(PecksThere); }
				else
				{
					Hold(WayAhead());
					GoesTo(Side * Ahead + Place[0], Place[1]);
				}
			}
			if (Part() == WalksAbout && Steps() % LooksEvery == 0)
			{
				Seed = SeedWithin(Closest, Sees);
				if (Seed != nullptr) { Enter(RunsThere); }
				else if (Word(SeesBehind) != 0)
				{
					Seed = SeedWithin(-Sees, Sees);
					if (Seed != nullptr && IsBehind(*Seed, Before))
					{
						Enter(TurnsBack);
						return Row(Moves);
					}
				}
			}
			if (Part() == WalksAbout) { StopsAt(HenWalksBy); }
		}
		if (Part() == RunsThere)
		{
			if (Begins())
			{
				Hold(0);
				if (Seed == nullptr && (Seed = SeedWithin(Closest, PecksFrom)) != nullptr) { Enter(PecksThere); }
				else if (Seed == nullptr && (Seed = SeedWithin(Closest, Sees)) == nullptr) { Enter(Grows); }
				else
				{
					Hold(WayAhead());
					GoesTo(Side * -Before + Seed->Place[0], Seed->Place[1]);
				}
			}
			if (Part() == RunsThere) { StopsAt(HenRunsBy); }
		}
		if (Part() == PecksThere && Begins() && Seed == nullptr && SeedWithin(Closest, PecksFrom) == nullptr) { Enter(Grows); }
		if (Part() == Grows && Begins() && Eaten < EnoughToGrow) { Enter(Waits); }
		if (Part() == Waits && (Is != Grown || HasRested())) { return true; }
		return Row(Moves);
	}

	bool FClassicHen::SeeksBeforeLaying()
	{
		enum : uint8 { WalksAbout, PecksThere, LaysThere, Waits, TurnsBack };
		static constexpr uint8 Moves[]{Walks, Pecks, Lays, Stands, Turns};
		constexpr float Closest = 30.0f, PecksFrom = 70.0f, Sees = 200.0f, Before = 50.0f, Ahead = 600.0f;
		FClassicItem* Seed = nullptr;
		if (Part() == WalksAbout)
		{
			if (Begins())
			{
				Hold(WayAhead());
				GoesTo(Side * Ahead + Place[0], Place[1]);
			}
			if (Steps() % LooksEvery == 0)
			{
				Seed = SeedWithin(Closest, PecksFrom);
				if (Seed != nullptr) { GoesTo(Side * -Before + Seed->Place[0], Seed->Place[1]); }
				else if (Word(SeesBehind) != 0)
				{
					Seed = SeedWithin(-Sees, Sees);
					if (Seed != nullptr && IsBehind(*Seed, Before))
					{
						Enter(TurnsBack);
						return Row(Moves);
					}
				}
			}
			StopsAt(HenWalksBy);
		}
		if (Part() == PecksThere && Begins() && SeedWithin(Closest, PecksFrom) == nullptr) { Enter(LaysThere); }
		if (Part() == LaysThere && Begins() && Eaten < 1) { Enter(Waits); }
		if (Part() == Waits && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicHen::TurnsRound()
	{
		if (Beat() != 0) { return false; }
		if (!BeatBegins()) { return AnimationOver(); }
		Play(Is == Grown ? GrownTurns : HenTurns);
		Face(-Side);
		return false;
	}

	bool FClassicHen::GoesOn(bool bRuns)
	{
		enum : uint8 { SetsOut, GrownBegins, GrownGoes, GrownStops, HenBegins = 10, HenGoes, HenStops };
		constexpr int32 KeyOfWalk = 2, KeyOfRun = 7, KeyOfHen = 3;
		if (Beat() == SetsOut && Is != Chick) { EnterBeat(Is == Hen ? HenBegins : GrownBegins); }
		const bool bAhead = (Presses() & AnyWay) == WayAhead();
		if (Beat() == GrownBegins)
		{
			if (BeatBegins()) { Restart(bRuns ? GrownRuns : GrownWalks); }
			if (KeyBegins(bRuns ? KeyOfRun : KeyOfWalk)) { EnterBeat(GrownGoes); }
		}
		if (Beat() == GrownGoes)
		{
			if (bAhead) { GoBy(bRuns ? HenRunsBy : HenWalksBy); }
			else { EnterBeat(GrownStops); }
		}
		if (Beat() == GrownStops)
		{
			if (BeatBegins()) { Restart(bRuns ? RunEnds : WalkEnds); }
			return AnimationOver();
		}
		if (Beat() == HenBegins)
		{
			if (BeatBegins()) { Restart(HenWalks); }
			if (KeyBegins(KeyOfHen)) { EnterBeat(HenGoes); }
		}
		if (Beat() != HenGoes) { return Beat() == HenStops; }
		if (bAhead) { GoBy(HenWalksBy); }
		else { EnterBeat(HenStops); }
		return !bAhead;
	}

	bool FClassicHen::GrowsNow()
	{
		constexpr uint16 ChickGrown = 16, GrownHen = 111;
		if (Beat() != 0) { return false; }
		if (BeatBegins())
		{
			Play(Of(ChickGrows, GrownGrows, HenPecks));
			return false;
		}
		const bool bOver = AnimationOver();
		if (Animation() == HenPecks && bOver) { Is = Chick; }
		else if (Animation() == GrownGrows && GrownHen <= BeatSteps()) { Is = Hen; }
		else if (Animation() == ChickGrows && ChickGrown <= BeatSteps()) { Is = Grown; }
		if (bOver) { Eaten = 0; }
		return bOver;
	}

	bool FClassicHen::PecksUp()
	{
		constexpr int32 KeyOfGrown = 4, KeyOfHen = 3;
		constexpr float GrownAhead = 25.0f, HenAhead = 50.0f, About = 20.0f;
		if (Beat() != 0) { return false; }
		if (BeatBegins() && Is != Chick) { Restart(Is == Hen ? HenPecks : GrownPecks); }
		if (Is != Chick && KeyBegins(Is == Hen ? KeyOfHen : KeyOfGrown))
		{
			const float Ahead = Is == Hen ? HenAhead : GrownAhead;
			if (FClassicItem* Seed = SeedWithin(Ahead - About, Ahead + About))
			{
				Seed->bGone = true;
				++Eaten;
			}
		}
		return AnimationOver();
	}

	bool FClassicHen::LaysEgg()
	{
		constexpr int32 KeyOfEgg = 2;
		constexpr FPoint Behind{-42.0f, -2.0f};
		if (Beat() != 0) { return false; }
		if (BeatBegins()) { Restart(HenLays); }
		if (KeyBegins(KeyOfEgg))
		{
			FClassicItem::Comes(World, Flags, FClassicCarried::Egg, {Side * Behind[0] + Place[0], Behind[1] + Place[1]}, Side);
			Eaten = 0;
		}
		return AnimationOver();
	}

	void FClassicHen::Reels()
	{
		constexpr uint16 ReelsFor = 30;
		constexpr uint8 Meat = 0x1A;
		if (Beat() != 0) { return; }
		if (BeatBegins()) { Play(Of(ChickStands, GrownReels, HenReels)); }
		if (BeatSteps() < ReelsFor) { return; }
		if (Is == Hen) { LeavesMeat(Meat); }
		Goes();
	}

	std::unique_ptr<FClassicFoe> MakeClassicSheep(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicSheep>(World, Flags); }
	std::unique_ptr<FClassicFoe> MakeClassicHen(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicHen>(World, Flags); }
}

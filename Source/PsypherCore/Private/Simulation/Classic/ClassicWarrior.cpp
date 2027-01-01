#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"

#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	class FClassicWarrior;

	/** A warrior's axe, thrown or fallen from its hand: once down it lies there until the warrior has it back. */
	class FClassicWarriorAxe final : public FClassicFoe
	{
	public:
		FClassicWarriorAxe(FClassicWorld& World, const FClassicFlags& Flags, bool bInThrown) : FClassicFoe(World, Flags, ItsKind), bThrown(bInThrown)
		{
			constexpr uint8 LayerOverGround = 4;
			bOtherWay = bLeavesArea = bHidesLife = true;
			Press(FallsDown);
			SetState(Flies);
			SetLayer(LayerOverGround);
		}
		~FClassicWarriorAxe() override;

		bool Lies() const { return bLies; }
		/** The warrior has it back: it is gone at once; or it goes with who had it. */
		void IsTakenUp() { LeaveAtOnce(0, 0); }
		void GoesToo() { Leave(0, 0); }

		/** Whose it is (nobody's: null). */
		FClassicWarrior* Of = nullptr;

	private:
		enum EState : uint8 { Flies = 0xB };
		enum EShows : int16 { Whirling = 0x22, Lying = 0x24 };
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::WarriorAxe, {100, 100, 10, 60, 13, 0}, {"WARRIOR.MBS", "WARRIOR.FTX"}};

		bool Carry(uint8) override;
		void Choose() override { SetState(Flies); }
		void Struck(FClassicCharacter*) override {}

		bool bThrown;
		bool bLies = false;
	};

	/**
	 * A warrior: it goes up to her and slashes or strikes from above, charges at her, or throws its axe and goes to fetch it; and
	 * it takes its guard, from which it strikes back at who struck there too often. A blow it does not stand through has it let its
	 * axe fall.
	 */
	class FClassicWarrior final : public FClassicFoe
	{
	public:
		FClassicWarrior(FClassicWorld& World, const FClassicFlags& Flags, bool bInHasAxe) : FClassicFoe(World, Flags, Warriors[0]), bHasAxe(bInHasAxe)
		{
			constexpr uint8 LayerOverGround = 4;
			// Its art looks left.
			bOtherWay = true;
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetLayer(LayerOverGround);
		}
		~FClassicWarrior() override
		{
			if (Axe != nullptr) { Axe->Of = nullptr; }
		}

		/** The axe it let go of (it has it, or it is gone: null). */
		FClassicWarriorAxe* Axe = nullptr;

	private:
		enum EPlan : uint8 { Rests, GoesForHer, FetchesAxe, GuardsItself };
		enum EMove : uint8 { Stands = 4, Turns, Goes, StrikesHer, Guards, Staggers, IsThrown };
		/** What it does to her, each from its own time on. */
		enum EWay : int32 { None = -1, FromAbove, Slashes, ThrowsAxe, Charges, Ways };
		enum EBlow : uint8 { FirstSlash = 1, NextSlash, LastSlash, Charge };
		enum EShows : int16
		{
			Idles = 0x00, TurnsRound = 0x03, Walking = 0x05, Halting, Backing, Running, EndsRun, IdlesWithout, RunsOnWithout, TakesGuard, OnGuard, HoldsBlow,
			BacksOnGuard, HaltsOnGuard, LeavesGuard, Slashing, FromAboveOn, Follows, StrikeEnds, Throwing, BendsDown, TakesItUp, FallsBack, FallsAhead,
			Lying, GetsUp, IsFrozen, Reels, Flying, FlyingDead, Landing,
		};
		/** Before it strikes in a way again. */
		static constexpr uint32 AgainFromAbove = 420, AgainThrows = 900, AgainCharges = 300;
		/** Where it reaches her: from above, with its slashes, with the axe thrown low or high; and where its charge has come to her. */
		static constexpr FZone ToStrike{20.0f, -200.0f, 200.0f, 40.0f}, ToSlash{20.0f, -200.0f, 300.0f, 40.0f}, ToThrow{300.0f, -150.0f, 900.0f, 40.0f},
			ToThrowUp{200.0f, -400.0f, 750.0f, -150.0f}, ToCharge{80.0f, -100.0f, 170.0f, 50.0f};

		void Move() override
		{
			if (!bHasAxe) { Stance.bStandsThrough = true; }
			FClassicFoe::Move();
		}
		void Reflect() override
		{
			if (!bHasAxe) { Stance.bHeavy = Stance.bPassesThrough = true; }
			++Clock;
		}
		bool Carry(uint8 Number) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override;
		int32 RestsFor() override;
		void ShowsFrozen() override { Play(IsFrozen); }
		int32 Shown(int32 Animation) const override;

		bool GoForHer();
		bool FetchAxe();
		bool KeepGuard();
		/** The moves. */
		bool GoAlong();
		bool Strike();
		bool HoldGuard();
		bool IsStaggered();
		bool Fly();
		void ThrowAxe();

		bool PressesOnly(uint32 Which) const { return (Presses() & AnyWay) == Which; }
		/** As a part of its plan begins: toward so far beside its axe. */
		void TurnsToAxe(uint8 InPart, float Beside)
		{
			if (Axe != nullptr && Part() == InPart && Begins()) { Press(WayTo(BesideAxe(Beside))); }
		}
		float BesideAxe(float Beside) const { return Beside * Axe->Side + Axe->Place[0]; }
		/** How far it goes until it has come to rest from a run. */
		float Brakes() const
		{
			const float Fast = std::fabs(Speed[0]);
			return Fast * (Fast / WarriorRuns.Slows - 1.0f) * 0.5f;
		}
		/** Its axe, out of its hand. */
		FClassicWarriorAxe& LetsGoOfAxe(bool bThrown, const FPoint& Beside);
		void DropsAxe()
		{
			if (bHasAxe) { LetsGoOfAxe(false, {30.0f, -140.0f}); }
			bHasAxe = false;
		}

		bool bHasAxe;
		/** Struck without a guard to stop it, and on its guard; and how many of these it has shown. */
		int32 TimesStruck = 0;
		int32 TimesStopped = 0;
		int32 TimesShown = 0;
		bool bHasShown = false;
		bool bStruckFromBehind = false;
		int32 Way = FromAbove;
		int32 BacksFrom = 0;
		uint32 Clock = 0;
		std::array<uint32, Ways> NotBefore{AgainFromAbove, 0, AgainThrows, AgainCharges};
	};

	FClassicWarriorAxe::~FClassicWarriorAxe()
	{
		if (Of != nullptr) { Of->Axe = nullptr; }
	}

	bool FClassicWarriorAxe::Carry(uint8 Number)
	{
		enum : uint8 { Begun, IsThrown, Falls, IsDownNow };
		if (Number != Flies) { return false; }
		Stance.bPassesThrough = true;
		StrikeWith(WarriorBlows[0]);
		if (Beat() == Begun && !bLies) { EnterBeat(bThrown ? IsThrown : Falls); }
		if (Beat() == IsThrown || Beat() == Falls)
		{
			if (BeatBegins())
			{
				Restart(Whirling);
				if (Beat() == Falls) { Lift(WarriorAxeFalls.Lifts, WarriorAxeFalls.MostLift); }
			}
			if (Beat() == Falls && Speed[1] < 0.0f) { Stance.bHarmless = true; }
			if (Presses(IsDown)) { EnterBeat(IsDownNow); }
		}
		if (Beat() == IsDownNow && BeatBegins())
		{
			bLies = true;
			Restart(Lying);
			Rest();
		}
		MoveBy(WarriorAxeFalls);
		return false;
	}

	bool FClassicWarrior::Carry(uint8 Number)
	{
		switch (Number)
		{
			case Rests:
			{
				static constexpr uint8 Moves[]{Turns, Stands};
				TurnsToHer(0);
				if (Part() == 1 && HasRested()) { return true; }
				return Row(Moves);
			}
			case GoesForHer: return GoForHer();
			case FetchesAxe: return FetchAxe();
			case GuardsItself: return KeepGuard();
			case Stands:
			{
				bool bOver = false;
				if (Beat() == 0)
				{
					if (BeatBegins()) { Play(Idles); }
					else { bOver = AnimationOver(); }
				}
				MoveBy(WarriorMoves);
				return bOver;
			}
			case Turns:
			{
				const bool bOver = TurnsAbout(TurnsRound);
				MoveBy(WarriorMoves);
				return bOver;
			}
			case Goes: return GoAlong();
			case StrikesHer: return Strike();
			case Guards: return HoldGuard();
			case Staggers: return IsStaggered();
			case IsThrown: return Fly();
			default: return false;
		}
	}

	int32 FClassicWarrior::Shown(int32 Index) const
	{
		if (Index == Flying) { return IsDead() ? FlyingDead : Flying; }
		if (bHasAxe) { return Index; }
		switch (Index)
		{
			case Idles: return 0x02;
			case TurnsRound: return 0x04;
			case Running: return IdlesWithout;
			case EndsRun: return RunsOnWithout;
			default: return Index;
		}
	}

	void FClassicWarrior::Choose()
	{
		/** Of so many: up to its own, less the more it was struck, it goes for her; up to the next it guards itself, else it rests. */
		constexpr int32 GuardsTo = 7, Most = 6, Least = 2;
		if (!bHasAxe) { return SetState(FetchesAxe); }
		static constexpr uint8 InTurn[]{GoesForHer, GuardsItself, Rests};
		const int32 GoesTo = TimesStruck < Most ? GuardsTo - TimesStruck : Least;
		SetState(InTurn[Pick({GoesTo, GuardsTo - GoesTo, 1})]);
	}

	int32 FClassicWarrior::RestsFor()
	{
		constexpr int32 WithoutAxe = 10;
		constexpr float Least = 10.0f, OfThat = 20.0f, ByLife = 30.0f, ByWay = 30.0f, Away = 300.0f;
		if (!bHasAxe) { return WithoutAxe; }
		const auto Drawn = static_cast<float>(static_cast<int32>(Between(0.0f, OfThat) + Least));
		const auto Rested = static_cast<int32>(ShareOfLife() * ByLife + Drawn);
		const float Off = StraightToHer();
		return Off <= Away ? static_cast<int32>(static_cast<float>(Rested) + Off * ByWay / Away) : Rested + static_cast<int32>(ByWay);
	}

	void FClassicWarrior::Struck(FClassicCharacter* By)
	{
		if (bGuards && By != nullptr && SideOf(By->Place[0]) * Side < 0.0f)
		{
			// From behind no guard stops it.
			bStruckFromBehind = true;
			bGuards = false;
		}
		++(bGuards ? TimesStopped : TimesStruck);
		Hurt(By, Staggers, IsThrown);
	}

	bool FClassicWarrior::GoForHer()
	{
		enum : uint8 { TurnsFirst, Decides, ComesNear, TurnsAgain, SetsAbout, RunsAtHer, HasRun, DoesIt, Waits };
		static constexpr uint8 Moves[]{Turns, 0, Goes, Turns, 0, Goes, 0, StrikesHer, Stands};
		constexpr int32 ComesFor = 180, BacksFor = 60, More = 60, Times = 3, RunsFor = 180;
		const auto IsReached = [this] { return FZone::Far <= WhereIn(Way == FromAbove ? ToStrike : ToSlash); };
		TurnsToHer(TurnsFirst);
		if (Part() == Decides)
		{
			const auto Comes = [this](EWay Which) { return NotBefore[Which] <= Clock ? 1 : 0; };
			Way = static_cast<int32>(Pick({Comes(FromAbove), Comes(Slashes), Comes(ThrowsAxe), Comes(Charges)}));
			Enter(Way == ThrowsAxe || (Way != Charges && IsReached()) ? SetsAbout : ComesNear);
		}
		if (Part() == ComesNear)
		{
			if (Begins())
			{
				Until = Draw() % Times * More + (Way == Charges ? BacksFor : ComesFor);
				Hold(Way == Charges ? WayBack() : WayAhead());
			}
			if (Holds())
			{
				bool bStops = Until <= Steps();
				if (bStops && Way != Charges && Pick({1, 1}) != 0) { Way = None; }
				if (Way == FromAbove || Way == Slashes) { bStops = bStops || IsReached(); }
				if (bStops) { Hold(0); }
			}
		}
		TurnsToHer(TurnsAgain);
		if (Part() == SetsAbout)
		{
			switch (Way)
			{
				case FromAbove: Hold(GoesDown); break;
				case Slashes: Hold(0); break;
				case ThrowsAxe: Hold(GoesUp); break;
				case Charges: Hold(WayAhead()); break;
				default: break;
			}
			Enter(Way == None ? Waits : Way == Charges ? RunsAtHer : DoesIt);
		}
		if (Part() == RunsAtHer)
		{
			if (Begins())
			{
				Until = RunsFor;
				Hold(WayAhead() | Strikes);
			}
			else if (Holds())
			{
				const FZone::EWhere Where = WhereIn(ToCharge);
				const bool bThere = FZone::Beyond < Where && Where < FZone::TooNear;
				if (bThere || (HerX() - Place[0]) * Side < 0.0f || Until <= Steps()) { Hold(0); }
			}
		}
		if (Part() == HasRun) { Enter(Waits); }
		if (Part() == Waits && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicWarrior::FetchAxe()
	{
		enum : uint8 { TurnsThere, GoesThere, TurnsToIt, TakesIt, HasDone };
		static constexpr uint8 Moves[]{Turns, Goes, Turns, StrikesHer, Stands};
		constexpr float Before = -70.0f;
		TurnsToAxe(TurnsThere, Before);
		if (Part() == GoesThere)
		{
			if (Begins())
			{
				Hold(0);
				if (Axe == nullptr || !Axe->Lies()) { Enter(HasDone); }
				else
				{
					Hold(WayAhead());
					Goal[0] = BesideAxe(Before);
				}
			}
			if (Holds() && OffTo(Goal[0]) < Brakes()) { Hold(0); }
		}
		TurnsToAxe(TurnsToIt, 0.0f);
		if (Part() == HasDone && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicWarrior::KeepGuard()
	{
		enum : uint8 { TurnsFirst, IsOnGuard, LeavesIt, StrikesBack, Waits };
		static constexpr uint8 Moves[]{Turns, Guards, Stands, StrikesHer, Stands};
		constexpr int32 GuardsFor = 180, More = 60, Times = 5, BacksAfter = 60, BacksMore = 10, BacksTimes = 10, MayStrike = 3, SurelyStrikes = 6;
		TurnsToHer(TurnsFirst);
		if (Part() == IsOnGuard)
		{
			bool bStrikesBack = false;
			if (Begins())
			{
				Until = Draw() % Times * More + GuardsFor;
				BacksFrom = Draw() % BacksTimes * BacksMore + BacksAfter;
				TimesStruck /= 2;
				bStruckFromBehind = false;
			}
			else
			{
				if (std::exchange(bStruckFromBehind, false)) { Until = 0; }
				if (std::exchange(bHasShown, false) && MayStrike <= TimesStopped)
				{
					bStrikesBack = SurelyStrikes <= TimesStopped || Pick({TimesStopped, SurelyStrikes - TimesStopped}) == 0;
					bStrikesBack = bStrikesBack && HasHerIn(ToStrike);
				}
			}
			if (bStrikesBack) { Enter(StrikesBack); }
			else if (Steps() < Until)
			{
				Press(StrikesElse);
				if (BacksFrom <= Steps() && HasHerIn(ToSlash)) { Press(WayBack()); }
			}
		}
		if (Part() == LeavesIt) { Enter(Waits); }
		if (Part() == StrikesBack)
		{
			if (Begins()) { Hold(GoesDown); }
			Stance.bStandsThrough = true;
		}
		if (Part() == Waits && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicWarrior::GoAlong()
	{
		enum : uint8 { Begun, SetsOff, Walks, Halts, BacksOff, Backs, HaltsToo, StartsRun, Runs, StopsRun };
		constexpr int32 OffAtKey = 8, BackAtKey = 5;
		bool bOver = false;
		if (Beat() == Begun)
		{
			if (PressesOnly(WayAhead())) { EnterBeat(!bHasAxe || Presses(Strikes) ? StartsRun : SetsOff); }
			else if (bHasAxe && PressesOnly(WayBack())) { EnterBeat(BacksOff); }
			else { bOver = true; }
		}
		if (Beat() == SetsOff)
		{
			if (BeatBegins()) { Restart(Walking); }
			if (TrackKey() < OffAtKey) { GoBy(WarriorMoves); }
			else { EnterBeat(Walks); }
		}
		if (Beat() == Walks)
		{
			if (PressesOnly(WayAhead())) { GoBy(WarriorMoves); }
			else { EnterBeat(Halts); }
		}
		if (Beat() == BacksOff)
		{
			if (BeatBegins()) { Restart(Backing); }
			if (TrackKey() < BackAtKey) { GoBy(WarriorBacks); }
			else { EnterBeat(Backs); }
		}
		if (Beat() == Backs)
		{
			if (PressesOnly(WayBack())) { GoBy(WarriorBacks); }
			else { EnterBeat(HaltsToo); }
		}
		if (Beat() == Halts || Beat() == HaltsToo)
		{
			if (BeatBegins()) { Restart(Halting); }
			else { bOver = AnimationOver(); }
		}
		if (StartsRun <= Beat())
		{
			if (Beat() == StartsRun)
			{
				if (BeatBegins()) { Restart(Running); }
				if (TrackKey() < OffAtKey) { GoBy(WarriorRuns); }
				else { EnterBeat(Runs); }
			}
			if (Beat() == Runs)
			{
				if (PressesOnly(WayAhead())) { GoBy(WarriorRuns); }
				else { EnterBeat(StopsRun); }
			}
			if (Beat() == StopsRun)
			{
				if (BeatBegins()) { Restart(EndsRun); }
				else { bOver = AnimationOver(); }
				if (bHasAxe && bOver) { NotBefore[Charges] = Clock + AgainCharges; }
			}
			if (bHasAxe) { StrikeWith(WarriorBlows[Charge]); }
		}
		MoveBy(Beat() < BacksOff ? WarriorMoves : Beat() < StartsRun ? WarriorBacks : WarriorRuns);
		return bOver;
	}

	bool FClassicWarrior::Strike()
	{
		enum : uint8 { Begun, IsSlashing, StrikesDown, FollowsOn, ItEnds, IsThrowing, BendsForIt = 7, HasItAgain };
		constexpr int32 FollowsFor = 29, NextFrom = 10, LastFrom = 15, ThrowsAtKey = 6;
		constexpr std::size_t OfBlows = 1;
		bool bOver = false;
		if (Beat() == Begun)
		{
			EnterBeat(!bHasAxe ? BendsForIt : Presses(GoesDown) ? StrikesDown : Presses(GoesUp) ? IsThrowing : IsSlashing);
		}
		if (Beat() == IsSlashing)
		{
			if (BeatBegins()) { Restart(Slashing); }
			else if (AnimationOver())
			{
				EnterBeat(FollowsOn);
				NotBefore[Slashes] = Clock;
			}
			if (Animation() == Slashing)
			{
				Stride(WarriorSlashes, OfBlows);
				const int32 At = TrackKey(OfBlows);
				StrikeWith(WarriorBlows[At < NextFrom ? FirstSlash : At < LastFrom ? NextSlash : LastSlash]);
			}
		}
		if (Beat() == StrikesDown)
		{
			if (BeatBegins()) { Restart(FromAboveOn); }
			else if (AnimationOver())
			{
				EnterBeat(FollowsOn);
				NotBefore[FromAbove] = Clock + AgainFromAbove;
			}
			if (Animation() == FromAboveOn)
			{
				Stride(WarriorStrikes, OfBlows);
				StrikeWith(WarriorBlows[LastSlash]);
			}
		}
		if (Beat() == FollowsOn)
		{
			Play(Follows);
			if (FollowsFor < BeatSteps() && !Presses(Strikes)) { EnterBeat(ItEnds); }
		}
		if (Beat() == ItEnds)
		{
			if (BeatBegins()) { Restart(StrikeEnds); }
			else { bOver = AnimationOver(); }
		}
		if (Beat() == IsThrowing)
		{
			if (BeatBegins()) { Restart(Throwing); }
			else if (AnimationOver())
			{
				bOver = true;
				NotBefore[ThrowsAxe] = Clock + AgainThrows;
			}
			if (Animation() == Throwing && KeyBegins(ThrowsAtKey, OfBlows)) { ThrowAxe(); }
		}
		if (Beat() == BendsForIt)
		{
			if (BeatBegins()) { Restart(BendsDown); }
			else if (AnimationOver()) { EnterBeat(HasItAgain); }
		}
		if (Beat() == HasItAgain)
		{
			if (BeatBegins())
			{
				Restart(TakesItUp);
				if (Axe != nullptr)
				{
					Axe->IsTakenUp();
					std::exchange(Axe, nullptr)->Of = nullptr;
				}
				bHasAxe = true;
			}
			else { bOver = AnimationOver(); }
		}
		MoveBy(WarriorMoves);
		return bOver;
	}

	FClassicWarriorAxe& FClassicWarrior::LetsGoOfAxe(bool bThrown, const FPoint& Beside)
	{
		auto Made = std::make_unique<FClassicWarriorAxe>(World, Flags, bThrown);
		FClassicWarriorAxe& It = *Made;
		It.Of = this;
		Axe = &It;
		It.Face(Side);
		It.Place = {Side * Beside[0] + Place[0], Place[1] + Beside[1]};
		World.Add(std::move(Made));
		return It;
	}

	void FClassicWarrior::ThrowAxe()
	{
		constexpr float Pi = std::numbers::pi_v<float>, About = 150.0f;
		const bool bInReach = HasHerIn(ToThrow) || HasHerIn(ToThrowUp);
		FClassicWarriorAxe& It = LetsGoOfAxe(true, {70.0f, -140.0f});
		FPoint Off = bInReach ? Her()->Place : PlaceIn(ToThrow, Side, Place);
		Off = {Off[0] - It.Place[0], Off[1] - It.Place[1]};
		if (bInReach) { Off[0] = Between(-About, About) + Off[0]; }
		// High up and over, 60 degrees to the way it faces.
		const float Angle = Pi / 2.0f - Side * (Pi * (150.0f / 180.0f));
		const float Fast = LobSpeed(Angle, WarriorAxeFalls.Gravity, Off);
		It.Speed = {Cosf(Angle) * Fast, Sinf(Angle) * Fast};
		bHasAxe = false;
	}

	bool FClassicWarrior::HoldGuard()
	{
		enum : uint8 { Begun, TakesIt, Stays, LeavesIt, BacksOff, Backs, Halts, StopsBlow };
		constexpr int32 BackAtKey = 2;
		bool bOver = false;
		if (Beat() == Begun)
		{
			EnterBeat(TakesIt);
			bHasShown = false;
			TimesShown = TimesStruck = TimesStopped = 0;
		}
		else if (Beat() != LeavesIt && TimesShown < TimesStopped)
		{
			TimesShown = TimesStopped;
			EnterBeat(StopsBlow);
		}
		if (Beat() == TakesIt)
		{
			if (BeatBegins()) { Restart(TakesGuard); }
			else if (AnimationOver()) { EnterBeat(Stays); }
		}
		if (Beat() == Stays)
		{
			Play(OnGuard);
			if (!Presses(StrikesElse)) { EnterBeat(LeavesIt); }
			else if (PressesOnly(WayBack())) { EnterBeat(BacksOff); }
		}
		if (Beat() == LeavesIt)
		{
			if (BeatBegins()) { Restart(LeavesGuard); }
			else { bOver = AnimationOver(); }
		}
		if (Beat() == BacksOff)
		{
			if (BeatBegins()) { Restart(BacksOnGuard); }
			if (TrackKey() < BackAtKey) { GoBy(WarriorBacksOnGuard); }
			else { EnterBeat(Backs); }
		}
		if (Beat() == Backs)
		{
			if (PressesOnly(WayBack()) && Presses(StrikesElse)) { GoBy(WarriorBacksOnGuard); }
			else { EnterBeat(Halts); }
		}
		if (Beat() == Halts)
		{
			if (BeatBegins()) { Restart(HaltsOnGuard); }
			else if (AnimationOver()) { EnterBeat(Stays); }
		}
		if (Beat() == StopsBlow)
		{
			if (BeatBegins()) { Restart(HoldsBlow); }
			else if (AnimationOver())
			{
				EnterBeat(Stays);
				bHasShown = true;
			}
		}
		if (!bOver && Beat() != Begun && Beat() != LeavesIt) { bGuards = true; }
		MoveBy(WarriorMoves);
		return bOver;
	}

	bool FClassicWarrior::IsStaggered()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				FaceStriker();
				Restart(Reels);
				DropsAxe();
				ThrowByBlow(0.7f, 1.0f, true, true, {0.1f, 0.0f});
			}
			else { bOver = AnimationOver(); }
		}
		MoveBy(WarriorMoves);
		return bOver;
	}

	bool FClassicWarrior::Fly()
	{
		enum : uint8 { Begun, IsFlung, IsDownNow = 4, DropsBack, DropsAhead, LiesThere, Rises };
		static constexpr int16 InTurn[]{Flying, Flying, Flying, Landing};
		constexpr int32 LiesFor = 60, Phozons = 3, AtOnce = 2;
		if (Beat() == Begun && BeatBegins())
		{
			FaceStriker();
			DropsAxe();
			const int32 Dead = IsDead() ? 1 : 0;
			const std::size_t Falls = Pick({2, Dead, Dead});
			if (Falls == 0) { ThrowByBlow(1.0f, 1.0f, false, true, {0.2f, 0.1f}); }
			EnterBeat(Falls == 0 ? IsFlung : Falls == 1 ? DropsBack : DropsAhead);
		}
		if (Beat() < IsDownNow)
		{
			if (Blown(InTurn)) { EnterBeat(LiesThere); }
			else if (Beat() < IsDownNow - 1) { Press(KeepsFlying); }
		}
		if (Beat() == DropsBack || Beat() == DropsAhead)
		{
			if (BeatBegins()) { Restart(Beat() == DropsBack ? FallsBack : FallsAhead); }
			else if (AnimationOver()) { EnterBeat(LiesThere); }
		}
		bool bOver = false;
		if (Beat() == LiesThere)
		{
			if (BeatBegins()) { Restart(Lying); }
			if (LiesFor <= BeatSteps())
			{
				if (IsDead())
				{
					if (Axe != nullptr)
					{
						Axe->GoesToo();
						std::exchange(Axe, nullptr)->Of = nullptr;
					}
					Leave(Phozons, AtOnce);
				}
				else { EnterBeat(Rises); }
			}
		}
		if (Beat() == Rises)
		{
			if (BeatBegins()) { Restart(GetsUp); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(WarriorMoves);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicWarrior(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		enum : int32 { WithAxe, WithoutAxe, AxeThrown };
		if (AxeThrown <= Variant) { return std::make_unique<FClassicWarriorAxe>(World, Flags, Variant == AxeThrown); }
		return std::make_unique<FClassicWarrior>(World, Flags, Variant == WithAxe);
	}
}

#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/**
	 * A grizzly: it stands about, backs off, wanders near her or walks up to her, runs at her and swipes, rolls at her and
	 * swipes, leaps on her, or turns away and rears; it eats honey to mend, or sleeps until she comes near.
	 */
	class FClassicGrizzly final : public FClassicFoe
	{
	public:
		FClassicGrizzly(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Grizzlies[0])
		{
			constexpr uint8 LayerOverGround = 4;
			constexpr std::array<float, 4> Shade{250.0f / 255.0f, 0.0f, 100.0f / 255.0f, 1.0f};
			// Its art looks left.
			bOtherWay = true;
			SetLayer(LayerOverGround);
			ShadeIcon(Shade);
		}

	private:
		enum EState : uint8
		{
			StandsAbout, BacksOff, Leaps, RunsAt, IsThrown, Staggers, Lazes, Rears, RollsIn, Wanders, WalksUp, Dies,
			/** Given by another: it does nothing of its own. */
			Still = 0xF0,
		};
		/** Its rows of plans: she is away, or near; after it staggered, and after a blow of its own. */
		enum ERow : uint8 { SheIsAway, SheIsNear, AfterStaggering, AfterBlow };
		enum EShows : int16
		{
			Standing = 0x01, Turning = 0x02, Walking = 0x03, Rearing = 0x04, Swiping = 0x05, Settling = 0x06, LyingDown = 0x07, Sleeping = 0x08,
			Waking = 0x09, Reeling = 0x0A, IsFrozen = 0x0B, Downed = 0x10, Rising = 0x11, FindingHoney = 0x12, EatingHoney = 0x13,
			LickingPaws = 0x14, Curling = 0x16, Rolling = 0x17, Uncurling = 0x18,
		};
		static constexpr float Gravity = 0.7f, MostFall = 32.0f, Slows = 1.0f;

		bool Carry(uint8) override { return false; }
		void Do() override;
		void Struck(FClassicCharacter* By) override
		{
			Hurt(By, Staggers, IsThrown);
			LooksFrom(SheIsNear);
		}
		void ShowsFrozen() override { Play(IsFrozen); }
		void IsToldOfHer() override
		{
			AimsAtHer();
			LooksFrom(SheIsNear);
			SetState(WalksUp);
		}

		void LooksFrom(ERow Row) { Range = static_cast<ERange>(Row); }
		void StandAbout();
		void BackOff();
		void Leap();
		void RunAt();
		void Fly();
		void Stagger();
		void Laze();
		void Rear();
		void RollIn();
		void Wander();
		void WalkUp();

		/** How far it is from her, or from where she was. */
		float OffGoal() const;
		/** Its swipe, and its roll; each true once over. */
		bool Swipes();
		bool Rolls();
	};

	void FClassicGrizzly::Do()
	{
		switch (State())
		{
			case StandsAbout: return StandAbout();
			case BacksOff: return BackOff();
			case Leaps: return Leap();
			case RunsAt: return RunAt();
			case IsThrown: return Fly();
			case Staggers: return Stagger();
			case Lazes: return Laze();
			case Rears: return Rear();
			case RollsIn: return RollIn();
			case Wanders: return Wander();
			case WalksUp: return WalkUp();
			case Dies: return Leave(3, 3);
			case Still: return;
			default: return SetState(StandsAbout);
		}
	}

	float FClassicGrizzly::OffGoal() const { return Her() != nullptr ? OffHer() : std::fabs(Place[0] - Goal[0]); }

	void FClassicGrizzly::StandAbout()
	{
		constexpr float Ahead = 600.0f, Behind = 50.0f;
		constexpr int32 StandsFor = 60;
		Play(Standing);
		LooksFrom(IsWithin(Ahead, Behind) ? SheIsNear : SheIsAway);
		if (StandsFor < Steps()) { Choose(); }
		Fall(Gravity, MostFall);
		Slow(Slows);
	}

	void FClassicGrizzly::BackOff()
	{
		constexpr float BacksBy = 200.0f, TooNear = 200.0f;
		constexpr int32 BacksFor = 60;
		if (Part() == 0)
		{
			if (!Begins()) { return; }
			Goal[0] = Place[0] - Side * BacksBy;
			Enter(1);
		}
		if (!Fall(Gravity, MostFall) || !TurnsToGoal(Turning)) { return; }
		Stance.bPassesThrough = true;
		if (WalksToGoal(Walking, 1.0f, 3.0f)) { Choose(); }
		if (BacksFor < Steps() && OffHer() < TooNear)
		{
			LooksFrom(SheIsNear);
			Choose();
		}
	}

	void FClassicGrizzly::Leap()
	{
		enum : uint8 { Turns, Crouches, Springs, Lands, Settles };
		LooksFrom(SheIsNear);
		if (Part() == Turns && Fall(Gravity, MostFall) && TurnsTo(SideOf(Goal[0]), Turning)) { Enter(Crouches); }
		if (Part() == Crouches)
		{
			Fall(Gravity, MostFall);
			if (Begins())
			{
				Sounds(0x19);
				Push(-12.0f, 12.0f);
				Play(Standing);
			}
			else if (Slow(0.3f)) { Enter(Springs); }
		}
		if (Part() == Springs)
		{
			if (Begins())
			{
				Sounds(0x133);
				Push(8.0f, 8.0f);
				Lift(-13.0f, 13.0f);
				Play(Rearing);
			}
			else if (Fall(1.0f, 16.0f))
			{
				Sounds(0);
				Enter(Lands);
			}
		}
		if (Part() == Lands)
		{
			StrikeWith(GrizzlyLeap[0]);
			Slow(Slows);
			Play(Swiping);
			if (AnimationOver()) { Enter(Settles); }
		}
		if (Part() != Settles) { return; }
		Play(Settling);
		if (AnimationOver()) { NextPlan(AfterBlow); }
	}

	void FClassicGrizzly::RunAt()
	{
		constexpr float SwipesWithin = 601.0f;
		constexpr int32 RunsFor = 0xB4;
		LooksFrom(SheIsNear);
		if (Part() == 0 && Fall(Gravity, MostFall))
		{
			if (Her() == nullptr) { return Choose(); }
			Goal[0] = HerX();
			if (TurnsToGoal(Turning))
			{
				if (OffHer() < SwipesWithin) { Enter(1); }
				else
				{
					Play(Walking);
					Push(2.0f, 6.0f);
					if (RunsFor < Steps())
					{
						LooksFrom(SheIsAway);
						Choose();
					}
				}
			}
		}
		// It swipes all the while, running too.
		if (Swipes()) { NextPlan(AfterBlow); }
	}

	void FClassicGrizzly::Fly()
	{
		static constexpr std::array<int16, 4> Thrown{0x0C, 0x0D, 0x0E, 0x0F};
		if (Part() == 0)
		{
			Play(Thrown[static_cast<std::size_t>(Draw() & 3)]);
			ThrowByBlow(1.0f, 1.0f, false, true);
			if (Life() < 1) { Sounds(0x173); }
			Enter(1);
		}
		if (Part() == 1 && Fall(Gravity, MostFall))
		{
			Play(Downed);
			Slow(Slows);
			if (AnimationOver())
			{
				if (Life() < 1) { return SetState(Dies); }
				Enter(2);
			}
		}
		if (Part() != 2) { return; }
		Slow(Slows);
		Play(Rising);
		if (AnimationOver()) { SetState(StandsAbout); }
	}

	void FClassicGrizzly::Stagger()
	{
		constexpr float StaggerSlows = 0.5f;
		Fall(Gravity, MostFall);
		if (Begins())
		{
			Restart(Reeling);
			ThrowByBlow(1.0f, 1.0f, true, true);
			return;
		}
		Slow(StaggerSlows);
		if (!AnimationOver()) { return; }
		SetAcross(0.0f);
		// Steady, or struck as it struck, it chooses what it does after staggering.
		if (StandsThrough() || StrikesAsFoe()) { NextPlan(AfterStaggering); }
		else { Choose(); }
	}

	void FClassicGrizzly::Laze()
	{
		enum : uint8 { Chooses, FindsHoney, Eats, Licks, LiesDown, Sleeps, Wakes, GetsUp };
		constexpr float WakesWithin = 300.0f, Startles = 4.0f, HoneyMends = 0.8f, SleepMends = 0.05f;
		constexpr int32 MendsEvery = 0x3F;
		Fall(Gravity, MostFall);
		Slow(Slows);
		if (Part() == Chooses) { Enter((Draw() & 1) != 0 ? FindsHoney : LiesDown); }
		if (Part() == FindsHoney)
		{
			Play(FindingHoney);
			if (AnimationOver()) { Enter(Eats); }
		}
		if (Part() == Eats)
		{
			Play(EatingHoney);
			if (AnimationOver())
			{
				Mend(TruncateToInt32(static_cast<float>(MostLife()) * HoneyMends), false);
				Enter(Licks);
			}
		}
		if (Part() == Licks)
		{
			Play(LickingPaws);
			if (AnimationOver()) { Choose(); }
		}
		if (Part() == LiesDown)
		{
			Play(LyingDown);
			if (AnimationOver()) { Enter(Sleeps); }
		}
		if (Part() == Sleeps)
		{
			Slow(Slows);
			Play(Sleeping);
			// She wakes it coming down near it, or going by fast.
			const FClassicCharacter* She = Her();
			if (She != nullptr && OffHer() < WakesWithin && (She->JustStood() || (She->bStands && Startles <= std::fabs(She->Speed[0]))))
			{
				Enter(Wakes);
			}
			if ((Steps() & MendsEvery) == 0) { Mend(TruncateToInt32(static_cast<float>(MostLife()) * SleepMends), false); }
			if (AnimationOver()) { Enter(Wakes); }
		}
		if (Part() == Wakes)
		{
			Play(Waking);
			if (AnimationOver()) { Enter(GetsUp); }
		}
		if (Part() != GetsUp) { return; }
		Play(Rising);
		if (AnimationOver()) { Choose(); }
	}

	void FClassicGrizzly::Rear()
	{
		enum : uint8 { GoesOff, TurnsBack, RearsUp, Paws, Settles };
		constexpr float GoesOffBy = 300.0f;
		constexpr int32 GoesFor = 0xB4;
		LooksFrom(SheIsNear);
		AimsAtHer();
		if (Part() == GoesOff && Fall(Gravity, MostFall) && TurnsAwayFromGoal(Turning))
		{
			Play(Walking);
			Push(1.0f, 6.0f);
			if (GoesOffBy < OffGoal() || GoesFor < Steps()) { Enter(TurnsBack); }
		}
		if (Part() == TurnsBack)
		{
			Slow(Slows);
			if (TurnsToGoal(Turning)) { Enter(RearsUp); }
		}
		if (Part() == RearsUp)
		{
			Play(Rearing);
			if (AnimationOver()) { Enter(Paws); }
		}
		if (Part() == Paws)
		{
			Play(Swiping);
			if (AnimationOver()) { Enter(Settles); }
		}
		if (Part() != Settles) { return; }
		Play(Settling);
		if (AnimationOver()) { NextPlan(AfterBlow); }
	}

	void FClassicGrizzly::RollIn()
	{
		enum : uint8 { Faces, Tumbles, Lashes = 4 };
		constexpr float TooFar = 300.0f;
		AimsAtHer();
		if (TooFar < OffGoal()) { return Choose(); }
		bGuards = true;
		Stance.bPassesThrough = true;
		Fall(Gravity, MostFall);
		if (Part() == Faces)
		{
			Slow(Slows);
			if (TurnsToGoal(Turning)) { Enter(Tumbles); }
		}
		if (Part() == Tumbles && Rolls()) { Enter(Lashes); }
		if (Part() == Lashes && Swipes()) { Choose(); }
	}

	void FClassicGrizzly::Wander()
	{
		static constexpr std::array<int32, 4> Aside{-200, -100, 100, 200};
		constexpr float Arrives = 50.0f;
		constexpr int32 WandersFor = 300;
		if (Part() == 0)
		{
			const int32 From = TruncateToInt32(HerX());
			Goal[0] = static_cast<float>(From + Aside[(static_cast<uint32>(Draw()) + World.Frame) & 3]);
			Goal[1] = static_cast<float>(TruncateToInt32(World.Floors.At(World.Within(Goal[0])).value_or(0.0f)));
			Enter(1);
		}
		if (!Fall(Gravity, MostFall)) { return; }
		if (TurnsTo(SideOf(Goal[0]), Turning))
		{
			Play(Walking);
			Push(1.0f, 3.0f);
		}
		Stance.bPassesThrough = true;
		if (std::fabs(Place[0] - Goal[0]) <= Arrives) { SetState(StandsAbout); }
		if (WandersFor < Steps()) { Enter(0); }
	}

	void FClassicGrizzly::WalkUp()
	{
		constexpr float Ahead = 400.0f, Behind = 100.0f;
		if (!Fall(Gravity, MostFall) || !TurnsToGoal(Turning) || Part() != 0) { return; }
		Stance.bPassesThrough = true;
		Play(Walking);
		Push(1.0f, 6.0f);
		if (!IsWithin(Ahead, Behind)) { return; }
		SetAcross(0.0f);
		LooksFrom(SheIsNear);
		Choose();
	}

	bool FClassicGrizzly::Swipes()
	{
		enum : uint8 { Winds, Lashes, Ends };
		Fall(Gravity, MostFall);
		Slow(Slows);
		if (Beat() == Winds)
		{
			Play(Rearing);
			if (AnimationOver()) { EnterBeat(Lashes); }
		}
		if (Beat() == Lashes)
		{
			// It lunges as the part it swipes in begins, not as the swipe does.
			if (Begins()) { Push(5.0f, 5.0f); }
			StrikeWith(GrizzlySwipe[0]);
			Play(Swiping);
			if (AnimationOver()) { EnterBeat(Ends); }
		}
		if (Beat() != Ends) { return false; }
		Play(Settling);
		return AnimationOver();
	}

	bool FClassicGrizzly::Rolls()
	{
		enum : uint8 { Curls, Goes, Uncurls };
		constexpr int32 RollsThrough = 10, RollsFor = 0x1E;
		Stance.bHeavy = true;
		StandsThroughFor(RollsThrough);
		Fall(Gravity, MostFall);
		if (Beat() == Curls)
		{
			Slow(Slows);
			Play(Curling);
			if (AnimationOver()) { EnterBeat(Goes); }
		}
		if (Beat() == Goes)
		{
			Push(8.0f, 8.0f);
			Play(Rolling);
			if (Landed() && RollsFor < BeatSteps() && AnimationOver()) { EnterBeat(Uncurls); }
		}
		if (Beat() != Uncurls) { return false; }
		Slow(Slows);
		if (BeatBegins()) { Face(-Side); }
		Play(Uncurling);
		return AnimationOver();
	}

	std::unique_ptr<FClassicFoe> MakeClassicGrizzly(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicGrizzly>(World, Flags);
	}
}

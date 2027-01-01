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

	/** A dwarf's bomb: thrown it rebounds until it lies, laid it waits for her; then it bursts. Struck, it flies off at the other side. */
	class FClassicDwarfBomb final : public FClassicFoe
	{
	public:
		enum EState : uint8 { Flies, Lies, IsLaid, Bursts };

		FClassicDwarfBomb(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Dwarfs[1])
		{
			constexpr uint8 LayerOfBombs = 6;
			constexpr std::array<float, 4> Shade{128.0f / 255.0f, 128.0f / 255.0f, 128.0f / 255.0f, 1.0f};
			SetLayer(LayerOfBombs);
			ShadeIcon(Shade);
			// It is anybody's until it is told whose.
			SetMeets(AnyBody, AnyBody);
		}

	private:
		enum EShows : int16 { Rolling = 0x14, Laid = 0x15, Bursting = 2 };
		static constexpr float Gravity = 0.5f, MostFall = 32.0f;

		bool Carry(uint8) override { return false; }
		void Do() override;
		void Struck(FClassicCharacter* By) override;

		void Fly();
		void Lie();
		void WaitForHer();
		void Burst();
	};

	void FClassicDwarfBomb::Do()
	{
		switch (State())
		{
			case Flies: return Fly();
			case Lies: return Lie();
			case IsLaid: return WaitForHer();
			case Bursts: return Burst();
			default: return;
		}
	}

	void FClassicDwarfBomb::Fly()
	{
		constexpr float Rebounds = 0.6f, LeastRebound = 1.0f, KeepsAcross = 0.5f;
		constexpr int32 SoundOfRebound = 0x210;
		Play(Rolling);
		bNear = Stance.bHarmless = true;
		if (Begins()) { return; }
		const float Up = std::fabs(Speed[1]) * Rebounds;
		if (!Fall(Gravity, MostFall)) { return; }
		if (Up < LeastRebound) { return SetState(Lies); }
		SetDown(0.0f);
		Lift(-Up, MostFall);
		SetAcross(std::fabs(Speed[0]) * KeepsAcross);
		Sounds(SoundOfRebound);
	}

	void FClassicDwarfBomb::Lie()
	{
		constexpr float Slows = 1.0f;
		constexpr int32 LiesFor = 15;
		Play(Rolling);
		Stance.bHarmless = true;
		if (Begins()) { SetAcross(0.0f); }
		if (!Fall(Gravity, MostFall)) { return; }
		Slow(Slows);
		if (LiesFor < Steps()) { SetState(Bursts); }
	}

	void FClassicDwarfBomb::WaitForHer()
	{
		constexpr float NearBy = 50.0f;
		constexpr int32 WaitsFor = 360;
		Stance.bHarmless = true;
		SetAcross(0.0f);
		Play(Laid);
		AimsAtHer();
		if ((OffHer() < NearBy && Her()->bStands) || WaitsFor < Steps()) { SetState(Bursts); }
	}

	void FClassicDwarfBomb::Burst()
	{
		constexpr FClassicArtFiles EffectArt{"EFFECT.MBS", "EFFECT.FTX"};
		constexpr FClassicIconFiles EffectIcon{{"EFFECT_ICON.MBS", "EFFECT_ICON.FTX"}, 0};
		constexpr float FallsBy = 0.7f;
		constexpr int32 FlameLasts = 31;
		if (Begins())
		{
			UseArt(World.FindArt(EffectArt));
			SetIcon(EffectIcon);
			Restart(Bursting);
		}
		Fall(FallsBy, MostFall);
		bGrips = Stance.bUnhurt = Stance.bPassesThrough = true;
		StrikeWith(DwarfBlows[Steps() < FlameLasts ? 0 : 1]);
		if (AnimationOver()) { bGone = true; }
	}

	void FClassicDwarfBomb::Struck(FClassicCharacter* By)
	{
		constexpr float Off = 3.0f, MostOff = 5.0f, Up = 10.0f, MostUp = 17.0f;
		constexpr int32 CalmAfter = 30;
		if (By == nullptr) { return; }
		Calm = CalmAfter;
		Stop();
		const float Further = static_cast<float>(Draw() & 3) / 3.0f + Off, Higher = static_cast<float>(Draw() & 7);
		Speed[0] = std::clamp(By->Place[0] < Place[0] ? Further : -Further, -MostOff, MostOff);
		Lift(-Up - Higher, MostUp);
		GoOverTo(By->WhoseSide());
		SetState(Flies);
	}

	/**
	 * A dwarf: it stands about, dozes and wanders until she comes near, and tells those around it then. It throws bombs at her,
	 * from where it is or from the side she looks to, or lays one and runs; blown away it loses the one it holds.
	 */
	class FClassicDwarf final : public FClassicFoe
	{
	public:
		FClassicDwarf(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Dwarfs[0])
		{
			constexpr uint8 LayerOverGround = 4;
			constexpr std::array<float, 4> Shade{200.0f / 255.0f, 200.0f / 255.0f, 230.0f / 255.0f, 1.0f};
			SetLayer(LayerOverGround);
			ShadeIcon(Shade);
		}

		void IsToldOfHer() override
		{
			AimsAtHer();
			Mood = SheIsNear;
			SetState(GoesForHer);
		}

	private:
		enum EState : uint8
		{
			Waits, StandsAbout, IsOnGuard, Dozes, Idles, IdlesElse, Wanders, ThrowsFromBefore, ThrowsThrice, LaysBomb, Staggers, IsThrown,
			Dies, GoesForHer,
			/** Given by another: it does nothing of its own. */
			Still = 0xF0,
		};
		/** Its rows of plans: she is away, or near; and after it staggered or ran. */
		enum EMood : uint8 { SheIsAway, SheIsNear, IsRoused };
		enum EShows : int16
		{
			Standing = 0x01, OnGuard = 0x02, Dozing = 0x03, Waking = 0x04, Idling = 0x05, IdlingElse = 0x06, Walking = 0x07, Halting = 0x08,
			Turning = 0x09, Throwing = 0x0A, Laying = 0x0B, Reeling = 0x0C, BlownOff = 0x0D, BlownDead = 0x0E, Dropping = 0x0F, Landing = 0x10,
			Lying = 0x11, LandingSoftly = 0x12, GettingUp = 0x13, IsFrozen = 0x16,
		};

		bool Carry(uint8) override { return false; }
		void Do() override;
		void Choose() override { NextPlan(Mood); }
		void Struck(FClassicCharacter* By) override { Hurt(By, Staggers, IsThrown); }
		void ShowsFrozen() override { Play(IsFrozen); }

		void Wait();
		void StandAbout();
		void BeOnGuard();
		void Doze();
		void Idle(int32 Animation);
		void Wander();
		void ThrowFromBefore();
		void ThrowThrice();
		void LayBomb();
		void Stagger();
		void Fly();
		void GoForHer();

		void ChooseAs(EMood In)
		{
			Mood = In;
			Choose();
		}
		bool FallsDown() { return Fall(0.7f, 32.0f); }
		bool StandsStill() { return Slow(0.5f); }
		/** She is where it would do something about her. */
		bool SeesHer() const { return IsWithin(400.0f, 100.0f); }
		/** Whoever is near and hears of her goes for her too. */
		void TellsOthers();
		/** One of its bombs so far beside it, as it looks to the right. */
		std::unique_ptr<FClassicDwarfBomb> MakeBomb(const FPoint& Beside);
		/** A bomb thrown, and one laid; each true once over. */
		bool ThrowsOne();
		bool LaysOne();

		EMood Mood = SheIsAway;
	};

	void FClassicDwarf::Do()
	{
		switch (State())
		{
			case Waits: return Wait();
			case IsOnGuard: return BeOnGuard();
			case Dozes: return Doze();
			case Idles: return Idle(Idling);
			case IdlesElse: return Idle(IdlingElse);
			case Wanders: return Wander();
			case ThrowsFromBefore: return ThrowFromBefore();
			case ThrowsThrice: return ThrowThrice();
			case LaysBomb: return LayBomb();
			case Staggers: return Stagger();
			case IsThrown: return Fly();
			case Dies: return Leave(1, 1);
			case GoesForHer: return GoForHer();
			case Still: return;
			default: return StandAbout();
		}
	}

	void FClassicDwarf::Wait()
	{
		constexpr float SeesAhead = 400.0f, SeesBehind = 150.0f;
		constexpr int32 SeesNoneFor = 60;
		if (Begins())
		{
			AimsAtHer();
			Play(Standing);
		}
		if (SeesNoneFor < Steps() && IsWithin(SeesAhead, SeesBehind))
		{
			AimsAtHer();
			TellsOthers();
			ChooseAs(SheIsNear);
		}
		FallsDown();
		StandsStill();
	}

	void FClassicDwarf::TellsOthers()
	{
		constexpr float Hears = 300.0f;
		for (const auto& Actor : World.Listed())
		{
			const FClassicCharacter* const Each = Actor->AsCharacter();
			if (Each == nullptr || Each == this || Each->bGone || Each->AsFoe() == nullptr) { continue; }
			// Across the area's end nobody hears it.
			if (std::fabs(Each->Place[0] - Place[0]) < Hears) { static_cast<FClassicFoe&>(*Actor).IsToldOfHer(); }
		}
	}

	void FClassicDwarf::StandAbout()
	{
		/** Of so many, each up to its own: dozes, idles so or so, or goes on by its plans. */
		constexpr int32 All = 0x7F, DozesTo = 10, IdlesTo = 20, IdlesElseTo = 30, StandsFor = 180;
		FallsDown();
		StandsStill();
		if (SeesHer()) { return ChooseAs(SheIsNear); }
		if (Begins()) { Restart(Standing); }
		if (Steps() <= StandsFor) { return; }
		const int32 Drawn = Draw() & All;
		if (Drawn < DozesTo) { return SetState(Dozes); }
		if (Drawn < IdlesTo) { return SetState(Idles); }
		if (Drawn < IdlesElseTo) { return SetState(IdlesElse); }
		Choose();
	}

	void FClassicDwarf::BeOnGuard()
	{
		enum : uint8 { Turns, Watches };
		constexpr int32 WatchesFor = 60;
		FallsDown();
		StandsStill();
		AimsAtHer();
		if (Part() == Turns && TurnsToGoal(Turning)) { Enter(Watches); }
		if (Part() != Watches) { return; }
		if (Begins()) { Restart(OnGuard); }
		if (Steps() < WatchesFor) { return; }
		if (SeesHer()) { ChooseAs(SheIsNear); }
		else if (AnimationOver()) { ChooseAs(SheIsAway); }
	}

	void FClassicDwarf::Doze()
	{
		enum : uint8 { Sleeps, Wakes };
		constexpr float HearsAhead = 200.0f, Mends = 0.1f;
		constexpr int32 MendsAfter = 150, MendsEvery = 60, SleepsFor = 300;
		FallsDown();
		StandsStill();
		if (Part() == Sleeps)
		{
			if (Begins()) { Restart(Dozing); }
			if (IsWithin(HearsAhead, 0.0f))
			{
				Mood = SheIsNear;
				Enter(Wakes);
			}
			else if (MendsAfter < Steps())
			{
				if (Steps() % MendsEvery == 0) { Mend(std::max(TruncateToInt32(static_cast<float>(MostLife()) * Mends), 1), false); }
				if (SleepsFor < Steps() && AnimationOver())
				{
					Mood = SheIsAway;
					Enter(Wakes);
				}
			}
		}
		if (Part() != Wakes) { return; }
		Play(Waking);
		if (AnimationOver()) { Choose(); }
	}

	void FClassicDwarf::Idle(int32 Animation)
	{
		FallsDown();
		StandsStill();
		if (Begins()) { Restart(Animation); }
		if (AnimationOver()) { Choose(); }
	}

	void FClassicDwarf::Wander()
	{
		enum : uint8 { Decides, Turns, Goes, Halts };
		constexpr float Quicker = 0.3f, Fastest = 4.0f, Slower = 0.05f;
		FallsDown();
		if (Part() == Decides)
		{
			// A little way or a long one.
			const float Off = static_cast<float>((Draw() & 0x200) | 100);
			Goal[0] = ((Draw() & 1) != 0 ? -Off : Off) + Place[0];
			Enter(SideOf(Goal[0]) != Side ? Turns : Goes);
		}
		if (Part() == Turns && TurnsTo(SideOf(Goal[0]), Turning)) { Enter(Goes); }
		if (Part() == Goes)
		{
			Play(Walking);
			if (SeesHer()) { return ChooseAs(SheIsNear); }
			Mood = SheIsAway;
			if (WalksToGoal(Walking, Quicker, Fastest)) { Enter(Halts); }
		}
		if (Part() != Halts) { return; }
		Slow(Slower);
		Play(Halting);
		if (AnimationOver()) { SetState(StandsAbout); }
	}

	void FClassicDwarf::ThrowFromBefore()
	{
		enum : uint8 { Goes, Throws };
		constexpr float BeforeHer = 400.0f, Quicker = 0.3f, Fastest = 8.0f;
		constexpr int32 GoesFor = 90;
		FallsDown();
		if (Part() == Goes)
		{
			if (Begins())
			{
				AimsAtHer();
				if (Her() != nullptr)
				{
					const int32 About = (Draw() & 0x7F) - 0x40;
					Goal[0] = static_cast<float>(About + TruncateToInt32(Her()->Side * BeforeHer + Her()->Place[0]));
				}
			}
			if (!TurnsTo(SideOf(Goal[0]), Turning)) { StandsStill(); }
			else if (GoesFor <= Steps() || WalksToGoal(Walking, Quicker, Fastest)) { Enter(Throws); }
		}
		if (Part() != Throws) { return; }
		AimsAtHer();
		StandsStill();
		if (TurnsToGoal(Turning) && ThrowsOne()) { Choose(); }
	}

	void FClassicDwarf::ThrowThrice()
	{
		enum : uint8 { Turns, First, Last = 3 };
		if (Part() == Turns)
		{
			AimsAtHer();
			FallsDown();
			StandsStill();
			if (TurnsToGoal(Turning))
			{
				SetAcross(0.0f);
				Enter(First);
			}
		}
		for (uint8 Number = First; Number <= Last; ++Number)
		{
			if (Part() != Number || !ThrowsOne() || !TurnsToGoal(Turning)) { continue; }
			if (Number == Last) { return Choose(); }
			Next();
		}
	}

	void FClassicDwarf::LayBomb()
	{
		enum : uint8 { Lays, RunsOff, Halts };
		constexpr float Quicker = 0.3f, Fastest = 8.0f, Slower = 0.05f;
		constexpr int32 RunsFor = 60;
		FallsDown();
		if (Part() == Lays)
		{
			StandsStill();
			if (LaysOne()) { Enter(RunsOff); }
		}
		if (Part() == RunsOff)
		{
			AimsAtHer();
			if (TurnsAwayFromGoal(Turning))
			{
				Play(Walking);
				Push(Quicker, Fastest);
				if (RunsFor < Steps()) { Enter(Halts); }
			}
			else { StandsStill(); }
		}
		if (Part() != Halts) { return; }
		if (Begins()) { Play(Halting); }
		Slow(Slower);
		if (AnimationOver()) { NextPlan(IsRoused); }
	}

	void FClassicDwarf::GoForHer()
	{
		enum : uint8 { Runs, Arrives };
		if (!FallsDown() || !TurnsToGoal(Turning)) { return; }
		if (Part() == Runs)
		{
			Play(Walking);
			Push(1.0f, 6.0f);
			if (SeesHer()) { Enter(Arrives); }
		}
		if (Part() != Arrives) { return; }
		Slow(0.01f);
		Play(Walking);
		if (!AnimationOver()) { return; }
		SetAcross(0.0f);
		ChooseAs(SheIsNear);
	}

	std::unique_ptr<FClassicDwarfBomb> FClassicDwarf::MakeBomb(const FPoint& Beside)
	{
		auto Made = std::make_unique<FClassicDwarfBomb>(World, Flags);
		Made->Owner = this;
		Made->Face(Side);
		Made->Place = {Side * Beside[0] + Place[0], Beside[1] + Place[1]};
		return Made;
	}

	bool FClassicDwarf::ThrowsOne()
	{
		constexpr int32 LetsGoAt = 32;
		if (BeatBegins())
		{
			CountBeatAnew();
			Restart(Throwing);
		}
		if (BeatSteps() == LetsGoAt)
		{
			auto Bomb = MakeBomb({61.0f, -88.0f});
			Bomb->GoOverTo(WhoseSide());
			const float Ahead = static_cast<float>((Draw() & 1) | 4);
			Bomb->Throw(Ahead, -10.0f - static_cast<float>(Draw() & 7));
			World.Add(std::move(Bomb));
		}
		return AnimationOver();
	}

	bool FClassicDwarf::LaysOne()
	{
		constexpr int32 LetsGoAt = 273;
		if (BeatBegins())
		{
			SetAcross(0.0f);
			Restart(Laying);
			CountAnew();
		}
		if (BeatSteps() == LetsGoAt)
		{
			auto Bomb = MakeBomb({39.0f, 5.0f});
			Bomb->GoOverTo(WhoseSide());
			Bomb->SetState(FClassicDwarfBomb::IsLaid);
			World.Add(std::move(Bomb));
		}
		return AnimationOver();
	}

	void FClassicDwarf::Stagger()
	{
		if (Begins()) { ThrowByBlow(1.0f, 1.0f, true, true, {0.1f, 0.1f}); }
		StandsStill();
		Play(Reeling);
		if (AnimationOver()) { NextPlan(IsRoused); }
	}

	void FClassicDwarf::Fly()
	{
		enum : uint8 { IsBlown, Drops, Lies, Lands, GetsUp, HasLanded, LandsSoftly };
		constexpr int32 LosesBombAt = 6, LiesFor = 60;
		// Each time it lands it is to rebound; but its speed is gone by then.
		if (Part() == IsBlown)
		{
			if (Begins())
			{
				ThrowByBlow(1.0f, 1.0f, false, true, {0.1f, 0.1f});
				Play(IsDead() ? BlownDead : BlownOff);
			}
			else if (FallsDown()) { Enter(HasLanded); }
			if (Steps() == LosesBombAt)
			{
				auto Bomb = MakeBomb({32.0f, -47.0f});
				const float Ahead = static_cast<float>(Draw() & 3);
				Bomb->Throw(Ahead, -7.0f - static_cast<float>(Draw() & 3));
				Bomb->SetState(FClassicDwarfBomb::Flies);
				World.Add(std::move(Bomb));
			}
			if (AnimationOver()) { Enter(Drops); }
		}
		if (Part() == Drops)
		{
			Play(Dropping);
			if (FallsDown()) { Enter(HasLanded); }
		}
		if (Part() == HasLanded) { Enter(World.Luck.Next() % 100 < 10 && !IsDead() ? LandsSoftly : Lands); }
		if (Part() == LandsSoftly)
		{
			StandsStill();
			if (Begins()) { Play(LandingSoftly); }
			else if (AnimationOver()) { return Choose(); }
		}
		if (Part() == Lands)
		{
			StandsStill();
			if (Begins()) { Play(Landing); }
			else
			{
				FallsDown();
				if (AnimationOver()) { Enter(Lies); }
			}
		}
		if (Part() == Lies)
		{
			StandsStill();
			if (Begins()) { Play(Lying); }
			if (FallsDown() && LiesFor < Steps())
			{
				if (IsDead()) { return SetState(Dies); }
				Enter(GetsUp);
			}
		}
		if (Part() != GetsUp) { return; }
		SetAcross(0.0f);
		Play(GettingUp);
		if (AnimationOver()) { Choose(); }
	}

	std::unique_ptr<FClassicFoe> MakeClassicDwarf(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicDwarf>(World, Flags); }
}

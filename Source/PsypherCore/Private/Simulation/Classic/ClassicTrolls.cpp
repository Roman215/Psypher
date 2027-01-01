#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <span>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr float BlueOfIcon = 200.0f / 255.0f;
		constexpr float LongWay = 1e6f;
	}

	/**
	 * A troll: it hides in the ground until she is near, beats down on her, throws a ball, leaps by, and dives to come up
	 * on her other side. With little life left it walks away from her.
	 */
	class FClassicTroll final : public FClassicFoe
	{
	public:
		FClassicTroll(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Trolls[0])
		{
			constexpr uint8 LayerOverGround = 4;
			// Its art looks left.
			bOtherWay = true;
			ShadeIcon({1.0f, 1.0f, BlueOfIcon, 1.0f});
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetState(HidesBelow);
			SetLayer(LayerOverGround);
		}

	private:
		enum EPlan : uint8 { StandsAbout, WalksUp, Dives, WalksOff, Flees };
		enum EMove : uint8
		{
			HidesBelow = 0x11, Idles, LooksRound, GoesBelow, ComesUpBeyond, ComesUpFarther, Turns, LeapsAhead, Walks, LeapsBack, BeatsDown, BeatsWide, ThrowsBall,
			Staggers, IsThrown,
		};
		/** What it draws its next plan by: how far she is, and after a blow. */
		enum EPlansWhen : uint8 { SheIsMiddling, SheIsNear, AfterBlows, SheIsFar };
		/** A plan by its moves, as bits by their number: when it aims anew at her, when it holds the button to her or away from her, and when
		 * it goes on after a time (and rests for that step). */
		struct FCourse
		{
			std::array<uint8, 12> Moves;
			std::size_t Count;
			uint32 ToHer = 0, AwayFromHer = 0, Timed = 0;
			int32 Within = 0;
			bool bRests = false;
		};
		static const std::array<FCourse, 14> Courses;
		static constexpr float Near = 500.0f, Middling = 1000.0f;

		bool Carry(uint8 Number) override;
		void Choose() override
		{
			ChooseFrom(IsWithin(Near, Near) ? SheIsNear : IsWithin(Middling, Middling) ? SheIsMiddling : SheIsFar);
		}
		void Struck(FClassicCharacter* By) override { Hurt(By, Staggers, IsThrown); }
		void ShowsFrozen() override { Play(0x12); }

		void ChooseFrom(EPlansWhen When) { NextPlan(When); }
		bool Takes(const FCourse& Course);
		bool IsHidden();
		/** Into the ground, and out of it elsewhere. */
		bool DivesUnder(bool bFarther);
		bool TurnsAsPressed();
		bool GoesAsPressed();
		bool Leaps();
		bool HopsBack();
		bool Beats(bool bWide);
		bool LetsBallGo();
		bool IsStaggered();
		bool IsBlownDown();
	};

	const std::array<FClassicTroll::FCourse, 14> FClassicTroll::Courses{{
		{{Turns, Walks, Turns, LeapsAhead, Turns, Walks}, 6, 0, 0x3F, 0x2A, 0x78, true},
		{{Turns, Walks, Turns, Turns, Walks}, 5, 0x04, 0x13, 0x02, 0x78, true},
		{{Turns, Walks, Turns, ThrowsBall, Turns, ThrowsBall}, 6, 0x14, 0x01, 0x02, 0x78},
		{{Turns, LeapsBack, ThrowsBall, Turns, ThrowsBall}, 5, 0x09},
		{{Turns, ThrowsBall, Turns, BeatsDown, Turns, ThrowsBall}, 6, 0x15},
		{{Turns, Walks, BeatsWide, Turns, Walks, BeatsDown, Turns, Walks, ThrowsBall}, 9, 0x49, 0, 0x92, 0x3C},
		{{Turns, Walks, Turns, ThrowsBall, BeatsDown}, 5, 0x04, 0x01, 0x02, 0x3C},
		{{Turns, BeatsDown, Turns, LeapsAhead, BeatsDown, Turns, LeapsAhead, Turns, ThrowsBall}, 9, 0x85, 0x20},
		{{Turns, ThrowsBall, Turns, ThrowsBall}, 4, 0x09},
		{{Turns, Walks, BeatsDown, Turns, Walks, BeatsWide, BeatsDown}, 7, 0x09, 0, 0x12, 0x3C},
		{{Turns, BeatsDown, Turns, ComesUpBeyond, ThrowsBall}, 5, 0x05},
		{{Turns, Walks, BeatsWide, Turns, Walks, BeatsWide, LooksRound, Turns, Walks, ComesUpBeyond, BeatsWide, LooksRound}, 12, 0x89, 0, 0x112, 0x1E},
		{{Turns, LeapsAhead, BeatsWide, Turns, LeapsAhead, BeatsDown}, 6, 0x09, 0, 0x12, 0x14},
		{{Turns, ComesUpFarther, ThrowsBall}, 3, 0x01},
	}};

	bool FClassicTroll::Takes(const FCourse& Course)
	{
		if ((Course.Timed >> Part() & 1) != 0 && Course.Within < Steps())
		{
			Next();
			if (Course.bRests) { return false; }
		}
		if (Begins())
		{
			const uint32 To = WayTo(HerX());
			if ((Course.ToHer >> Part() & 1) != 0) { Hold(To); }
			if ((Course.AwayFromHer >> Part() & 1) != 0) { Hold(To == GoesLeft ? GoesRight : GoesLeft); }
		}
		return Row(std::span(Course.Moves).first(Course.Count));
	}

	bool FClassicTroll::Carry(uint8 Number)
	{
		constexpr int32 BackOnceIn = 3;
		switch (Number)
		{
			case StandsAbout:
			{
				static constexpr uint8 Moves[]{Idles, Turns, LooksRound};
				if (Part() != 1) { Hold(0); }
				else if (Begins() && Draw() % BackOnceIn == 0) { Hold(WayBack()); }
				return Row(Moves);
			}
			case WalksUp:
			{
				static constexpr uint8 Moves[]{Idles, Turns, Walks};
				constexpr int32 WalksFor = 0x77;
				if (Part() == 1 && Begins() && Draw() % BackOnceIn == 0) { Hold(WayBack()); }
				if (Part() == 2)
				{
					if (WalksFor < Steps()) { return true; }
					if (Begins()) { Hold(WayAhead()); }
				}
				return Row(Moves);
			}
			case Dives:
			{
				static constexpr uint8 Moves[]{Idles, Idles, GoesBelow};
				if (Part() == 2 && Begins() && IsWithin(Near, Near)) { return true; }
				return Row(Moves);
			}
			case HidesBelow: return IsHidden();
			case Idles:
				MoveBy(TrollStands);
				return PlaysOut({0, 0});
			case LooksRound:
				MoveBy(TrollStands);
				return PlaysOut({1});
			case GoesBelow:
				MoveBy(TrollStands);
				if (!PlaysOut({0x14})) { return false; }
				SetState(HidesBelow);
				return Carry(HidesBelow);
			case ComesUpBeyond: return DivesUnder(false);
			case ComesUpFarther: return DivesUnder(true);
			case Turns: return TurnsAsPressed();
			case LeapsAhead: return Leaps();
			case Walks: return GoesAsPressed();
			case LeapsBack: return HopsBack();
			case BeatsDown: return Beats(false);
			case BeatsWide: return Beats(true);
			case ThrowsBall: return LetsBallGo();
			case Staggers: return IsStaggered();
			case IsThrown: return IsBlownDown();
			default: return WalksOff <= Number && Number - WalksOff < static_cast<int32>(Courses.size()) && Takes(Courses[Number - WalksOff]);
		}
	}

	bool FClassicTroll::IsHidden()
	{
		enum : uint8 { Waits, ComesUp, IsUp };
		constexpr int32 MendsEvery = 60, WaitsFor = 0xB4, Strides = 6;
		constexpr float Mends = 0.03f, Stride = 70.0f;
		bGrips = true;
		MoveBy(TrollStands);
		if (Steps() % MendsEvery == 0) { Mend(std::max(static_cast<int32>(static_cast<float>(MostLife()) * Mends), 1), false); }
		if (Beat() == Waits)
		{
			if (BeatBegins())
			{
				bHidden = true;
				ShadeIcon({1.0f, 1.0f, BlueOfIcon, 0.0f});
			}
			if (IsWithin(Near, Near)) { EnterBeat(ComesUp); }
			else if (WaitsFor < BeatSteps())
			{
				const float Goes = static_cast<float>(Draw() % Strides);
				Place[0] += SideOf(HerX()) * Goes * Stride;
			}
		}
		if (Beat() == ComesUp)
		{
			Face(SideOf(HerX()));
			bHidden = false;
			Play(0x13);
			EnterBeat(IsUp);
			// It enters that twice, and so the step is taken anew.
			Again();
			ShadeIcon({1.0f, 1.0f, BlueOfIcon, 1.0f});
		}
		return Beat() == IsUp && AnimationOver();
	}

	bool FClassicTroll::DivesUnder(bool bFarther)
	{
		enum : uint8 { GoesDown, ComesUp };
		constexpr float Farther = 300.0f;
		MoveBy(TrollStands);
		if (Beat() == GoesDown)
		{
			if (BeatBegins()) { Restart(0x14); }
			else if (AnimationOver()) { EnterBeat(ComesUp); }
		}
		if (Beat() != ComesUp) { return false; }
		if (!BeatBegins()) { return AnimationOver(); }
		const float Hers = HerX(), Towards = SideOf(Hers) <= 0.0f ? -1.0f : 1.0f;
		if (bFarther)
		{
			Place[0] -= Towards * Farther;
			Face(Towards);
		}
		else
		{
			Place[0] = Towards * std::fabs(Hers - Place[0]) + Hers;
			Face(-Towards);
		}
		Place[1] = World.Floors.At(World.Within(Place[0])).value_or(0.0f);
		Restart(0x15);
		return false;
	}

	bool FClassicTroll::TurnsAsPressed()
	{
		MoveBy(TrollStands);
		if (Beat() != 0) { return AnimationOver(); }
		EnterBeat(1);
		return !PressesBack() || TurnsTo(-Side, 2);
	}

	bool FClassicTroll::GoesAsPressed()
	{
		MoveBy(TrollStands);
		if (!Presses(AnyWay)) { return true; }
		if (TurnsTo(Presses(GoesLeft) ? -1.0f : 1.0f, 2))
		{
			Play(3);
			GoBy(TrollGoes);
		}
		return false;
	}

	bool FClassicTroll::Leaps()
	{
		enum : uint8 { Ducks, Rises, Falls, Lands };
		MoveBy(TrollGoes);
		if (Beat() == Ducks)
		{
			if (BeatBegins()) { Play(4); }
			if (AnimationOver()) { EnterBeat(Rises); }
		}
		if (Beat() == Rises)
		{
			if (BeatBegins())
			{
				Play(5);
				Lift(TrollGoes.Lifts, TrollGoes.MostLift);
			}
			if (0.0f < Speed[1]) { EnterBeat(Falls); }
			GoBy(TrollGoes);
		}
		if (Beat() == Falls)
		{
			if (BeatBegins()) { Play(6); }
			if (Presses(IsDown)) { EnterBeat(Lands); }
			GoBy(TrollGoes);
		}
		if (Beat() != Lands) { return false; }
		if (BeatBegins()) { Play(7); }
		return AnimationOver();
	}

	bool FClassicTroll::HopsBack()
	{
		enum : uint8 { Flies, Lands };
		if (Beat() == Flies)
		{
			const bool bStarts = BeatBegins();
			if (bStarts)
			{
				Restart(8);
				Stop();
			}
			Push(TrollHopsBack.Gain, TrollHopsBack.Most);
			if (bStarts) { Lift(TrollHopsBack.Lifts, TrollHopsBack.MostLift); }
			else if (Presses(IsDown)) { EnterBeat(Lands); }
		}
		bool bOver = false;
		if (Beat() == Lands)
		{
			if (BeatBegins()) { Play(9); }
			bOver = AnimationOver();
		}
		MoveBy(TrollHopsBack);
		return bOver;
	}

	bool FClassicTroll::Beats(bool bWide)
	{
		constexpr int32 Lunges = 0x11, Wide = 0xB;
		constexpr float Lunge = 10.0f;
		if (BeatBegins()) { ForgetMet(); }
		MoveBy(TrollStands);
		StrikeWith(TrollBlows[bWide ? 1 : 0]);
		if (!Landed()) { GoBy(TrollGoes); }
		else if (bWide && Animation() == Wide && KeyBegins(Lunges)) { Push(Lunge, Lunge); }
		return PlaysOut({bWide ? Wide : 0xA});
	}

	bool FClassicTroll::IsStaggered()
	{
		constexpr int32 AtMost = 10;
		if (!Presses(IsDown))
		{
			SetState(IsThrown);
			return Carry(IsThrown);
		}
		MoveBy(TrollIsThrown);
		if (Beat() == 0 && BeatBegins())
		{
			FaceStriker();
			ThrowByBlow(0.6f, 0.7f, true, true, {0.3f, 0.3f});
		}
		const bool bThrough = (StandsThrough() || StrikesAsFoe()) && AtMost < BeatSteps();
		if (!bThrough && !PlaysOut({0xD})) { return false; }
		ChooseFrom(AfterBlows);
		return true;
	}

	bool FClassicTroll::IsBlownDown()
	{
		enum : uint8 { Flies, Lies, GetsUp };
		constexpr int32 Phozons = 3;
		const bool bDown = Presses(IsDown);
		Press(KeepsFlying);
		if (Beat() == Flies)
		{
			if (BeatBegins())
			{
				Play(0xE);
				FaceStriker();
				ThrowByBlow(0.6f, 0.7f, false, true, {0.3f, 0.3f});
			}
			else if (bDown) { EnterBeat(Lies); }
		}
		if (Beat() == Lies)
		{
			if (BeatBegins()) { Play(0xF); }
			if (AnimationOver())
			{
				if (IsDead()) { Leave(Phozons, Phozons); }
				else { EnterBeat(GetsUp); }
			}
		}
		bool bOver = false;
		if (Beat() == GetsUp)
		{
			if (BeatBegins()) { Play(0x10); }
			bOver = AnimationOver();
		}
		MoveBy(TrollIsThrown);
		if (bOver) { ChooseFrom(AfterBlows); }
		return bOver;
	}

	/** The ball a troll throws: it bounds along until something meets it, or its time is over. */
	class FClassicTrollBall final : public FClassicFoe
	{
	public:
		FClassicTrollBall(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, ItsKind)
		{
			constexpr uint8 LayerOfBalls = 5;
			bOtherWay = true;
			bLeavesArea = bHidesLife = true;
			ShadeIcon({1.0f, 1.0f, BlueOfIcon, 1.0f});
			SetState(Bounds);
			SetLayer(LayerOfBalls);
		}

	private:
		enum EState : uint8 { Bounds = 0x20, Breaks };
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::Troll, {100, 100, 10, 60, 13, 0}, {"TROLL.MBS", "TROLL.FTX"}};

		bool Carry(uint8 Number) override;
		void Choose() override { SetState(Bounds); }
		void Struck(FClassicCharacter*) override { SetState(Breaks); }
		void HasMet(FClassicCharacter&) override { SetState(Breaks); }
	};

	bool FClassicTrollBall::Carry(uint8 Number)
	{
		if (Beat() != 0) { return false; }
		if (Number == Breaks)
		{
			if (BeatBegins())
			{
				Stop();
				Play(0x17);
			}
			if (AnimationOver()) { bGone = true; }
			return false;
		}
		constexpr int32 GoesFor = 0xB4, SoundOfBounds = 0x1A9;
		constexpr float Goes = 5.0f, Slows = 0.05f, Gravity = 0.6f, MostFall = 12.0f, MostLift = 20.0f;
		Stance.bPassesThrough = true;
		if (BeatBegins())
		{
			Play(0x16);
			Push(Goes, LongWay);
			Lift(-8.0f, LongWay);
		}
		if (GoesFor < BeatSteps() && AnimationOver()) { SetState(Breaks); }
		StrikeWith(TrollBlows[2]);
		if (Fall(Gravity, MostFall))
		{
			Lift(-4.0f - static_cast<float>(Draw() % 4 * 3), MostLift);
			Sounds(SoundOfBounds);
		}
		Slow(Slows, Goes);
		return false;
	}

	bool FClassicTroll::LetsBallGo()
	{
		constexpr int32 LetsGo = 0x1C, KeyTrack = 1;
		constexpr FPoint Beside{61.86f, -80.18f};
		MoveBy(TrollStands);
		const bool bOver = PlaysOut({0xC});
		if (KeyBegins(LetsGo, KeyTrack))
		{
			FClassicActor& Ball = World.Add(std::make_unique<FClassicTrollBall>(World, Flags));
			Ball.Face(Side);
			Ball.Place = {Side * Beside[0] + Place[0], Beside[1] + Place[1]};
		}
		return bOver;
	}

	/** One of the small trolls: they run about, and pounce on her; struck as they do they are only thrown off. */
	class FClassicSmallTroll final : public FClassicFoe
	{
	public:
		FClassicSmallTroll(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, SmallTrolls[0])
		{
			constexpr uint8 LayerOfThem = 5;
			bOtherWay = true;
			SetLayer(LayerOfThem);
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetState(Lands);
		}

	private:
		enum EDoes : uint8 { ComesNear, RunsAbout, Stands, Turns, Runs, Leaps, Pounces, Staggers, IsThrown, Lands };
		enum class EPounce : uint8 { Not, IsOn, WasStruck };
		static constexpr float NotFar = 700.0f;

		bool Carry(uint8 Number) override;
		void Choose() override
		{
			SetState(IsWithin(NotFar, NotFar) ? ComesNear : RunsAbout);
			Wait();
		}
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter& Whom) override
		{
			if (&Whom == Her()) { LetGoOf(Strikes); }
		}
		void ShowsFrozen() override { Play(0x13); }

		bool GoesNear();
		bool GoesAbout();
		bool GoesAsPressed();
		bool LeapsAhead();
		bool PouncesOnHer();
		bool IsStaggered();
		bool IsBlownDown();

		EPounce Pounce = EPounce::Not;
	};

	bool FClassicSmallTroll::Carry(uint8 Number)
	{
		switch (Number)
		{
			case ComesNear: return GoesNear();
			case RunsAbout: return GoesAbout();
			case Stands:
			{
				constexpr int32 OtherOnceIn = 5;
				bool bOver = false;
				if (!BeatBegins()) { bOver = AnimationOver(); }
				else if (Animation() == 0) { RestartEither(0, 1, OtherOnceIn); }
				else { Play(0); }
				MoveBy(SmallTrollMoves);
				return bOver;
			}
			case Turns:
				MoveBy(SmallTrollMoves);
				return TurnsAbout(4);
			case Runs: return GoesAsPressed();
			case Leaps: return LeapsAhead();
			case Pounces: return PouncesOnHer();
			case Staggers: return IsStaggered();
			case IsThrown: return IsBlownDown();
			case Lands:
				if (Beat() == 0) { EnterBeat(2); }
				Stance.bHarmless = true;
				return PouncesOnHer();
			default: return false;
		}
	}

	bool FClassicSmallTroll::GoesNear()
	{
		static constexpr uint8 Moves[]{Turns, Runs, Stands, Stands, Stands, Turns, Leaps, Pounces};
		constexpr float CloseBy = 500.0f;
		constexpr int32 RunsFor = 0xB4, PouncesFor = 0x12D;
		TurnsToHer(0);
		if (Part() == 1)
		{
			if (Begins())
			{
				Hold(0);
				if (Pick({2, 3}) != 0) { Enter(4); }
				else
				{
					constexpr int32 Least = 250, AndUpTo = 300;
					Hold(WayAhead());
					const float Off = static_cast<float>(Draw() % AndUpTo + Least) * SideOf(HerX());
					Goal[0] = HerX() + ((Draw() & 1) != 0 ? -Off : Off);
				}
			}
			if (Holds())
			{
				if (!IsAhead(Goal[0])) { Hold(0); }
				else if (RunsFor <= Steps()) { Enter(5); }
			}
		}
		if (Part() == 4)
		{
			if (!IsWithin(CloseBy, CloseBy)) { return true; }
			Enter(5);
		}
		TurnsToHer(5);
		if (Part() == 6 && Begins())
		{
			Hold(WayAhead());
			if (std::fabs(Place[0] - Goal[0]) < CloseBy && (Draw() & 1) == 0) { Enter(7); }
		}
		if (Part() == 7)
		{
			const bool bAhead = IsAhead(HerX());
			if (Begins())
			{
				if (!bAhead) { return true; }
				HoldToo(Strikes);
			}
			else if (Holds() && (!bAhead || PouncesFor <= Steps())) { LetGoOf(Strikes); }
		}
		return Row(Moves);
	}

	bool FClassicSmallTroll::GoesAbout()
	{
		static constexpr uint8 Moves[]{Turns, Stands, Stands, Turns, Stands, Stands, Turns, Runs};
		constexpr int32 SoonerOnceIn = 5, RunsLeast = 0x78, AndUpTo = 0xB4;
		constexpr float CloseBy = 600.0f;
		TurnsToHer(0);
		if ((Part() == 1 || Part() == 2) && Begins() && Draw() % SoonerOnceIn == 0) { Enter(4); }
		TurnsToHer(3);
		if ((Part() == 4 || Part() == 5) && Begins() && Draw() % SoonerOnceIn == 0) { Enter(7); }
		TurnsToHer(6);
		if (Part() == 7)
		{
			if (Begins())
			{
				Hold(WayAhead());
				// Its goal holds how long it runs: where the plan that goes near her reads a place, it may find this.
				Goal[0] = static_cast<float>(Draw() % AndUpTo + RunsLeast);
			}
			if (OffHer() < CloseBy || Goal[0] <= static_cast<float>(Steps())) { Hold(0); }
		}
		return Row(Moves);
	}

	bool FClassicSmallTroll::GoesAsPressed()
	{
		enum : uint8 { IsOff, Halts, TurnsRound };
		bool bOver = false;
		if (Beat() == IsOff)
		{
			if (BeatBegins())
			{
				if (!Presses(AnyWay)) { return true; }
				Restart(2);
			}
			if (Presses(AnyWay) && !PressesBack()) { GoBy(SmallTrollMoves); }
			else
			{
				Play(3);
				EnterBeat(Halts);
			}
		}
		if (Beat() == Halts && AnimationOver())
		{
			if (PressesBack()) { EnterBeat(TurnsRound); }
			else { bOver = true; }
		}
		if (Beat() == TurnsRound) { bOver = TurnsAbout(4); }
		MoveBy(SmallTrollMoves);
		if (!bOver) { bGrips = true; }
		return bOver;
	}

	bool FClassicSmallTroll::LeapsAhead()
	{
		static constexpr std::array<int16, 4> Shows{5, 6, 7, 8};
		enum : uint8 { Rises = 1, Falls };
		const bool bOver = Blown(Shows);
		if (Beat() == Rises && BeatBegins()) { Lift(SmallTrollMoves.Lifts, SmallTrollMoves.MostLift); }
		if (Beat() == Rises || Beat() == Falls)
		{
			Press(KeepsFlying);
			GoBy(SmallTrollMoves);
		}
		MoveBy(SmallTrollMoves);
		return bOver;
	}

	bool FClassicSmallTroll::PouncesOnHer()
	{
		static constexpr std::array<int16, 4> Shows{5, 9, 9, 0xB};
		enum : uint8 { Ducks, Rises, Falls, Lands };
		constexpr int32 BoundsOnKey = 2, StillKey = 3;
		const bool bOver = Blown(Shows);
		if (Beat() == Rises && BeatBegins())
		{
			Lift(SmallTrollPounces.Lifts, SmallTrollPounces.MostLift);
			Pounce = EPounce::Not;
		}
		if (Beat() == Rises || Beat() == Falls)
		{
			if (Pounce == EPounce::Not) { Pounce = EPounce::IsOn; }
			Press(KeepsFlying);
			bGuards = Stance.bStandsThrough = true;
			if (Pounce == EPounce::WasStruck) { Stance.bHarmless = true; }
			if (Presses(Strikes)) { GoBy(SmallTrollPounces); }
		}
		if (Beat() == Lands)
		{
			if (BeatBegins()) { Pounce = EPounce::Not; }
			if (KeyBegins(BoundsOnKey) && Presses(Strikes))
			{
				EnterBeat(Ducks);
				return false;
			}
			if (TrackKey() < StillKey) { Press(KeepsGoing); }
		}
		if (!bOver) { StrikeWith(SmallTrollBlow[0]); }
		MoveBy(SmallTrollPounces);
		return bOver;
	}

	bool FClassicSmallTroll::IsStaggered()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (!BeatBegins()) { bOver = AnimationOver(); }
			else
			{
				FaceStriker();
				ThrowByBlow(0.8f, 0.8f, true, true, {0.4f, 0.4f});
				Restart(0xC);
			}
		}
		MoveBy(SmallTrollMoves);
		return bOver;
	}

	bool FClassicSmallTroll::IsBlownDown()
	{
		static constexpr std::array<int16, 4> Shows{0xD, 0xE, 0xE, 0xF};
		enum : uint8 { Begun, Rises, Falls, Lands, Lies, GetsUp };
		constexpr int32 LiesFor = 0x3C, Phozons = 1;
		if (Beat() <= Lands)
		{
			const bool bBlown = Blown(Shows);
			if (Beat() == Begun && BeatBegins()) { FaceStriker(); }
			if (Beat() == Rises && BeatBegins()) { ThrowByBlow(0.8f, 0.8f, false, true, {0.4f, 0.4f}); }
			if (Beat() == Rises || Beat() == Falls) { Press(KeepsFlying); }
			if (bBlown) { EnterBeat(Lies); }
		}
		if (Beat() == Lies)
		{
			if (BeatBegins()) { Restart(0x11); }
			if (LiesFor <= BeatSteps())
			{
				if (IsDead()) { Leave(Phozons, Phozons); }
				else { EnterBeat(GetsUp); }
			}
		}
		bool bOver = false;
		if (Beat() == GetsUp)
		{
			if (BeatBegins()) { Restart(0x10); }
			bOver = AnimationOver();
		}
		MoveBy(SmallTrollMoves);
		return bOver;
	}

	void FClassicSmallTroll::Struck(FClassicCharacter* By)
	{
		if (Pounce == EPounce::IsOn) { Pounce = EPounce::WasStruck; }
		LetGoOf(Strikes);
		if (Pounce != EPounce::WasStruck) { return Hurt(By, Staggers, IsThrown); }
		if (By != nullptr) { Face(SideOf(By->Place[0])); }
		ThrowByBlow(0.8f, 0.8f, true, true, {0.1f, 0.0f});
		Stance.bTakesNone = true;
		LoseLife(By, IsThrown);
	}

	std::unique_ptr<FClassicFoe> MakeClassicTroll(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		if (Variant == 1) { return std::make_unique<FClassicTrollBall>(World, Flags); }
		return std::make_unique<FClassicTroll>(World, Flags);
	}

	std::unique_ptr<FClassicFoe> MakeClassicSmallTroll(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicSmallTroll>(World, Flags);
	}
}

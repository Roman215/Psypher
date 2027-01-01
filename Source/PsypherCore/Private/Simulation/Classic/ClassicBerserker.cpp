#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/StageCameraShake.h"

#include <cmath>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/**
	 * A berserker: it walks up to her and strikes, leaps out of sight and comes down on her, whirls past her, or throws three
	 * axes. Now and then it takes its guard, and only what throws or breaks a guard does anything to it then.
	 */
	class FClassicBerserker final : public FClassicFoe
	{
	public:
		FClassicBerserker(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Berserkers[0])
		{
			constexpr float Shade = 200.0f / 255.0f;
			constexpr uint8 LayerOfThem = 3;
			ShadeIcon({Shade, Shade, Shade, 1.0f});
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetState(Waits);
			SetLayer(LayerOfThem);
		}

	private:
		enum EPlan : uint8 { StrikesHer, LeapsOnHer, WhirlsAtHer, ThrowsThrice, ChangesStance, Waits };
		enum EMove : uint8 { Stands = 6, Turns, Walks, Changes, Staggers, Lies, Leaps, Strike, Throws, Whirls };
		enum EPosture : uint8 { Open, OnGuard };
		enum EShows : int16
		{
			Idles = 0x01, TurnsRound, Walking, StopsLong, StopsShort, TakesGuard, LeavesGuard, IdlesOnGuard, TurnsOnGuard, WalksOnGuard, StopsLongOnGuard,
			StopsShortOnGuard, Striking, Throwing, Crouching, Rising, Dropping, Landing, WhirlBegins, Whirling, WhirlEnds, WhirlStops, Reels, FallsOver, SinksDown,
			GetsUp, IsFrozen = 0x1C,
		};

		bool Carry(uint8 Number) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override;
		void ShowsFrozen() override { Play(IsFrozen); }

		/** The one or the other as it is on its guard or not. */
		int32 AsItStands(int32 InTheOpen, int32 Guarding) const { return Posture == OnGuard ? Guarding : InTheOpen; }

		bool ChangesHow();
		bool WalksAbout();
		bool LeapsUp();
		bool ThrowsAxe();
		bool WhirlsAlong();
		bool IsStaggered();
		bool FallsToGround();
	};

	/** An axe it throws: it falls in a wide curve, and rebounds until too little is left of its fall. */
	class FClassicBerserkerAxe final : public FClassicFoe
	{
	public:
		FClassicBerserkerAxe(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& By) : FClassicFoe(World, Flags, ItsKind)
		{
			enum : int32 { Turning = 0x1B };
			constexpr uint8 LayerOfAxes = 5;
			constexpr FPoint Beside{215.0f, -157.0f}, Goes{5.0f, -18.0f};
			Owner = &By;
			Face(By.Side);
			Restart(Turning);
			SetLayer(LayerOfAxes);
			bLeavesArea = bHidesLife = true;
			Place = {By.Side * Beside[0] + By.Place[0], By.Place[1] + Beside[1]};
			Speed = {By.Side * Goes[0], Goes[1]};
		}

	private:
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::Berserker, {100, 100, 10, 60, 13, 0}, {"BERSERKER.MBS", "BERSERKER.FTX"}};

		void Do() override;
		bool Carry(uint8) override { return false; }
		void Struck(FClassicCharacter*) override { bGone = true; }
		void HasMet(FClassicCharacter&) override { bGone = true; }
	};

	bool FClassicBerserker::Carry(uint8 Number)
	{
		if (Posture == OnGuard) { bGuards = true; }
		bool bOver = false;
		switch (Number)
		{
			case StrikesHer:
			{
				static constexpr uint8 Moves[]{Turns, Walks, Strike, Stands};
				constexpr int32 WalksFor = 0x12C;
				constexpr float AxeReaches = 250.0f;
				TurnsToHer(0);
				if (Part() == 1) { Hold(Steps() <= WalksFor && !IsWithin(AxeReaches, 0.0f) ? WayAhead() : 0u); }
				return Row(Moves);
			}
			case LeapsOnHer:
			{
				static constexpr uint8 Moves[]{Leaps, Stands};
				return Row(Moves);
			}
			case WhirlsAtHer:
			{
				static constexpr uint8 Moves[]{Turns, Whirls, Stands};
				constexpr int32 WhirlsFor = 0x12B;
				constexpr float PastHer = 600.0f;
				TurnsToHer(0);
				if (Part() == 1 && Steps() <= WhirlsFor && !IsWithin(0.0f, PastHer)) { Press(Strikes); }
				return Row(Moves);
			}
			case ThrowsThrice:
			{
				static constexpr uint8 Moves[]{Turns, Throws, Throws, Throws, Stands};
				TurnsToHer(0);
				return Row(Moves);
			}
			case ChangesStance:
			{
				static constexpr uint8 Moves[]{Turns, Changes};
				TurnsToHer(0);
				return Row(Moves);
			}
			case Waits:
			case Stands:
				if (BeatBegins()) { Play(AsItStands(Idles, IdlesOnGuard)); }
				else { bOver = AnimationOver(); }
				break;
			case Turns:
				MoveBy(BerserkerMoves);
				return TurnsAbout(AsItStands(TurnsRound, TurnsOnGuard));
			case Walks: return WalksAbout();
			case Changes: return ChangesHow();
			case Staggers: return IsStaggered();
			case Lies: return FallsToGround();
			case Leaps: return LeapsUp();
			case Strike:
				if (Beat() == 0 && BeatBegins()) { Posture = Open; }
				StrikeWith(BerserkerBlows[0]);
				MoveBy(BerserkerMoves);
				return PlaysOut({Striking});
			case Throws: return ThrowsAxe();
			case Whirls: return WhirlsAlong();
			default: return false;
		}
		MoveBy(BerserkerMoves);
		return bOver;
	}

	void FClassicBerserker::Choose()
	{
		enum : uint8 { NearHer, GuardsItself, InTheMiddle, FarOff };
		constexpr float NearBy = 400.0f, NotFar = 800.0f;
		NextPlan(Posture == OnGuard ? GuardsItself : IsWithin(NearBy, NearBy) ? NearHer : IsWithin(NotFar, NotFar) ? InTheMiddle : FarOff);
	}

	void FClassicBerserker::Struck(FClassicCharacter* By)
	{
		if (Posture == OnGuard)
		{
			if (0 < Calm || BlowTaken() == nullptr) { return; }
			if (IsThrownByBlow()) { SetState(Staggers); }
			else { Calm = BlowTaken()->Calm; }
			return;
		}
		LoseLife(By, Staggers);
		if (IsDead()) { SetState(Lies); }
		else if (IsThrownByBlow()) { SetState(Staggers); }
		else if (BlowTaken() != nullptr)
		{
			Speed = {SideOfStriker(false) * (BlowTaken()->Push[0] * 0.5f - 3.0f), 0.0f};
			MoveBy(BerserkerMoves);
		}
	}

	bool FClassicBerserker::ChangesHow()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Play(AsItStands(TakesGuard, LeavesGuard)); }
			else if (AnimationOver())
			{
				EnterBeat(1);
				Posture = Posture == OnGuard ? Open : OnGuard;
				bOver = true;
			}
		}
		MoveBy(BerserkerMoves);
		return bOver;
	}

	bool FClassicBerserker::WalksAbout()
	{
		enum : uint8 { IsOff, Stops, Rounds };
		constexpr int32 LongKey = 0xD, ShortKey = 7;
		bGrips = true;
		bool bOver = false;
		if (Beat() == IsOff)
		{
			if (BeatBegins())
			{
				if (!Presses(AnyWay)) { return true; }
				Restart(AsItStands(Walking, WalksOnGuard));
			}
			// It comes to rest only with a foot on the ground.
			const bool bGoesOn = Presses(AnyWay) && !PressesBack();
			const bool bLong = !bGoesOn && KeyBegins(LongKey);
			if (!bLong && (bGoesOn || !KeyBegins(ShortKey)))
			{
				if (Posture == OnGuard) { Stride(BerserkerStepsOnGuard); }
				else { Stride(BerserkerSteps); }
			}
			else
			{
				Play(bLong ? AsItStands(StopsLong, StopsLongOnGuard) : AsItStands(StopsShort, StopsShortOnGuard));
				EnterBeat(Stops);
			}
		}
		if (Beat() == Stops)
		{
			bOver = AnimationOver();
			if (bOver && PressesBack())
			{
				EnterBeat(Rounds);
				bOver = false;
			}
		}
		if (Beat() == Rounds)
		{
			if (BeatBegins())
			{
				Face(-Side);
				Restart(AsItStands(TurnsRound, TurnsOnGuard));
			}
			bOver = AnimationOver();
		}
		MoveBy(BerserkerMoves);
		return bOver;
	}

	bool FClassicBerserker::LeapsUp()
	{
		enum : uint8 { Crouches, GoesOff, ComesDown, IsBack };
		constexpr int32 LiftedFor = 0x3D;
		constexpr float Beyond = 50.0f, Farthest = 600.0f;
		static constexpr int16 InTurn[]{Crouching, Rising, Dropping, Landing};
		const FClassicFoeMotion& Motion = DoFoesFlinch() ? BerserkerLeapsSlower : BerserkerLeaps;
		StrikeWith(BerserkerBlows[0]);
		const bool bOver = Blown(InTurn);
		if (Beat() == Crouches && BeatBegins()) { Posture = Open; }
		if (Beat() == GoesOff)
		{
			if (BeatBegins()) { ShakeView({0.0f, 4.0f, 4.0f, 0.9f, 4}); }
			if (BeatSteps() < LiftedFor) { Lift(Motion.Lifts, Motion.MostLift); }
		}
		if (Beat() == ComesDown && BeatBegins() && Her() != nullptr)
		{
			Face(SideOf(HerX()));
			const float Comes = Her()->SideOf(Place[0]) * Beyond + HerX();
			Place[0] = std::fabs(Place[0] - Comes) <= Farthest ? Comes : SideOf(Comes) * Farthest + Place[0];
		}
		if (Beat() == IsBack)
		{
			if (BeatBegins()) { ShakeView({10.0f, 8.0f, 8.0f, 0.9f, 0x28}); }
			StrikeWith(BerserkerBlows[1]);
		}
		MoveBy(Motion);
		if (!Presses(IsDown)) { Stance.bUnhurt = true; }
		return bOver;
	}

	bool FClassicBerserker::ThrowsAxe()
	{
		constexpr int32 LetsGo = 10;
		StrikeWith(BerserkerBlows[0]);
		MoveBy(BerserkerMoves);
		if (Beat() != 0) { return false; }
		if (BeatBegins())
		{
			ForgetMet();
			Posture = Open;
			Restart(Throwing);
		}
		if (KeyBegins(LetsGo)) { World.AddTo(*this, std::make_unique<FClassicBerserkerAxe>(World, Flags, *this)); }
		return AnimationOver();
	}

	bool FClassicBerserker::WhirlsAlong()
	{
		enum : uint8 { SetsOff, GoesRound, ComesToRest, Rests, BreaksOff };
		constexpr int32 SetsOffFor = 0x9B, EndsAt = 3, EndsAtToo = 0xD;
		constexpr float Faster = 0.85f, Fastest = 15.0f, RestsFrom = 25.0f;
		bGrips = true;
		bool bOver = false;
		if (Beat() == SetsOff)
		{
			if (BeatBegins())
			{
				Posture = Open;
				Play(WhirlBegins);
			}
			if (AnimationOver() && SetsOffFor <= Steps()) { EnterBeat(GoesRound); }
			StrikeWith(BerserkerBlows[0]);
		}
		if (Beat() == GoesRound)
		{
			const bool bBegun = BeatBegins();
			if (bBegun) { Play(Whirling); }
			Stance.bPassesThrough = true;
			Push(Faster, Fastest);
			if (!Presses(Strikes))
			{
				if (AnimationOver() || KeyBegins(EndsAt) || KeyBegins(EndsAtToo)) { EnterBeat(ComesToRest); }
				else if (bBegun) { EnterBeat(BreaksOff); }
			}
			StrikeWith(BerserkerBlows[2]);
		}
		if (Beat() == ComesToRest)
		{
			if (BeatBegins()) { Restart(WhirlEnds); }
			else if (Presses(IsAtRest)) { EnterBeat(Rests); }
			StrikeWith(BerserkerBlows[2]);
		}
		if (Beat() == Rests)
		{
			if (BeatBegins()) { Play(WhirlStops); }
			bOver = AnimationOver();
			StrikeWith(BerserkerBlows[2]);
		}
		if (Beat() == BreaksOff)
		{
			if (BeatBegins()) { ChangeAnimation(WhirlStops, RestsFrom); }
			bOver = AnimationOver();
		}
		MoveBy(BerserkerWhirls);
		return bOver;
	}

	bool FClassicBerserker::IsStaggered()
	{
		if (Beat() == 0 && BeatBegins())
		{
			Stop();
			const FClassicSkill* Blow = BlowTaken();
			if (Blow != nullptr)
			{
				if (!IsThrownByItself()) { return true; }
				FaceStriker();
			}
			Restart(Reels);
			Push(Blow != nullptr ? Blow->Push[0] * 0.5f - 3.0f : -5.0f);
		}
		MoveBy(BerserkerMoves);
		if (!AnimationOver()) { return false; }
		if (Draw() % 3 == 0) { SetState(ChangesStance); }
		return true;
	}

	bool FClassicBerserker::FallsToGround()
	{
		enum : uint8 { Falls, IsDownNow, Rises };
		constexpr int32 LiesFor = 0x3C, Phozons = 15;
		constexpr float Slides = 14.0f;
		bool bOver = false;
		if (Beat() == Falls)
		{
			if (BeatBegins()) { Play(IsDead() ? SinksDown : FallsOver); }
			else if (AnimationOver()) { EnterBeat(IsDownNow); }
			else if (KeyBegins(9) || KeyBegins(10) || KeyBegins(11)) { Place[0] = Side * Slides + Place[0]; }
		}
		if (Beat() == IsDownNow && LiesFor <= BeatSteps())
		{
			if (IsDead()) { Leave(Phozons, Phozons); }
			else { EnterBeat(Rises); }
		}
		if (Beat() == Rises)
		{
			if (BeatBegins()) { Play(GetsUp); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(BerserkerMoves);
		return bOver;
	}

	void FClassicBerserkerAxe::Do()
	{
		constexpr float Gravity = 0.8f, MostFall = 100.0f, Rebounds = 0.3f;
		constexpr int32 SoundOfRebound = 0x199, FliesFor = 300;
		Stance.bPassesThrough = true;
		StrikeWith(BerserkerBlows[0]);
		const float Back = std::fabs(Speed[1]) * Rebounds;
		if (Fall(Gravity, MostFall))
		{
			if (1.0f <= Back)
			{
				Sounds(SoundOfRebound);
				Speed[1] = -Back;
			}
			else { bGone = true; }
		}
		if (FliesFor <= Steps()) { bGone = true; }
	}

	std::unique_ptr<FClassicFoe> MakeClassicBerserker(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicBerserker>(World, Flags); }
}

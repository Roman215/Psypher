#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/StageCameraShake.h"

#include <cmath>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/**
	 * The knight with the great axe, who fights alone: he runs or walks up to her and strikes in one of four ways, by how far she
	 * is, or leaps out of sight and comes down on her.
	 */
	class FClassicAxeKnight final : public FClassicFoe
	{
	public:
		FClassicAxeKnight(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, AxeKnights[0])
		{
			constexpr float Shade = 200.0f / 255.0f;
			constexpr uint8 LayerOfThem = 3;
			ShadeIcon({Shade, Shade, Shade, 1.0f});
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetState(Waits);
			SetLayer(LayerOfThem);
		}

	private:
		enum EPlan : uint8 { StrikesHer, LeapsOnHer, Waits };
		enum EMove : uint8 { Stands = 3, Turns, Walks, RunsOn, Strike, StrikeWide, StrikeThrice, Whirl, Leaps, Staggers, Lies };
		enum EShows : int16
		{
			Idles, TurnsRound = 0x02, Walking, StopsWalk, Running, StopsRun, Strikes1, Strikes2, StrikesWide1, StrikesWide2, StrikesThrice1, StrikesThrice2,
			StrikesThrice3, WhirlBegins, Whirling, WhirlEnds, Crouching, Rising, Dropping, Landing, Reels, Flies, FliesDead, FallsDead, LiesThere, GetsUp, IsFrozen,
		};

		bool Carry(uint8 Number) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override { Hurt(By, Staggers, Lies); }
		void ShowsFrozen() override { Play(IsFrozen); }
		int32 Shown(int32 Index) const override { return Index == Flies && IsDead() ? static_cast<int32>(FliesDead) : Index; }

		bool GoesAndStrikes();
		/** Its goal beside her, on its own side of her, and on toward that as it faces. */
		void SetsOff(int32 AtLeast);
		bool Goes(int32 Going, int32 Stopping, std::span<const FClassicStride> Steps);
		bool Whirls();
		bool LeapsUp();
		bool IsStaggered();
		bool FallsToGround();
	};

	bool FClassicAxeKnight::Carry(uint8 Number)
	{
		bool bOver = false;
		switch (Number)
		{
			case StrikesHer: return GoesAndStrikes();
			case LeapsOnHer:
			{
				static constexpr uint8 Moves[]{Leaps, Stands};
				return Row(Moves);
			}
			case Waits:
			case Stands:
				if (BeatBegins()) { Play(Idles); }
				else { bOver = AnimationOver(); }
				break;
			case Turns:
				MoveBy(AxeKnightMoves);
				return TurnsAbout(TurnsRound);
			case Walks: return Goes(Walking, StopsWalk, AxeKnightSteps);
			case RunsOn: return Goes(Running, StopsRun, AxeKnightRuns);
			case Strike:
				StrikeWith(AxeKnightBlows[0]);
				bOver = PlaysOut({Strikes1, Strikes2});
				break;
			case StrikeWide:
				StrikeWith(AxeKnightBlows[1]);
				bOver = PlaysOut({StrikesWide1, StrikesWide2});
				break;
			case StrikeThrice:
				StrikeWith(AxeKnightBlows[2]);
				bOver = PlaysOut({StrikesThrice1, StrikesThrice2, StrikesThrice3});
				break;
			case Whirl: return Whirls();
			case Leaps: return LeapsUp();
			case Staggers: return IsStaggered();
			case Lies: return FallsToGround();
			default: return false;
		}
		MoveBy(AxeKnightMoves);
		return bOver;
	}

	void FClassicAxeKnight::Choose()
	{
		constexpr float Ahead = 400.0f, Behind = 200.0f;
		NextPlan(IsWithin(Ahead, Behind) ? 0 : 1);
	}

	void FClassicAxeKnight::SetsOff(int32 AtLeast)
	{
		constexpr int32 AtMost = 400;
		const float Off = static_cast<float>(Draw() % (AtMost - AtLeast) + AtLeast);
		Goal[0] = HerX() - SideOf(HerX()) * Off;
		Hold(WayAhead());
	}

	bool FClassicAxeKnight::GoesAndStrikes()
	{
		enum : uint8 { Runs1 = 1, TurnsAgain, Walks1, TurnsLast, Strikes1st, Strikes2nd, Strikes4th = 8, Rests };
		static constexpr uint8 Moves[]{Turns, RunsOn, Turns, Walks, Turns, Strike, StrikeWide, StrikeThrice, Whirl, Stands};
		constexpr int32 GoesFor = 0x77, RunsAtLeast = 50, WalksAtLeast = 100;
		TurnsToHer(0);
		if (Part() == Runs1)
		{
			constexpr float RunsFrom = 600.0f;
			if (Begins())
			{
				const bool bBehind = SideOf(HerX()) * Side <= 0.0f;
				if (bBehind || (OffHer() < RunsFrom && (Draw() & 3) != 0)) { Enter(Walks1); }
				else { SetsOff(RunsAtLeast); }
			}
			if (!IsAhead(Goal[0]) || GoesFor < Steps()) { Hold(0); }
		}
		TurnsToHer(TurnsAgain);
		if (Part() == Walks1)
		{
			if (Begins()) { SetsOff(WalksAtLeast); }
			if (!IsAhead(Goal[0]) || GoesFor < Steps()) { Hold(0); }
		}
		TurnsToHer(TurnsLast);
		bool bChosen = false;
		if (Part() == Strikes1st && Begins() && Her() != nullptr)
		{
			/** Of so many draws, which fall to the first blow, the second and the third; the rest are the fourth's. */
			struct FChances { int32 First, Second, Third, Of; };
			constexpr float Ahead = 600.0f, Over = 200.0f, CloseBy = 200.0f, NotFar = 400.0f;
			const float Off = OffHer();
			const FChances Chances = !IsWithin(Ahead, 0.0f) ? FChances{2, 6, 10, 14} : Her()->Place[1] < Place[1] - Over ? FChances{2, 2, 2, 10}
				: Off < CloseBy ? FChances{4, 6, 9, 9} : Off < NotFar ? FChances{2, 4, 8, 9} : FChances{0, 2, 6, 10};
			const int32 Drawn = Draw() % Chances.Of;
			const int32 Blow = Drawn < Chances.First ? 0 : Drawn < Chances.Second ? 1 : Drawn < Chances.Third ? 2 : 3;
			if (0 < Blow) { Enter(static_cast<uint8>(Strikes1st + Blow)); }
			bChosen = true;
		}
		// One blow is all: where the next would begin he rests.
		if (Strikes2nd <= Part() && Part() <= Strikes4th && Begins() && !bChosen) { Enter(Rests); }
		return Row(Moves);
	}

	bool FClassicAxeKnight::Goes(int32 Going, int32 Stopping, std::span<const FClassicStride> Steps)
	{
		enum : uint8 { IsOff, Stops, Rounds };
		bGrips = true;
		bool bOver = false;
		if (Beat() == IsOff)
		{
			if (BeatBegins())
			{
				if (!Presses(AnyWay)) { return true; }
				Restart(Going);
			}
			if (Presses(AnyWay) && !PressesBack()) { Stride(Steps); }
			else
			{
				Play(Stopping);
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
			if (BeatBegins()) { TurnsTo(-Side, TurnsRound); }
			bOver = AnimationOver();
		}
		MoveBy(AxeKnightMoves);
		return bOver;
	}

	bool FClassicAxeKnight::Whirls()
	{
		constexpr int32 Lunges = 2, SlidesTo = 4;
		constexpr float Lunge = 7.0f;
		StrikeWith(AxeKnightBlows[3]);
		if (Beat() == 1)
		{
			if (KeyBegins(Lunges)) { Push(Lunge); }
			if (Lunges <= TrackKey() && TrackKey() <= SlidesTo) { Press(KeepsGoing); }
		}
		const bool bOver = PlaysOut({WhirlBegins, Whirling, WhirlEnds});
		MoveBy(AxeKnightMoves);
		return bOver;
	}

	bool FClassicAxeKnight::LeapsUp()
	{
		enum : uint8 { Crouches, GoesOff, ComesDown, IsBack };
		constexpr int32 LiftedFor = 0x3D;
		constexpr float Beyond = 30.0f, Farthest = 600.0f;
		static constexpr int16 InTurn[]{Crouching, Rising, Dropping, Landing};
		const bool bOver = Blown(InTurn);
		if (Beat() == GoesOff)
		{
			if (BeatBegins()) { ShakeView({0.0f, 4.0f, 4.0f, 0.9f, 4}); }
			if (BeatSteps() < LiftedFor) { Lift(AxeKnightLeaps.Lifts, AxeKnightLeaps.MostLift); }
		}
		if (Beat() == ComesDown)
		{
			if (BeatBegins() && Her() != nullptr)
			{
				Face(SideOf(HerX()));
				const float Comes = Her()->SideOf(Place[0]) * Beyond + HerX();
				Place[0] = std::fabs(Place[0] - Comes) <= Farthest ? Comes : SideOf(Comes) * Farthest + Place[0];
			}
			StrikeWith(AxeKnightBlows[3]);
		}
		if (Beat() == IsBack)
		{
			if (BeatBegins()) { ShakeView({10.0f, 8.0f, 8.0f, 0.9f, 0x28}); }
			StrikeWith(AxeKnightBlows[4]);
		}
		MoveBy(AxeKnightLeaps);
		if (!Presses(IsDown)) { Stance.bUnhurt = true; }
		return bOver;
	}

	bool FClassicAxeKnight::IsStaggered()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				FaceStriker();
				ThrowByBlow(0.7f, 0.7f, true, true, {0.3f, 0.3f});
				Restart(Reels);
			}
			else { bOver = AnimationOver(); }
		}
		MoveBy(AxeKnightMoves);
		return bOver;
	}

	bool FClassicAxeKnight::FallsToGround()
	{
		enum : uint8 { IsThrown, FliesUp, Lands = 3, IsDownNow, Rises };
		constexpr int32 LiesFor = 0x3C, Phozons = 15;
		static constexpr int16 InTurn[]{Idles, Flies, Flies, FallsDead};
		bool bOver = false;
		if (Beat() == IsThrown)
		{
			FaceStriker();
			ThrowByBlow(0.4f, 0.4f, false, true, {0.3f, 0.3f});
			EnterBeat(FliesUp);
		}
		if (FliesUp <= Beat() && Beat() <= Lands && Blown(InTurn)) { EnterBeat(IsDownNow); }
		if (Beat() == IsDownNow)
		{
			if (BeatBegins()) { Restart(LiesThere); }
			if (LiesFor <= BeatSteps())
			{
				if (IsDead()) { Leave(Phozons, Phozons); }
				else { EnterBeat(Rises); }
			}
		}
		if (Beat() == Rises)
		{
			if (BeatBegins()) { Restart(GetsUp); }
			bOver = AnimationOver();
		}
		if (!Presses(IsDown)) { Press(KeepsFlying); }
		MoveBy(AxeKnightMoves);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicAxeKnight(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicAxeKnight>(World, Flags); }
}

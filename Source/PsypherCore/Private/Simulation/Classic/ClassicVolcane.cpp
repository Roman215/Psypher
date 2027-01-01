#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/** A volcane: a stone of fire that hops up to her and leaps at her. No blow takes the last of its life; with that it bursts. */
	class FClassicVolcane final : public FClassicFoe
	{
	public:
		FClassicVolcane(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Volcanes[0])
		{
			constexpr uint8 LayerOverGround = 4;
			// Its art looks left.
			bOtherWay = true;
			ShadeIcon({1.0f, 0.0f, 0.0f, 1.0f});
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetState(ComesDown);
			SetLayer(LayerOverGround);
		}

	private:
		enum EPlan : uint8 { ComesUpToHer, RunsUpToHer };
		enum EMove : uint8 { ComesDown = 2, Hops, Turns, LeapsAtHer, Bursts, IsStruck };
		enum EShows : int16 { Hopping, Crouching, Leaping, Falling, Landing, Swelling, Bursting, Turning, IsFrozen };
		enum EBlow : std::size_t { Touch, Burst };

		bool Carry(uint8 Number) override;
		void Choose() override { SetState((Draw() & 3) == 0 ? uint8{Hops} : uint8{ComesUpToHer}); }
		void Struck(FClassicCharacter* By) override;
		void ShowsFrozen() override { Play(IsFrozen); }

		bool ComeDown();
		bool Hop();
		bool LeapAtHer();
		bool BurstNow();
		bool IsHit();
	};

	void FClassicVolcane::Struck(FClassicCharacter* By)
	{
		if (State() == Bursts)
		{
			if (Calm < 1 && BlowTaken() != nullptr) { Calm = BlowTaken()->Calm; }
			return;
		}
		Stance.bKeepsLast = true;
		Hurt(By, IsStruck, IsStruck);
	}

	bool FClassicVolcane::Carry(uint8 Number)
	{
		static constexpr uint8 ComesBy[]{Turns, LeapsAtHer, Hops, Hops, Hops, Turns, LeapsAtHer, Hops, Hops, Turns, LeapsAtHer, Hops, Hops, Turns, Hops};
		static constexpr uint8 RunsBy[]{LeapsAtHer, Hops, Hops, Turns};
		switch (Number)
		{
			case ComesUpToHer:
				TurnsToHer(0);
				TurnsToHer(5);
				if (1 <= Part() && Part() <= 3 && Begins()) { Hold(WayTo(HerX())); }
				return Row(ComesBy);
			case RunsUpToHer:
				if (Part() == 0 && Begins()) { Hold(WayTo(HerX()) | Runs); }
				return Row(RunsBy);
			case ComesDown: return ComeDown();
			case Hops: return Hop();
			case Turns:
			{
				Stance.bHarmless = true;
				StrikeWith(VolcaneBlows[Touch]);
				const bool bOver = TurnsAbout(Turning);
				MoveBy(VolcaneMoves);
				return bOver;
			}
			case LeapsAtHer: return LeapAtHer();
			case Bursts: return BurstNow();
			case IsStruck: return IsHit();
			default: return false;
		}
	}

	bool FClassicVolcane::ComeDown()
	{
		enum : uint8 { Falls, Lands, HasLanded };
		Press(KeepsFlying);
		StrikeWith(VolcaneBlows[Touch]);
		if (Life() == 1) { Stance.bUntouched = Stance.bUnhurt = Stance.bHarmless = Stance.bPassesThrough = true; }
		if (Beat() == Falls)
		{
			if (BeatBegins()) { Restart(Falling); }
			else if (Presses(IsDown)) { EnterBeat(Lands); }
		}
		if (Beat() == Lands)
		{
			if (BeatBegins()) { Restart(Landing); }
			else if (AnimationOver()) { EnterBeat(HasLanded); }
		}
		const bool bOver = Beat() == HasLanded && 1 < Life();
		if (Beat() == HasLanded && !bOver)
		{
			Play(Hopping);
			Stance.bUntouched = true;
			if (Presses(IsDown) && Presses(IsAtRest)) { SetState(Bursts); }
		}
		MoveBy(VolcaneLands);
		return bOver;
	}

	bool FClassicVolcane::Hop()
	{
		constexpr float Ahead = 2.0f, Up = 5.0f, Gravity = 0.3f, MostFall = 10.0f;
		Stance.bHarmless = true;
		StrikeWith(VolcaneBlows[Touch]);
		if (Beat() == 0)
		{
			Play(Hopping);
			Push(Ahead, Ahead);
			Lift(-Up, Up);
			EnterBeat(1);
		}
		if (!Fall(Gravity, MostFall)) { return false; }
		Rest();
		return true;
	}

	bool FClassicVolcane::LeapAtHer()
	{
		enum : uint8 { GetsReady, Flies, Lands };
		constexpr float Slows = 1.0f, Ahead = 4.0f, Gravity = 0.4f, MostFall = 32.0f;
		constexpr int32 Up = 0xC, ByChance = 3;
		if (Beat() == GetsReady)
		{
			StrikeWith(VolcaneBlows[Touch]);
			Slow(Slows);
			Play(Crouching);
			if (AnimationOver())
			{
				int32 High = (Draw() & ByChance) | Up;
				if (IsAfterMercedes()) { High += Draw() & ByChance; }
				Push(Ahead, Ahead);
				Lift(-static_cast<float>(High));
				EnterBeat(Flies);
			}
		}
		if (Beat() == Flies)
		{
			StrikeWith(VolcaneBlows[Touch]);
			Play(Leaping);
			StandsSteady(true);
			if (Fall(Gravity, MostFall)) { EnterBeat(Lands); }
			// Whom it meets throws it up again, as fast as it came down.
			if (bHit || bHitGuard) { Speed[1] = -std::fabs(Speed[1]); }
		}
		if (Beat() != Lands) { return false; }
		StandsSteady(false);
		Slow(Slows);
		Play(Landing);
		return AnimationOver();
	}

	bool FClassicVolcane::BurstNow()
	{
		enum : uint8 { ComesToRest, Swells, FliesApart };
		constexpr int32 SwellsFor = 60, Phozons = 2;
		constexpr uint8 SeenFor = 44;
		StrikeWith(VolcaneBlows[Burst]);
		if (Beat() == ComesToRest)
		{
			if (BeatBegins() || AnimationOver()) { Restart(Landing); }
			if (Presses(IsDown) && Presses(IsAtRest)) { EnterBeat(Swells); }
		}
		if (Beat() == Swells)
		{
			if (BeatBegins()) { Restart(Swelling); }
			else if (SwellsFor <= BeatSteps()) { EnterBeat(FliesApart); }
		}
		bool bOver = false;
		if (Beat() == FliesApart)
		{
			if (BeatBegins()) { Restart(Bursting); }
			else if (AnimationOver())
			{
				LeaveAtOnce(Phozons, Phozons);
				Lingers = SeenFor;
				bOver = true;
			}
		}
		MoveBy(VolcaneMoves);
		return bOver;
	}

	bool FClassicVolcane::IsHit()
	{
		constexpr float Across = 0.3f, Down = 0.7f, MostUp = 10.0f, Gravity = 0.4f, MostFall = 32.0f;
		constexpr int32 RunsOnceIn = 5;
		Stance.bHarmless = true;
		StrikeWith(VolcaneBlows[Touch]);
		if (Beat() == 0)
		{
			FaceStriker();
			ThrowByBlow(Across, Down, false, true, {0.3f, 0.3f});
			Play(Hopping);
			Speed[1] = std::max(Speed[1], -MostUp);
			EnterBeat(1);
		}
		if (Fall(Gravity, MostFall)) { SetState(Draw() % RunsOnceIn == 0 ? uint8{RunsUpToHer} : uint8{ComesDown}); }
		if (IsDead()) { SetState(ComesDown); }
		return false;
	}

	std::unique_ptr<FClassicFoe> MakeClassicVolcane(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicVolcane>(World, Flags); }
}

#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/**
	 * An elf knight, or the paladin: he walks about her, runs at her and strikes, or crouches behind his shield, on which
	 * every blow from before him counts for little.
	 */
	class FClassicElfKnight final : public FClassicFoe
	{
	public:
		FClassicElfKnight(FClassicWorld& World, const FClassicFlags& Flags, uint8 InVariant)
			: FClassicFoe(World, Flags, ElfKnights[InVariant]), Variant(InVariant)
		{
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetLayer(LayerOverGround);
		}

	private:
		enum EPlan : uint8 { Waits, WalksAbout, RunsAbout, Strikes, RunsAtHer, GuardsNear, GuardsFar };
		enum EMove : uint8 { Stands = 7, Turns, Walks, Raises, Crouches, Blow, Staggers, Lies };
		enum EPosture : uint8 { AtEase, Ready, OnGuard, FallsOver = 4, FallsFlat, Sinks, Crumples, Topples };
		enum EVariant : uint8 { Knight, Paladin, Light };
		enum EShows : int16
		{
			Standing = 0x00, TurnsRound = 0x01, StandsReady = 0x02, TurnsReady = 0x03, StrikesOut = 0x04, StrikesReady = 0x05,
			Walking = 0x06, StopsWalk = 0x07, Running = 0x08, Guarding = 0x09, GuardEnds = 0x0A, GuardBegins = 0x0B, GuardOn = 0x0C, GuardBack = 0x0D,
			Reels = 0x0E, ReelsElse = 0x0F, LiesOver = 0x14, RisesOver = 0x15, LiesBack = 0x18, RisesBack = 0x19, SinksDown = 0x1B,
			CrumplesDown = 0x1D, TopplesDown = 0x1F, LiesCrumpled = 0x20, Readies = 0x21, EndsReady = 0x22, IsFrozen = 0x23,
		};
		static constexpr uint8 LayerOverGround = 4;
		/** The phozons each leaves, and how many of them at once. */
		static constexpr std::array<std::array<uint8, 2>, 3> Leaves{{{1, 1}, {3, 2}, {2, 2}}};
		/** The animations whose next is the same of one dead. */
		static constexpr uint32 OtherWhenDead = 1u << 0x10 | 1u << 0x1A | 1u << 0x1C | 1u << 0x1E;

		bool Carry(uint8 Number) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override;
		void Frozen() override;
		void ShowsFrozen() override { Play(IsFrozen); }
		const FClassicLeavings* Leavings() const override { return Variant == Light ? nullptr : FClassicFoe::Leavings(); }
		int32 Shown(int32 Animation) const override;

		/** Walks or runs to a place so far to one side of her or the other, or a little farther. */
		bool GoesAbout(float Off);
		bool RunsUp();
		bool KeepsGuard(float Off);
		bool Goes();
		bool StrikesHer();
		bool IsStaggered();
		bool FallsToGround();
		/** Once it is over the posture is another. */
		bool Shifts(int32 Animation, EPosture To);
		const FClassicFoeMotion& Pace() const { return Presses(Runs) ? KnightRuns : KnightWalks; }

		uint8 Variant;
	};

	bool FClassicElfKnight::Carry(uint8 Number)
	{
		if (Posture == OnGuard) { bGuards = true; }
		bool bOver = false;
		switch (Number)
		{
			case Waits:
			{
				static constexpr uint8 Moves[]{Turns, Stands, Raises};
				TurnsToHer(0);
				return Row(Moves);
			}
			case WalksAbout: return GoesAbout(150.0f);
			case RunsAbout:
				if (Part() == 1) { HoldToo(Runs); }
				return GoesAbout(300.0f);
			case Strikes:
			{
				static constexpr uint8 Moves[]{Turns, Blow, Blow, Stands};
				TurnsToHer(0);
				// A second blow follows at once only by chance, with the weapon up.
				if (Part() == 2 && Begins() && (Posture != Ready || (Draw() & 1) != 0)) { Enter(3); }
				return Row(Moves);
			}
			case RunsAtHer: return RunsUp();
			case GuardsNear: return KeepsGuard(180.0f);
			case GuardsFar: return KeepsGuard(500.0f);
			case Stands:
				if (BeatBegins()) { Play(Standing); }
				else { bOver = AnimationOver(); }
				break;
			case Turns:
				bOver = TurnsAbout(Posture == Ready ? TurnsReady : TurnsRound);
				if (bOver && Posture == OnGuard) { Posture = AtEase; }
				break;
			case Walks: return Goes();
			case Raises: bOver = Shifts(Readies, Ready); break;
			case Crouches: bOver = Shifts(GuardBegins, OnGuard); break;
			case Blow: return StrikesHer();
			case Staggers: return IsStaggered();
			case Lies: return FallsToGround();
			default: return false;
		}
		MoveBy(KnightRests);
		return bOver;
	}

	bool FClassicElfKnight::Shifts(int32 Index, EPosture To)
	{
		if (Beat() != 0) { return false; }
		if (BeatBegins())
		{
			Restart(Index);
			return false;
		}
		if (!AnimationOver()) { return false; }
		Posture = Posture == Ready || Posture == OnGuard ? AtEase : To;
		return true;
	}

	bool FClassicElfKnight::GoesAbout(float Off)
	{
		static constexpr uint8 Moves[]{Turns, Walks, Turns};
		constexpr int32 AndUpTo = 100, GoesFor = 0xB3;
		TurnsToHer(0);
		if (Part() == 1)
		{
			if (Begins())
			{
				const float More = static_cast<float>(Draw() % AndUpTo) + Off;
				Goal[0] = static_cast<float>((Draw() & 1) * 2 - 1) * More + HerX();
				Hold(WayAhead());
			}
			if (!IsAhead(Goal[0]) || GoesFor < Steps()) { Hold(0); }
		}
		TurnsToHer(2);
		return Row(Moves);
	}

	bool FClassicElfKnight::RunsUp()
	{
		static constexpr uint8 Moves[]{Turns, Walks, Blow};
		constexpr float StrikesFrom = 350.0f;
		constexpr int32 Stride = 0xC, RunsFor = 0x3B;
		TurnsToHer(0);
		if (Part() == 1)
		{
			if (Begins()) { Hold(Runs); }
			if (std::fabs(Place[0] - HerX()) <= StrikesFrom)
			{
				if (KeyBegins(Stride)) { Enter(2); }
			}
			else if (!IsAhead(HerX()) || RunsFor < Steps()) { Hold(0); }
		}
		if (Part() == 2 && Begins() && !Presses(Runs)) { Enter(3); }
		return Row(Moves);
	}

	bool FClassicElfKnight::KeepsGuard(float Off)
	{
		static constexpr uint8 Moves[]{Turns, Raises, Crouches, Stands, Walks, Blow, Raises, Stands};
		constexpr int32 AndUpTo = 50, GoesAtLeast = 0x1D, GoesFor = 0xB3;
		constexpr float StrikesFrom = 250.0f;
		TurnsToHer(0);
		if (Part() == 1 && Begins() && Posture == AtEase) { Enter(2); }
		if (Part() == 2 && Begins() && Posture == OnGuard) { Enter(3); }
		else if (Part() == 4)
		{
			if (Begins())
			{
				const float More = static_cast<float>(Draw() % AndUpTo) + Off;
				Goal[0] = HerX() - SideOf(HerX()) * More;
				Hold(WayTo(Goal[0]));
			}
			if (GoesAtLeast < Steps() && (!IsAhead(Goal[0]) || GoesFor < Steps())) { Hold(0); }
		}
		else if (Part() == 5 && Begins() && !IsWithin(StrikesFrom, 0.0f)) { Enter(6); }
		if (Part() == 6 && Begins() && Posture < OnGuard) { Enter(7); }
		return Row(Moves);
	}

	void FClassicElfKnight::Choose()
	{
		constexpr float NearBy = 300.0f, NotFar = 700.0f;
		NextPlan();
		Range = IsWithin(NearBy, NearBy) ? IsNear : IsWithin(NotFar, NotFar) ? IsMiddling : IsFar;
		const uint8 Plan = NextPlan();
		// Only the paladin keeps his guard up as he pleases.
		if (Variant == Paladin) { return; }
		static constexpr std::array<uint8, 4> Instead{Waits, WalksAbout, Strikes, Strikes};
		if (Plan == GuardsNear) { SetState(Instead[static_cast<std::size_t>(Draw()) % Instead.size()]); }
		if (Plan == GuardsFar) { SetState(WalksAbout); }
	}

	int32 FClassicElfKnight::Shown(int32 Index) const
	{
		switch (Index)
		{
			case Standing: Index = Posture == OnGuard ? Guarding : Posture == Ready ? StandsReady : Standing; break;
			case TurnsRound: Index = Posture == Ready ? TurnsReady : TurnsRound; break;
			case StrikesOut: Index = Posture == Ready ? StrikesReady : StrikesOut; break;
			case Walking:
				if (Posture == OnGuard) { Index = WayAhead() == (Presses() & AnyWay) ? GuardOn : GuardBack; }
				else if (Posture <= Ready && Presses(Runs)) { Index = Running; }
				break;
			case GuardBegins:
			case Readies:
				if (Posture == OnGuard) { Index = GuardEnds; }
				else if (Posture == Ready) { Index = EndsReady; }
				break;
			default: break;
		}
		return IsDead() && Index < 0x20 && (OtherWhenDead >> Index & 1) != 0 ? Index + 1 : Index;
	}

	bool FClassicElfKnight::Goes()
	{
		enum : uint8 { IsOff, Stops, Rounds };
		bGrips = true;
		Stance.bPassesThrough = true;
		bool bOver = false;
		if (Beat() == IsOff)
		{
			if (BeatBegins())
			{
				if (!Presses(AnyWay)) { return true; }
				if (Posture != OnGuard)
				{
					Restart(Walking);
					Posture = AtEase;
				}
			}
			if (Posture == OnGuard)
			{
				if (!Presses(AnyWay)) { return true; }
				Play(Walking);
				if (WayAhead() == (Presses() & AnyWay)) { Stride(KnightStepsAhead); }
				else { Stride(KnightStepsBack); }
				MoveBy(KnightWalks);
			}
			else if (Presses(AnyWay) && !PressesBack())
			{
				GoBy(Pace());
				MoveBy(Pace());
			}
			else
			{
				Play(StopsWalk);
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
			if (Posture != OnGuard) { MoveBy(Pace()); }
		}
		if (Beat() == Rounds)
		{
			if (BeatBegins())
			{
				Face(-Side);
				Restart(TurnsRound);
			}
			bOver = AnimationOver();
			MoveBy(KnightRests);
		}
		return bOver;
	}

	bool FClassicElfKnight::StrikesHer()
	{
		/** Run up to her he is in the middle of it at once. */
		constexpr float FromRun = 16.0f, FromRunReady = 17.0f;
		constexpr int32 Lunges = 0x1D;
		constexpr float Lunge = 10.0f, Slows = 0.3f;
		StrikeWith(KnightBlows[Variant]);
		bool bOver = false;
		if (BeatBegins()) { Restart(StrikesOut, !Presses(Runs) ? 0.0f : Posture == Ready ? FromRunReady : FromRun); }
		else
		{
			if (AnimationSteps() == Lunges) { Push(Lunge); }
			else { Slow(Slows); }
			bOver = AnimationOver();
			if (bOver) { Posture = Posture == Ready ? AtEase : Ready; }
		}
		MoveBy(KnightRests);
		return bOver;
	}

	void FClassicElfKnight::Struck(FClassicCharacter* By)
	{
		if (By != nullptr && SideOf(By->Place[0]) * Side < 0.0f) { bGuards = false; }
		Hurt(By, Staggers, Lies);
	}

	void FClassicElfKnight::Frozen()
	{
		Play(IsFrozen);
		TumblesAbout();
	}

	bool FClassicElfKnight::IsStaggered()
	{
		if (IsDead())
		{
			SetState(Lies);
			return true;
		}
		bool bOver = false;
		if (BeatBegins())
		{
			FaceStriker();
			ThrowByBlow(0.5f, 1.0f, true, true, {0.5f, 0.0f});
			RestartEither(Reels, ReelsElse, 2);
		}
		else if (AnimationOver())
		{
			Posture = AtEase;
			bOver = true;
		}
		MoveBy(KnightRests);
		return bOver;
	}

	bool FClassicElfKnight::FallsToGround()
	{
		enum : uint8 { Starts, IsThrown, Lying = 4, Rising };
		constexpr int32 LiesFor = 0x3C;
		struct FFall
		{
			/** Thrown down, its four animations; else the one it falls by, and how that takes him along. */
			std::array<int16, 4> Thrown;
			int16 Falls;
			std::span<const FClassicStride> Along;
			EShows LiesSo;
		};
		static constexpr std::array<FFall, 5> Falls{{
			{{0x10, 0x12, 0x12, 0x13}, 0, {}, LiesOver}, {{0x10, 0x16, 0x16, 0x17}, 0, {}, LiesBack},
			{{}, SinksDown, KnightFallsFirst, LiesBack}, {{}, CrumplesDown, KnightFallsSecond, LiesOver},
			{{}, TopplesDown, KnightFallsThird, LiesCrumpled}}};
		if (Beat() == Starts && BeatBegins())
		{
			FaceStriker();
			if (Posture < FallsOver)
			{
				Posture = static_cast<uint8>(FallsOver + Draw() % (IsDead() ? 5 : 2));
				if (Sinks <= Posture) { Restart(Falls[Posture - FallsOver].Falls); }
			}
		}
		bool bOver = false;
		if (Beat() < Lying)
		{
			const FFall& Fall = Falls[Posture - FallsOver];
			bool bLies = false;
			if (Sinks <= Posture)
			{
				bLies = AnimationOver();
				if (!bLies) { Stride(Fall.Along); }
			}
			else
			{
				bLies = Blown(Fall.Thrown);
				if (!bLies && Beat() == IsThrown && BeatBegins()) { ThrowByBlow(0.8f, 0.8f, false, true, {0.3f, 0.3f}); }
				if (!bLies && (Beat() == IsThrown || Beat() == IsThrown + 1)) { Press(KeepsFlying); }
			}
			if (bLies)
			{
				Restart(Fall.LiesSo);
				EnterBeat(Lying);
			}
		}
		if (Beat() == Lying && LiesFor <= BeatSteps())
		{
			if (IsDead()) { Leave(Leaves[Variant][0], Leaves[Variant][1]); }
			else { EnterBeat(Rising); }
		}
		if (Beat() == Rising)
		{
			if (!BeatBegins()) { bOver = AnimationOver(); }
			else if (Animation() == LiesBack) { Restart(RisesBack); }
			else if (Animation() == LiesOver) { Restart(RisesOver); }
			else { bOver = true; }
			if (bOver) { Posture = AtEase; }
		}
		MoveBy(KnightRests);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicElfKnight(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicElfKnight>(World, Flags, static_cast<uint8>(std::clamp(Variant, 0, 2)));
	}
}

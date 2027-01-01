#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <array>
#include <cmath>
#include <initializer_list>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/**
	 * A frogger: it sits until she comes near, then croaks, leaps at her once or thrice, hops up to her and licks her with
	 * its tongue, or leaps after her when she is far. Its body is the frog's that a curse makes of her.
	 */
	class FClassicFrogger final : public FClassicFoe
	{
	public:
		FClassicFrogger(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Froggers[0])
		{
			constexpr uint8 LayerOverGround = 4;
			constexpr std::array<float, 4> Shade{32.0f / 255.0f, 200.0f / 255.0f, 160.0f / 255.0f, 1.0f};
			// Its art looks left.
			bOtherWay = true;
			SetLayer(LayerOverGround);
			ShadeIcon(Shade);
		}

	private:
		enum EState : uint8 { Waits, Watches, Croaks, Leaps, LeapsThrice, Licks, Reels, IsThrown, LeapsAndTurns, GoesAfter };
		/** The rows it chooses its next state from: as it sits facing her, and after it reeled. */
		enum ERow : uint8 { AsItSits, AfterReeling };
		enum EShows : int16
		{
			Sitting = 0x03, Croaking = 0x04, TurningAbout = 0x05, Ducking = 0x06, Crouching = 0x07, GettingUp = 0x08, GettingReady = 0x0A,
			GoingUp = 0x0B, ComingDown = 0x0C, Landing = 0x0E, Licking = 0x0F, Reeling = 0x10, Flying = 0x11, Dropping = 0x12, LandingBack = 0x14,
			Righting = 0x15, Hopping = 0x16, IsFrozen = 0x24,
		};
		static constexpr float Gravity = 1.0f, MostFall = 32.0f, Slows = 1.0f;
		/** How far either way it sees her. */
		static constexpr float Sees = 600.0f;
		/** How long it crouches at least before a leap. */
		static constexpr int32 CrouchesFor = 0x1F;
		static constexpr float LeapsOn = 8.0f, LeapsHigh = 20.0f, LeapsLow = 10.0f;

		bool Carry(uint8) override { return false; }
		void Do() override;
		void Choose() override { ChooseBy(Range); }
		void Struck(FClassicCharacter* By) override { Hurt(By, Reels, IsThrown); }
		void IsLetGo(float Towards) override;
		void ShowsFrozen() override { Play(IsFrozen); }

		void ChooseBy(uint8 Row);
		void Watch();
		void LeapAt();
		void LeapThrice();
		void Lick();
		void Reel();
		void Fly();
		void LeapAndTurn();
		void GoAfter();
		/** Readies, leaps so far ahead and so high, comes down and lands; true once it has. */
		bool LeapsBy(float Across, float Up);
	};

	void FClassicFrogger::Do()
	{
		switch (State())
		{
			case Waits:
				Fall(Gravity, MostFall);
				Slow(Slows);
				if (IsWithin(Sees, Sees)) { SetState(Watches); }
				return;
			case Watches: return Watch();
			case Croaks:
				Play(Croaking);
				if (!Fall(Gravity, MostFall)) { return; }
				Slow(Slows);
				if (AnimationOver()) { SetState(Watches); }
				return;
			case Leaps: return LeapAt();
			case LeapsThrice: return LeapThrice();
			case Licks: return Lick();
			case Reels: return Reel();
			case IsThrown: return Fly();
			case LeapsAndTurns: return LeapAndTurn();
			case GoesAfter: return GoAfter();
			default: return;
		}
	}

	void FClassicFrogger::ChooseBy(uint8 Row)
	{
		SetState(PlanOf(static_cast<std::size_t>(Life() * 3 / MostLife()) + static_cast<std::size_t>(Row) * FClassicFoeKind::LivesLeft,
			static_cast<uint32>(Draw())));
	}

	void FClassicFrogger::Watch()
	{
		if (Part() == 0)
		{
			Play(Sitting);
			if (!Fall(Gravity, MostFall)) { return; }
			if (!IsWithin(Sees, Sees)) { return SetState(GoesAfter); }
			if (SideOf(HerX()) == Side) { return ChooseBy(AsItSits); }
			Enter(1);
		}
		if (Begins()) { Face(-Side); }
		Play(TurningAbout);
		if (AnimationOver()) { Enter(0); }
	}

	void FClassicFrogger::LeapAt()
	{
		if (Part() == 0)
		{
			Fall(Gravity, MostFall);
			Face(SideOf(HerX()));
			Slow(Slows);
			Play(Ducking);
			if (AnimationOver()) { Enter(1); }
		}
		if (Part() == 1)
		{
			Fall(Gravity, MostFall);
			Face(SideOf(HerX()));
			Slow(Slows);
			Play(Crouching);
			if (CrouchesFor <= Steps() && AnimationOver()) { Enter(2); }
		}
		if (Part() == 2)
		{
			StrikeWith(FroggerBlows[0]);
			if (LeapsBy(LeapsOn, LeapsHigh)) { Enter(3); }
		}
		if (Part() != 3) { return; }
		Fall(Gravity, MostFall);
		Slow(Slows);
		Play(GettingUp);
		if (AnimationOver()) { SetState(Watches); }
	}

	void FClassicFrogger::LeapThrice()
	{
		enum : uint8 { Ducks, Crouches, First, Second, Third, GetsUp };
		if (Part() == Ducks && Fall(Gravity, MostFall))
		{
			Slow(Slows);
			Face(SideOf(HerX()));
			Play(Ducking);
			if (AnimationOver()) { Enter(Crouches); }
		}
		if (Part() == Crouches)
		{
			Play(Crouching);
			Face(SideOf(HerX()));
			Slow(Slows);
			if (CrouchesFor <= Steps() && AnimationOver()) { Enter(First); }
		}
		// The first two ail her more often than the last.
		for (const uint8 Leap : {First, Second, Third})
		{
			if (Part() != Leap) { continue; }
			StrikeWith(FroggerBlows[Leap == Third ? 0 : 1]);
			if (LeapsBy(LeapsOn, LeapsLow)) { Enter(static_cast<uint8>(Leap + 1)); }
		}
		if (Part() != GetsUp) { return; }
		Slow(Slows);
		Play(GettingUp);
		if (AnimationOver()) { SetState(Watches); }
	}

	void FClassicFrogger::Lick()
	{
		constexpr float LicksWithin = 100.0f;
		constexpr int32 HopsFor = 0xB4;
		AimsAtHer();
		if (Part() == 0 && Fall(Gravity, MostFall))
		{
			if (TurnsToGoal(TurningAbout))
			{
				// It counts its hopping from when it first hops.
				if (Begins()) { Until = Steps(); }
				Play(Hopping);
				Push(1.0f, 1.0f);
				if (IsWithin(LicksWithin, 0.0f)) { Enter(1); }
				else if (HopsFor < Steps() - Until)
				{
					SetAcross(0.0f);
					return SetState(Watches);
				}
			}
		}
		if (Part() != 1) { return; }
		SetAcross(0.0f);
		StrikeWith(FroggerBlows[2]);
		if (Begins()) { Play(Licking); }
		if (AnimationOver()) { SetState(Watches); }
	}

	void FClassicFrogger::Reel()
	{
		constexpr float ReelSlows = 0.5f;
		if (Begins())
		{
			ThrowByBlow(1.0f, 1.0f, true, true);
			Restart(Reeling);
		}
		else
		{
			Fall(Gravity, MostFall);
			Slow(ReelSlows);
		}
		if (AnimationOver()) { ChooseBy(AfterReeling); }
	}

	void FClassicFrogger::Fly()
	{
		enum : uint8 { GoesUp, ComesDown, LiesBack, Rights, GetsUp };
		if (Part() == GoesUp)
		{
			if (Begins())
			{
				Restart(Flying);
				ThrowByBlow(1.0f, 1.0f, false, true);
			}
			if (AnimationOver()) { Enter(ComesDown); }
		}
		if (Part() == ComesDown)
		{
			if (Begins()) { Restart(Dropping); }
			if (Fall(Gravity, MostFall)) { Enter(LiesBack); }
		}
		if (Part() == LiesBack)
		{
			if (Begins())
			{
				SetAcross(0.0f);
				Restart(LandingBack);
			}
			if (AnimationOver())
			{
				if (IsDead()) { return Leave(1, 1); }
				Enter(Rights);
			}
		}
		if (Part() == Rights)
		{
			if (Begins()) { Restart(Righting); }
			if (AnimationOver()) { Enter(GetsUp); }
		}
		if (Part() != GetsUp) { return; }
		if (Begins()) { Restart(GettingUp); }
		if (AnimationOver()) { SetState(Watches); }
	}

	void FClassicFrogger::LeapAndTurn()
	{
		if (Part() == 0 && Fall(Gravity, MostFall))
		{
			Slow(Slows);
			Play(Ducking);
			if (AnimationOver()) { Enter(1); }
		}
		if (Part() == 1)
		{
			Play(Crouching);
			Fall(Gravity, MostFall);
			Slow(Slows);
			if (CrouchesFor <= Steps() && AnimationOver()) { Enter(2); }
		}
		if (Part() == 2)
		{
			StrikeWith(FroggerBlows[0]);
			if (LeapsBy(LeapsOn, LeapsHigh))
			{
				Face(Her() != nullptr ? SideOf(HerX()) : -Side);
				Enter(3);
			}
		}
		if (Part() != 3) { return; }
		Fall(Gravity, MostFall);
		Slow(Slows);
		Play(GettingUp);
		if (AnimationOver()) { SetState(Watches); }
	}

	void FClassicFrogger::GoAfter()
	{
		enum : uint8 { Looks, Turns, Leaps };
		if (Part() == Looks) { Enter(SideOf(HerX()) != Side ? Turns : Leaps); }
		// It turns to where it last went for her, which need not be where she is.
		if (Part() == Turns)
		{
			Slow(Slows);
			if (TurnsTo(SideOf(Goal[0]), TurningAbout)) { Enter(Leaps); }
		}
		if (Part() != Leaps || !LeapsBy(LeapsOn, LeapsLow)) { return; }
		if (IsWithin(Sees, Sees)) { return SetState(Watches); }
		Enter(Looks);
	}

	bool FClassicFrogger::LeapsBy(float Across, float Up)
	{
		enum : uint8 { Readies, Rises, Sinks, Lands };
		Stance.bPassesThrough = true;
		if (Beat() == Readies)
		{
			if (BeatBegins()) { Restart(GettingReady); }
			if (AnimationOver()) { EnterBeat(Rises); }
		}
		if (Beat() == Rises)
		{
			if (BeatBegins())
			{
				Play(GoingUp);
				SetAcross(0.0f);
				SetDown(0.0f);
				Push(Across, Across);
				Lift(-Up);
			}
			const bool bDown = Fall(Gravity, MostFall);
			if (0.0f < Speed[1]) { EnterBeat(Sinks); }
			else if (bDown) { EnterBeat(Lands); }
		}
		if (Beat() == Sinks)
		{
			Play(ComingDown);
			if (Fall(Gravity, MostFall)) { EnterBeat(Lands); }
		}
		if (Beat() != Lands) { return false; }
		Slow(Slows);
		Play(Landing);
		if (!AnimationOver()) { return false; }
		SetAcross(0.0f);
		return true;
	}

	void FClassicFrogger::IsLetGo(float Towards)
	{
		Face(Towards);
		SetAcross(0.0f);
		SetDown(0.0f);
		SetState(IsThrown);
	}

	std::unique_ptr<FClassicFoe> MakeClassicFrogger(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicFrogger>(World, Flags);
	}
}

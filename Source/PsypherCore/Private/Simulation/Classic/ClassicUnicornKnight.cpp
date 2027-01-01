#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/**
	 * The knight on a unicorn: he rides up to her and thrusts his lance, leaps out of sight and comes down on her, or charges
	 * past her. Nothing pushes him off his place, and hardly a blow stops what he is about.
	 */
	class FClassicUnicornKnight final : public FClassicFoe
	{
	public:
		FClassicUnicornKnight(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, UnicornKnights[0])
		{
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetState(Waits);
			SetLayer(LayerOverGround);
		}

	private:
		enum EPlan : uint8 { ThrustsOnce, ThrustsThrice, LeapsOnce, LeapsThrice, ChargesAtHer, Waits };
		enum EMove : uint8 { Stands = 6, Turns, Rides, Thrust, Leap, Charge, Staggers, Lies };
		enum EShows : int16
		{
			TurnsRound = 0x01, Standing = 0x02, Riding = 0x03, StopsShort = 0x04, StopsLong = 0x05, Thrusts = 0x06, ThrustsUp = 0x07,
			LeapBegins = 0x08, Rising = 0x09, Dropping = 0x0A, Lands = 0x0B, ChargeBegins = 0x0C, Charging = 0x0D, ChargeEnds = 0x0E, Halts = 0x0F, Reels = 0x10, Falls = 0x11, FallsFlat = 0x12,
			LiesSo = 0x13, Rises = 0x14, Sinks = 0x15, IsFrozen = 0x16,
		};
		static constexpr uint8 LayerOverGround = 3;
		static constexpr int32 Phozons = 15;

		void Reflect() override { Stance.bHeavy = true; }
		bool Carry(uint8 Number) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override;
		void Frozen() override;
		void ShowsFrozen() override { Play(IsFrozen); }

		/** He rides at her until she is within reach of the lance. */
		void RidesUp();
		bool RidesAbout();
		bool ThrustsLance();
		bool LeapsAtHer();
		bool ChargesOn();
		bool IsStaggered();
		bool FallsToGround();
	};

	bool FClassicUnicornKnight::Carry(uint8 Number)
	{
		constexpr float LanceUpFrom = 70.0f, PastHer = 600.0f;
		constexpr int32 NextThrust = 9, NextLeap = 6, ChargesFor = 0x12B;
		bool bOver = false;
		switch (Number)
		{
			case ThrustsOnce:
			{
				static constexpr uint8 Moves[]{Turns, Rides, Thrust, Stands};
				RidesUp();
				if (Part() == 2 && Her() != nullptr)
				{
					const float Over = Place[1] - Her()->Place[1];
					Hold(0.0f <= Over && (LanceUpFrom <= Over || Draw() % 3 == 0) ? GoesUp : 0u);
				}
				return Row(Moves);
			}
			case ThrustsThrice:
			{
				static constexpr uint8 Moves[]{Turns, Rides, Thrust, Thrust, Thrust};
				RidesUp();
				// Each thrust after the first comes before the one before it is over, the second with the lance up.
				for (uint8 Each = 2; Each <= 4; ++Each)
				{
					if (Part() != Each) { continue; }
					if (Begins()) { Hold(Each == 2 ? 0u : Each == 3 ? GoesUp | Runs : Runs); }
					else if (Each < 4 && KeyBegins(NextThrust)) { Enter(static_cast<uint8>(Each + 1)); }
				}
				return Row(Moves);
			}
			case LeapsOnce:
			{
				static constexpr uint8 Moves[]{Leap, Stands};
				return Row(Moves);
			}
			case LeapsThrice:
			{
				static constexpr uint8 Moves[]{Leap, Leap, Leap, Stands, Stands};
				if (Part() < 2 && !Begins() && Animation() == Lands && KeyBegins(NextLeap)) { Next(); }
				return Row(Moves);
			}
			case ChargesAtHer:
			{
				static constexpr uint8 Moves[]{Turns, Charge, Stands};
				TurnsToHer(0);
				if (Part() == 1 && Steps() <= ChargesFor && !IsWithin(0.0f, PastHer)) { Press(Strikes); }
				return Row(Moves);
			}
			case Waits:
			case Stands:
				if (BeatBegins()) { Play(Standing); }
				else { bOver = AnimationOver(); }
				break;
			case Turns: bOver = TurnsAbout(TurnsRound); break;
			case Rides: return RidesAbout();
			case Thrust: return ThrustsLance();
			case Leap: return LeapsAtHer();
			case Charge: return ChargesOn();
			case Staggers: return IsStaggered();
			case Lies: return FallsToGround();
			default: return false;
		}
		MoveBy(UnicornRests);
		return bOver;
	}

	void FClassicUnicornKnight::Choose()
	{
		constexpr float NearBy = 400.0f, NotFar = 800.0f;
		Range = IsWithin(NearBy, NearBy) ? IsNear : IsWithin(NotFar, NotFar) ? IsMiddling : IsFar;
		NextPlan();
	}

	void FClassicUnicornKnight::RidesUp()
	{
		constexpr int32 RidesFor = 0x12C;
		constexpr float LanceReaches = 300.0f;
		TurnsToHer(0);
		if (Part() == 1 && Steps() <= RidesFor && !IsWithin(LanceReaches, 0.0f)) { Press(WayAhead()); }
	}

	bool FClassicUnicornKnight::RidesAbout()
	{
		enum : uint8 { IsOff, Stops, Rounds };
		constexpr int32 LongKey = 0xD, ShortKey = 2;
		bGrips = true;
		bool bOver = false;
		if (Beat() == IsOff)
		{
			if (BeatBegins())
			{
				if (!Presses(AnyWay)) { return true; }
				Restart(Riding);
			}
			// He comes to rest only with a foot on the ground.
			const bool bGoesOn = Presses(AnyWay) && !PressesBack();
			const bool bLong = !bGoesOn && KeyBegins(LongKey);
			if (!bLong && (bGoesOn || !KeyBegins(ShortKey))) { Stride(UnicornSteps); }
			else
			{
				Play(bLong ? StopsLong : StopsShort);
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
				Restart(TurnsRound);
			}
			bOver = AnimationOver();
		}
		MoveBy(UnicornRests);
		return bOver;
	}

	bool FClassicUnicornKnight::ThrustsLance()
	{
		/** Thrust anew he is in the middle of it at once. */
		constexpr float Anew = 29.0f, AnewUp = 34.0f;
		StrikeWith(UnicornBlows[0]);
		MoveBy(UnicornRests);
		if (Beat() != 0) { return false; }
		if (BeatBegins())
		{
			ForgetMet();
			const bool bUp = Presses(GoesUp);
			Restart(bUp ? ThrustsUp : Thrusts, !Presses(Runs) ? 0.0f : bUp ? AnewUp : Anew);
		}
		return AnimationOver();
	}

	bool FClassicUnicornKnight::LeapsAtHer()
	{
		enum : uint8 { Crouches, GoesOff, ComesDown, IsBack };
		constexpr int32 LiftedFor = 0x3D;
		constexpr float Lifted = -50.0f, Beyond = 80.0f, Farthest = 600.0f;
		static constexpr int16 InTurn[]{LeapBegins, Rising, Dropping, Lands};
		const bool bOver = Blown(InTurn);
		if (Beat() == Crouches && BeatBegins()) { ForgetMet(); }
		if (Beat() == GoesOff)
		{
			if (BeatBegins()) { ShakeView({0.0f, 4.0f, 4.0f, 0.9f, 4}); }
			if (BeatSteps() < LiftedFor) { Lift(Lifted, -Lifted); }
		}
		if (Beat() == ComesDown && BeatBegins() && Her() != nullptr)
		{
			Face(SideOf(HerX()));
			const float Comes = Her()->SideOf(Place[0]) * Beyond + HerX();
			Place[0] = std::fabs(Place[0] - Comes) <= Farthest ? Comes : SideOf(Comes) * Farthest + Place[0];
		}
		if (Beat() == IsBack && BeatBegins()) { ShakeView({10.0f, 8.0f, 8.0f, 0.9f, 0x28}); }
		MoveBy(UnicornLeapsBy);
		if (!Presses(IsDown)) { Stance.bUnhurt = true; }
		StrikeWith(UnicornBlows[1]);
		return bOver;
	}

	bool FClassicUnicornKnight::ChargesOn()
	{
		enum : uint8 { SetsOff, GoesOn, Swings, ComesToRest };
		constexpr int32 IsOffFrom = 0x13, EndsAt = 4;
		constexpr float Faster = 2.0f, Fastest = 12.0f;
		StrikeWith(UnicornBlows[2]);
		bool bOver = false;
		if (Beat() == SetsOff)
		{
			if (BeatBegins()) { Play(ChargeBegins); }
			if (IsOffFrom <= TrackKey()) { Push(Faster, Fastest); }
			if (AnimationOver()) { EnterBeat(GoesOn); }
		}
		if (Beat() == GoesOn)
		{
			const bool bBegun = BeatBegins();
			if (bBegun) { Play(Charging); }
			Push(Faster, Fastest);
			if (!Presses(Strikes) && (bBegun || AnimationOver() || KeyBegins(EndsAt))) { EnterBeat(Swings); }
		}
		if (Beat() == Swings)
		{
			if (BeatBegins()) { Restart(ChargeEnds); }
			else if (AnimationOver()) { EnterBeat(ComesToRest); }
		}
		if (Beat() == ComesToRest)
		{
			if (BeatBegins()) { Play(Halts); }
			bOver = AnimationOver();
		}
		MoveBy(UnicornCharges);
		return bOver;
	}

	void FClassicUnicornKnight::Struck(FClassicCharacter* By)
	{
		LoseLife(By, Staggers);
		if (IsDead()) { SetState(Lies); }
		else if (IsThrownByBlow()) { SetState(Staggers); }
		else if (BlowTaken() != nullptr)
		{
			Speed = {SideOfStriker(false) * (BlowTaken()->Push[0] * 0.5f - 3.0f), 0.0f};
			MoveBy(UnicornRests);
		}
	}

	void FClassicUnicornKnight::Frozen()
	{
		Play(IsFrozen);
		TumblesAbout();
	}

	bool FClassicUnicornKnight::IsStaggered()
	{
		if (Beat() == 0 && BeatBegins())
		{
			Stop();
			const FClassicSkill* Blow = BlowTaken();
			if (Blow != nullptr && !IsThrownByItself()) { return true; }
			FaceStriker();
			Restart(Reels);
			Push(Blow != nullptr ? Blow->Push[0] * 0.5f - 3.0f : -5.0f);
		}
		MoveBy(UnicornRests);
		return AnimationOver();
	}

	bool FClassicUnicornKnight::FallsToGround()
	{
		enum : uint8 { Starts, IsThrown, ComesToLie, Lying, IsUp, SinksDown };
		constexpr int32 OnGroundFrom = 7, LiesFor = 0x3C;
		const FClassicSkill* Blow = BlowTaken();
		bool bOver = false;
		if (Beat() == Starts)
		{
			if (BeatBegins())
			{
				FaceStriker();
				Stop();
				Push((Blow != nullptr ? Blow->Throw[0] * 0.5f : -10.0f) - 3.0f);
				Lift(Blow != nullptr ? Blow->Throw[1] * 0.5f : -10.0f);
			}
			EnterBeat(IsThrown);
		}
		if (Beat() == IsThrown)
		{
			if (!BeatBegins())
			{
				if (OnGroundFrom <= TrackKey() && Presses(IsDown)) { EnterBeat(ComesToLie); }
			}
			else if (Blow != nullptr && (Blow->Ways & FClassicSkill::Throws) != 0) { Restart(Falls); }
			else { EnterBeat(SinksDown); }
		}
		if (Beat() == ComesToLie)
		{
			if (BeatBegins()) { Play(FallsFlat); }
			if (AnimationOver()) { EnterBeat(Lying); }
		}
		if (Beat() == SinksDown)
		{
			if (BeatBegins())
			{
				Stop();
				Play(Sinks);
			}
			if (AnimationOver()) { EnterBeat(Lying); }
		}
		if (Beat() == Lying)
		{
			if (BeatBegins()) { Play(LiesSo); }
			if (LiesFor < BeatSteps())
			{
				if (IsDead()) { Leave(Phozons, Phozons); }
				else { EnterBeat(IsUp); }
			}
		}
		if (Beat() == IsUp)
		{
			if (BeatBegins()) { Play(Rises); }
			bOver = AnimationOver();
		}
		MoveBy(UnicornRests);
		return bOver;
	}


	std::unique_ptr<FClassicFoe> MakeClassicUnicornKnight(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicUnicornKnight>(World, Flags);
	}
}

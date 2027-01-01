#include "Simulation/Classic/ClassicLeavanthan.h"

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr FClassicFoeKind PartKind{ClassicFoeKinds::LeavanthanPart, {100, 100, 10, 60, 13, 0}, Leavanthans[0].Art, {}};
		/** How large he is seen where what is seen is as near as it is by itself. */
		constexpr float Large = 0.6666667f;
		constexpr std::size_t AtEgg = 1, AtCrown = 2;

		uint8 LayerOf(uint8 Is)
		{
			using FPart = FClassicLeavanthanPart;
			switch (Is)
			{
				case FPart::Tail:
				case FPart::Back:
				case FPart::Bolt: return 5;
				case FPart::Sign: return 7;
				case FPart::Spark:
				case FPart::Bullet: return 6;
				default: return 3;
			}
		}
	}

	FClassicLeavanthanPart::FClassicLeavanthanPart(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicLeavanthan& InOf, uint8 InIs)
		: FClassicFoe(InWorld, InFlags, PartKind), Is(InIs), Of(InOf)
	{
		bNoShadow = bLeavesArea = bHidesLife = bIsFooting = true;
		SetLayer(LayerOf(Is));
		if (Is <= LastBelow) { FClassicLeavanthan::PutInPlace(*this, Is); }
		SetState(Is);
	}

	void FClassicLeavanthanPart::PutInView(bool bRightly)
	{
		const FPoint Middle = World.FromScreen ? World.FromScreen({0.0f, 0.0f}) : World.View;
		Place = {bRightly ? Middle[0] : Middle[1], Middle[1]};
	}

	void FClassicLeavanthanPart::Reflect()
	{
		bGroundless = Stance.bPassesThrough = Stance.bHeavy = true;
		if (Is <= LastBelow && Of.IsPartThere(Is) == FClassicLeavanthan::HasNoFloors) { Stance.bLaysNoFloors = true; }
		if (Is != Bullet) { Stance.bUnhurt = true; }
	}

	bool FClassicLeavanthanPart::Carry(uint8)
	{
		switch (Is)
		{
			case 6:
			case 8: Play(LyingAcross); break;
			case 7:
			case 9: Play(LyingAlong); break;
			case LastBelow: Play(Ending); break;
			case Tail: BeTail(); break;
			case Back: BeBack(); break;
			case Sign: BeSign(); break;
			case Bolt: BeBolt(); break;
			case Spark: BeSpark(); break;
			case Bullet: BeBullet(); break;
			default: Wind(); break;
		}
		return false;
	}

	void FClassicLeavanthanPart::Prepare(bool bHeld)
	{
		if (Is == Sign && !IsWaiting()) { PutInView(World.Mends.bFlashesFillView); }
		FClassicFoe::Prepare(bHeld);
	}

	bool FClassicLeavanthanPart::IsAtRest()
	{
		if (!IsWaiting())
		{
			bHidden = false;
			return false;
		}
		if (BeatBegins()) { bHidden = true; }
		return true;
	}

	void FClassicLeavanthanPart::ComesToRest()
	{
		ToldBy = Nobody;
		EnterBeat(Waits);
	}

	void FClassicLeavanthanPart::Wind()
	{
		if (Part() == 0)
		{
			Restart(Winding);
			Enter(1);
		}
		if (AnimationOver()) { Play(Winding); }
	}

	void FClassicLeavanthanPart::BeTail()
	{
		constexpr uint8 BehindAll = 2, BeforeHer = 5;
		constexpr int32 ComesRound = 2;
		if (!IsAtRest())
		{
			if (Beat() == IsTold)
			{
				Restart(Swinging);
				EnterBeat(Strikes);
			}
			if (Beat() == IsDone || (Beat() == Strikes && AnimationOver())) { ComesToRest(); }
		}
		SetLayer(TrackKey() < ComesRound ? BehindAll : BeforeHer);
		if (!IsWaiting()) { StrikeWith(LeavanthanBlows[FClassicLeavanthan::OfTail]); }
	}

	void FClassicLeavanthanPart::BeBack()
	{
		bGuards = true;
		if (IsAtRest()) { return; }
		if (Beat() == IsTold)
		{
			Restart(Lifting);
			EnterBeat(Strikes);
		}
		if (Beat() == Strikes && AnimationOver()) { EnterBeat(GoesOut); }
		if (Beat() == IsDone) { return ComesToRest(); }
		StrikeWith(LeavanthanBlows[FClassicLeavanthan::OfBack]);
	}

	void FClassicLeavanthanPart::BeSign()
	{
		constexpr int32 SignsNow = 8;
		Scale = {Large / Of.ZoomSeen(), Large / Of.ZoomSeen()};
		if (IsAtRest()) { return; }
		if (Beat() == IsTold)
		{
			Restart(Signing);
			EnterBeat(Strikes);
		}
		if (Beat() == Strikes && KeyBegins(SignsNow)) { EnterBeat(GoesOut); }
		if (Beat() == IsDone || (Beat() == GoesOut && AnimationOver())) { ComesToRest(); }
	}

	void FClassicLeavanthanPart::BeBolt()
	{
		if (IsAtRest()) { return; }
		if (Beat() == IsTold)
		{
			Restart(Flashing);
			EnterBeat(Strikes);
		}
		if (Beat() == IsDone || (Beat() == Strikes && AnimationOver())) { return ComesToRest(); }
		StrikeWith(LeavanthanBlows[FClassicLeavanthan::OfBolt]);
	}

	void FClassicLeavanthanPart::BeSpark()
	{
		constexpr int32 DiesDown = 3, LastThatStrikes = 4;
		if (IsAtRest()) { return; }
		if (Beat() == IsTold)
		{
			Restart(Sparking);
			EnterBeat(Strikes);
		}
		if (Beat() == Strikes && KeyBegins(DiesDown)) { EnterBeat(GoesOut); }
		if (Beat() == GoesOut)
		{
			if (BeatBegins()) { Restart(SparkDying); }
			if (LastThatStrikes < TrackKey()) { Stance.bHarmless = true; }
			if (AnimationOver()) { return ComesToRest(); }
		}
		if (Beat() == IsDone) { return ComesToRest(); }
		StrikeWith(LeavanthanBlows[FClassicLeavanthan::OfSpark]);
	}

	void FClassicLeavanthanPart::BeBullet()
	{
		constexpr int32 BurstsNow = 0x11;
		constexpr float TremblesAcross = 2.0f, TremblesDown = 1.3f;
		if (IsAtRest()) { return; }
		if (Beat() == IsTold)
		{
			Restart(Flying);
			EnterBeat(Strikes);
		}
		else if (Beat() == GoesOut)
		{
			if (BeatBegins()) { Restart(Dispersing); }
			if (AnimationOver()) { return ComesToRest(); }
		}
		else if (Beat() == Swells)
		{
			if (BeatBegins()) { Restart(Bursting); }
			if (KeyBegins(BurstsNow, 1)) { EnterBeat(Bursts); }
			else
			{
				Place[0] += Between(TremblesAcross, -TremblesAcross);
				Place[1] += Between(TremblesDown, -TremblesDown);
			}
		}
		if (Beat() == IsDone || (Beat() == Bursts && AnimationOver())) { return ComesToRest(); }
		StrikeWith(LeavanthanBlows[Beat() == Bursts ? FClassicLeavanthan::OfBurst : FClassicLeavanthan::OfBullet]);
	}

	void FClassicLeavanthanPart::Struck(FClassicCharacter*)
	{
		if (Is == Bullet && (Beat() == Strikes || Beat() == Swells || Beat() == Bursts)) { EnterBeat(GoesOut); }
	}

	void FClassicLeavanthanPart::HasMet(FClassicCharacter& Whom)
	{
		const bool bIsShe = &Whom == Her();
		if (ToldBy != Nobody && bIsShe) { Of.HasMetHerBy(ToldBy); }
		if (Is == Bullet && Beat() != GoesOut && Beat() != Bursts) { EnterBeat(GoesOut); }
		if (bIsShe && (Is == Tail || Is == Bolt)) { Of.Begin(FClassicLeavanthan::Shakes); }
	}

	FClassicLeavanthanBox::FClassicLeavanthanBox(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicLeavanthan& InOf, bool bInCrown)
		: FClassicFoe(InWorld, InFlags, Leavanthans[bInCrown ? 2 : 1]), Of(InOf), bCrown(bInCrown), MendsIn(bInCrown ? MendsEvery : 0)
	{
		bNoShadow = true;
	}

	void FClassicLeavanthanBox::Do()
	{
		constexpr float Mends = 0.15f;
		Play(0);
		if (const std::optional<FPoint> At = Of.Mark(bCrown ? AtCrown : AtEgg))
		{
			Side = Of.Side;
			Place = {World.Around(Of.Side * ((*At)[0] - Of.Place[0]) + Of.Place[0]), (*At)[1] - Of.Place[1] + Of.Place[1]};
		}
		if (bCrown && !IsDead() && MendsIn == 0)
		{
			Mend(TruncateToInt32(static_cast<float>(MostLife()) * Mends), false);
			MendsIn = MendsEvery;
		}
		if (MendsIn != 0) { --MendsIn; }
	}

	void FClassicLeavanthanBox::Struck(FClassicCharacter* By)
	{
		MendsIn = MendsEvery;
		if (By != nullptr) { LoseLife(By, NoState); }
		Of.IsStruckAt(*this, bCrown);
	}
}

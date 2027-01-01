#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"

#include <array>
#include <cmath>
#include <iterator>
#include <memory>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr FClassicArtFiles ArtsOfThings[]{{"SALAMANDER.MBS", "SALAMANDER.FTX"}, {"SALAMANDERELDER.MBS", "SALAMANDERELDER.FTX"}};
		constexpr float ElderIsLarger = 1.25f;
		/** The elder does what it waits for in so much of the time. */
		constexpr float ElderWaits = 0.3f;

		enum EBlow : std::size_t { Fire = 0, BallInFlight = 2, BallOnGround = 4, Pillar = 6 };

		/** An effect of a salamander's art at a place beside it, or beside what it let go. */
		FClassicEffect& ShowsBeside(FClassicWorld& World, const FClassicActor& Of, bool bElder, int32 Animation, const std::array<float, 2>& Off)
		{
			constexpr uint8 OverAll = 7;
			FClassicEffect& Its = World.Effects.emplace_back();
			Its.Of = &Of;
			Its.Picture.Use(World.FindArt(ArtsOfThings[bElder ? 1 : 0]));
			Its.Picture.Set(Animation);
			Its.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + OverAll);
			Its.Place = {Of.Side * Off[0] + Of.Place[0], Of.Place[1] + Off[1]};
			Its.bMirrored = Of.Side < 0.0f;
			if (bElder) { Its.Larger = ElderIsLarger; }
			return Its;
		}
	}

	/** What a salamander lets go: fire that flies on level, a ball that falls in an arc and burns where it lies, or a pillar of fire. */
	class FClassicSalamanderThing final : public FClassicFoe
	{
	public:
		enum EIs : uint8 { IsFire = 0x0A, IsBall, IsPillar };

		FClassicSalamanderThing(FClassicWorld& World, const FClassicFlags& Flags, EIs InIs, bool bInElder)
			: FClassicFoe(World, Flags, ItsKinds[bInElder ? 1 : 0]), Is(InIs), bElder(bInElder)
		{
			constexpr uint8 LayerOfThem = 5;
			if (Is == IsFire) { Press(SlowsAloft); }
			if (Is == IsBall) { Press(FallsDown | SlowsDown | SlowsAloft); }
			SetState(Is);
			SetLayer(LayerOfThem);
			// The game draws for each of them too how long a salamander waits before it spits.
			Draw();
		}

	private:
		enum EBeat : uint8 { Flies, Lies, GoesOut, IsOver = 0x0A };
		enum EShows : int16 { Flying = 0x12, Trail = 0x14, Bursting = 0x15, Splash = 0x16, Burning = 0x17, BurningElse = 0x19, Rising = 0x1B };
		static constexpr FClassicKind Body{100, 100, 10, 60, 13, 0};
		static constexpr FClassicFoeKind ItsKinds[]{{ClassicFoeKinds::Salamander, Body, ArtsOfThings[0]}, {ClassicFoeKinds::Salamander, Body, ArtsOfThings[1]}};

		void Reflect() override { Stance.bPassesThrough = true; }
		bool Carry(uint8 Number) override;
		void Choose() override {}
		void Struck(FClassicCharacter*) override { Breaks(); }
		void HasMet(FClassicCharacter&) override { Breaks(); }
		/** Whatever it meets puts out the fire, and the ball; not the pillar. */
		void Breaks();
		/** It bursts: from now on it does no harm. */
		void Bursts();

		void BeFire();
		void BeBall();
		void BePillar();
		void StrikeAs(EBlow Which) { StrikeWith(SalamanderBlows[Which + (bElder ? 1u : 0u)]); }

		EIs Is;
		bool bElder;
	};

	void FClassicSalamanderThing::Bursts()
	{
		SetState(IsFire);
		EnterBeat(IsOver);
		Stance.bHarmless = true;
	}

	void FClassicSalamanderThing::Breaks()
	{
		if (Is == IsPillar) { return; }
		if (Is == IsBall && Beat() != Flies)
		{
			// The game asks nothing more here: a ball met once more as it bursts in the air never goes out.
			Stance.bHarmless = true;
			EnterBeat(GoesOut);
			return;
		}
		Bursts();
	}

	bool FClassicSalamanderThing::Carry(uint8 Number)
	{
		switch (Number)
		{
			case IsFire: BeFire(); break;
			case IsBall: BeBall(); break;
			case IsPillar: BePillar(); break;
			default: break;
		}
		return false;
	}

	void FClassicSalamanderThing::BeFire()
	{
		constexpr int32 FliesFor = 180, TrailsEvery = 10;
		constexpr float Fades = 0.04f;
		if (Beat() == Flies)
		{
			if (BeatBegins())
			{
				Restart(Flying);
				Until = 0;
				Push(SalamanderFireFlies.Gain, SalamanderFireFlies.Most);
			}
			if (Until < FliesFor) { ++Until; }
			else
			{
				Stance.bHarmless = true;
				if (FadeAway(Fades)) { LeaveAtOnce(0, 0); }
			}
			if (Landed()) { Bursts(); }
			else if (BeatSteps() % TrailsEvery == 0) { ShowsBeside(World, *this, bElder, Trail - (Draw() & 1), {}); }
		}
		if (Beat() == IsOver)
		{
			Stance.bHarmless = true;
			if (BeatBegins())
			{
				Restart(Bursting);
				Stop();
				Tilt = 0.0f;
			}
			if (AnimationOver()) { LeaveAtOnce(0, 0); }
		}
		else { MoveBy(SalamanderFireFlies); }
		StrikeAs(Fire);
	}

	void FClassicSalamanderThing::BeBall()
	{
		constexpr std::array<float, 3> Fast{10.0f, 8.0f, 6.0f};
		constexpr int32 LiesFor = 180;
		if (Beat() == Flies)
		{
			if (BeatBegins())
			{
				Restart(Flying);
				const float Speeds = Fast[Pick({3, 2, 1})], Angle = Tilt * Side;
				Push(Cosf(Angle) * Speeds);
				Lift(Sinf(Angle) * Speeds);
			}
			if (!JustStood() && !Landed()) { StrikeAs(BallInFlight); }
			else
			{
				ShowsBeside(World, *this, bElder, Splash, {});
				EnterBeat(Lies);
			}
		}
		if (Beat() == Lies)
		{
			if (BeatBegins())
			{
				Rest();
				Tilt = 0.0f;
				Restart(Pick({1, 1}) == 0 ? Burning : BurningElse);
			}
			if (LiesFor <= BeatSteps()) { EnterBeat(GoesOut); }
			StrikeAs(BallOnGround);
		}
		if (Beat() == GoesOut)
		{
			Stance.bHarmless = true;
			// Each way of burning has its end right after it.
			if (BeatBegins()) { Restart(Animation() + 1); }
			else if (AnimationOver()) { LeaveAtOnce(0, 0); }
			StrikeAs(BallOnGround);
		}
		MoveBy(SalamanderBallFalls);
	}

	void FClassicSalamanderThing::BePillar()
	{
		if (Beat() == Flies)
		{
			if (BeatBegins()) { Restart(Rising); }
			else if (AnimationOver()) { LeaveAtOnce(0, 0); }
		}
		StrikeAs(Pillar);
	}

	/**
	 * A salamander: it goes from one place about her to another, and from time to time spits its fire at her, level or in an arc, or
	 * has it rise from under it.
	 */
	class FClassicSalamander final : public FClassicFoe
	{
	public:
		FClassicSalamander(FClassicWorld& World, const FClassicFlags& Flags, bool bInElder)
			: FClassicFoe(World, Flags, Salamanders[bInElder ? 1 : 0]), bElder(bInElder)
		{
			constexpr uint8 LayerOfThem = 5, LayerOfElders = 4;
			constexpr float Soonest = 180.0f, Latest = 480.0f;
			Press(FallsDown | SlowsDown | SlowsAloft);
			if (bElder) { Scale = {ElderIsLarger, ElderIsLarger}; }
			SetLayer(bElder ? LayerOfElders : LayerOfThem);
			Play(Standing);
			UntilFire = TruncateToInt32(Between(Soonest, Latest));
		}

	private:
		enum EPlan : uint8 { StaysThere, GoesAboutHer, SpitsAtHer };
		enum EMove : uint8 { Stands = 3, Turns, Goes, Spits, RaisesFire, Staggers, IsThrown };
		enum EShows : int16
		{
			Standing, StandingElse, LookingUp, LookingDown, TurningRound, Going, Stopping, SpittingLevel, SpittingUp, FireBegins, FireEnds,
			Staggering, Thrown, Landing, LiesDead, GettingUp, IsFrozen,
		};

		void Reflect() override { if (0 < UntilFire) { --UntilFire; } }
		void Choose() override;
		bool Carry(uint8 Number) override;
		void Struck(FClassicCharacter* By) override { Hurt(By, Staggers, IsThrown); }
		void ShowsFrozen() override { Play(IsFrozen); }
		int32 RestsFor() override;

		/** The elder waits less. */
		int32 ItsOwn(int32 Steps) const { return bElder ? TruncateToInt32(static_cast<float>(Steps) * ElderWaits) : Steps; }
		/** A part in which it rests for as long as she is before it, and then goes on to the next. */
		void RestsBeforeHer(uint8 InPart, bool bAsLongAs = true);

		bool StayThere();
		bool GoAboutHer();
		bool SpitAtHer();
		/** What it does at her: its fire from under it, or that it spits, level or up. */
		void ChoosesFire();

		bool Stand();
		bool Go();
		bool Spit();
		void LetFireGo();
		bool RaiseFire();
		bool Stagger();
		bool Fly();

		bool bElder;
		/** So long until it spits again. */
		int32 UntilFire = 0;
	};

	void FClassicSalamander::Choose()
	{
		constexpr float Nearby = 400.0f, FromThere = 401.0f;
		constexpr int32 Usually = 100;
		if (UntilFire != 0)
		{
			const int32 More = OffHer() <= Nearby ? TruncateToInt32(FromThere - OffHer()) : 1;
			// The game draws here between this and nothing else.
			Pick({Usually, More});
			SetState(GoesAboutHer);
			return;
		}
		constexpr std::array<int32, 3> Waits{600, 360, 180};
		UntilFire = ItsOwn(Waits[Pick({3, 2, 1})]);
		SetState(SpitsAtHer);
	}

	int32 FClassicSalamander::RestsFor()
	{
		constexpr float FarOff = 1200.0f, Nearby = 400.0f;
		constexpr std::array<int32, 3> Rests{420, 180, 60};
		const float Off = OffHer();
		return ItsOwn(Rests[FarOff < Off ? Pick({3, 1, 0}) : Nearby < Off ? Pick({1, 2, 1}) : Pick({0, 1, 3})]);
	}

	void FClassicSalamander::RestsBeforeHer(uint8 InPart, bool bAsLongAs)
	{
		constexpr int32 Shortly = 60;
		if (Part() != InPart) { return; }
		if (Begins())
		{
			Hold(0);
			Until = bAsLongAs ? RestsFor() : Shortly;
			AimsAtHer();
		}
		if (Steps() < Until && WayAhead() == WayTo(HerX())) { Press(GoesOn); }
		else { Next(); }
	}

	bool FClassicSalamander::Carry(uint8 Number)
	{
		switch (Number)
		{
			case StaysThere: return StayThere();
			case GoesAboutHer: return GoAboutHer();
			case SpitsAtHer: return SpitAtHer();
			case Stands: return Stand();
			case Turns:
			{
				const bool bOver = TurnsAbout(TurningRound);
				MoveBy(SalamanderMoves);
				return bOver;
			}
			case Goes: return Go();
			case Spits: return Spit();
			case RaisesFire: return RaiseFire();
			case Staggers: return Stagger();
			case IsThrown: return Fly();
			default: return false;
		}
	}

	bool FClassicSalamander::StayThere()
	{
		enum : uint8 { TurnsFirst, LooksAbout, TurnsAgain, Rests };
		static constexpr uint8 Moves[]{Turns, Stands, Turns, Stands};
		TurnsToHer(TurnsFirst);
		if (Part() == LooksAbout && Begins())
		{
			switch (Pick({1, 1, 3}))
			{
				case 0: Hold(GoesDown); break;
				case 1: Hold(GoesUp); break;
				default: Next(); break;
			}
		}
		TurnsToHer(TurnsAgain);
		RestsBeforeHer(Rests);
		return Row(Moves);
	}

	bool FClassicSalamander::GoAboutHer()
	{
		enum : uint8 { TurnsFirst, Rests, Decides, TurnsThere, GoesThere, TurnsAgain, RestsAgain };
		static constexpr uint8 Moves[]{Turns, Stands, StaysThere, Turns, Goes, Turns, Stands};
		/** Before and behind her, near and far; as high as she is. */
		static constexpr FZone Lanes[]{{80.0f, -Boundless, 150.0f, Boundless}, {-120.0f, -Boundless, -70.0f, Boundless},
			{400.0f, -Boundless, 500.0f, Boundless}, {-500.0f, -Boundless, -400.0f, Boundless}};
		constexpr int32 GoesFor = 300;
		constexpr float Slows = 0.5f, IsThere = 5.0f;
		TurnsToHer(TurnsFirst);
		RestsBeforeHer(Rests, false);
		if (Part() == Decides)
		{
			const FClassicCharacter& She = *Her();
			std::array<int32, std::size(Lanes)> Weighs{};
			for (std::size_t Each = 0; Each < Weighs.size(); ++Each) { Weighs[Each] = Lanes[Each].Holds(She.Place, She.Side, Place) ? 0 : 1; }
			Goal = PlaceIn(Lanes[Pick({Weighs[0], Weighs[1], Weighs[2], Weighs[3]})], She.Side, She.Place);
			Next();
		}
		if (Part() == TurnsThere && Begins()) { Press(WayTo(Goal[0])); }
		if (Part() == GoesThere)
		{
			if (Begins())
			{
				Hold(WayTo(Goal[0]));
				Until = GoesFor;
			}
			if (Presses(AnyWay))
			{
				const float Fast = std::fabs(Speed[0]), Brakes = Fast * (Fast / Slows - 1.0f) * 0.5f, Off = std::fabs(Place[0] - Goal[0]);
				if (Off <= Brakes || (Brakes < IsThere && Off < IsThere) || Until < BeatSteps()) { Hold(0); }
			}
		}
		TurnsToHer(TurnsAgain);
		RestsBeforeHer(RestsAgain);
		return Row(Moves);
	}

	void FClassicSalamander::ChoosesFire()
	{
		static constexpr FZone OverIt{50.0f, -200.0f, 200.0f, 50.0f};
		constexpr float FarOff = 600.0f, Much = 20.0f;
		constexpr int32 SheIsThere = 15;
		const float Off = OffHer(), Lower = Place[1] - Her()->Place[1];
		std::array<int32, 3> Weighs{1, 3, 5};
		if (Off <= FarOff) { Weighs = {TruncateToInt32(Off / -100.0f + 7.0f), 4, 1}; }
		if (HasHerIn(OverIt)) { Weighs[0] = SheIsThere; }
		if (Much < Lower) { Weighs[2] = TruncateToInt32(static_cast<float>(Weighs[2]) + Lower / Much); }
		constexpr uint8 ToSpit = 2, FromUnderIt = 4;
		switch (Pick({Weighs[0], Weighs[1], Weighs[2]}))
		{
			case 0: Enter(FromUnderIt); break;
			case 1: Enter(ToSpit); break;
			default:
				Enter(ToSpit);
				Hold(GoesUp);
				break;
		}
	}

	bool FClassicSalamander::SpitAtHer()
	{
		enum : uint8 { TurnsFirst, Decides, SpitsNow, HasSpat, FromUnderIt, Rests };
		static constexpr uint8 Moves[]{Turns, StaysThere, Spits, StaysThere, RaisesFire, Stands};
		TurnsToHer(TurnsFirst);
		if (Part() == Decides) { ChoosesFire(); }
		if (Part() == HasSpat) { Enter(Rests); }
		if (Part() == FromUnderIt)
		{
			constexpr std::array<int32, 3> Burns{180, 60, 15};
			if (Begins())
			{
				Until = Burns[Pick({2, 4, 1})];
				Hold(Strikes);
			}
			if (Beat() == 1 && Until < BeatSteps()) { Hold(0); }
		}
		RestsBeforeHer(Rests);
		return Row(Moves);
	}

	bool FClassicSalamander::Stand()
	{
		constexpr int32 ElseOnceIn = 5;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				const uint32 Pressed = Presses() & (AnyWay | GoesUp | GoesDown);
				const int32 Shows = Pressed == GoesDown ? LookingDown : Pressed == GoesUp ? LookingUp : Standing;
				if (Animation() != Standing) { Restart(Shows); }
				else if (Shows == Standing) { RestartEither(Standing, StandingElse, ElseOnceIn); }
				else { Play(Shows); }
			}
			else { bOver = AnimationOver(); }
		}
		MoveBy(SalamanderMoves);
		return bOver && !Presses(GoesOn);
	}

	bool FClassicSalamander::Go()
	{
		enum : uint8 { SetsOut, GoesOnward, Stops };
		constexpr int32 IsOff = 4;
		bool bOver = false;
		if (Beat() == SetsOut)
		{
			if (BeatBegins())
			{
				if ((Presses() & AnyWay) != WayAhead()) { return true; }
				Restart(Going);
			}
			if (KeyBegins(IsOff)) { EnterBeat(GoesOnward); }
			else { Push(SalamanderMoves.Gain, SalamanderMoves.Most); }
		}
		if (Beat() == GoesOnward)
		{
			if ((Presses() & AnyWay) == WayAhead()) { Push(SalamanderMoves.Gain, SalamanderMoves.Most); }
			else { EnterBeat(Stops); }
		}
		if (Beat() == Stops)
		{
			if (BeatBegins()) { Restart(Stopping); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(SalamanderMoves);
		return bOver;
	}

	bool FClassicSalamander::Spit()
	{
		constexpr int32 LetsGo = 6;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Restart(Presses(GoesUp) ? SpittingUp : SpittingLevel); }
			if (KeyBegins(LetsGo)) { LetFireGo(); }
			bOver = AnimationOver();
		}
		MoveBy(SalamanderMoves);
		return bOver;
	}

	void FClassicSalamander::LetFireGo()
	{
		constexpr int32 Spark = 0x11;
		constexpr float Up = -0.7853982f;
		const bool bLevel = Animation() == SpittingLevel;
		const FPoint From = bLevel ? FPoint{100.0f, -100.0f} : FPoint{80.0f, -160.0f}, Off{Scale[0] * From[0], Scale[0] * From[1]};
		const float Angle = (bLevel ? 0.0f : Up) * Side;
		ShowsBeside(World, *this, bElder, Spark, Off).Turn = Angle;
		using EIs = FClassicSalamanderThing::EIs;
		FClassicActor& Let = World.Add(std::make_unique<FClassicSalamanderThing>(World, Flags, bLevel ? EIs::IsFire : EIs::IsBall, bElder));
		Let.Face(Side);
		Let.Place = {Side * Off[0] + Place[0], Place[1] + Off[1]};
		Let.Tilt = Angle;
		Let.Scale = Scale;
	}

	bool FClassicSalamander::RaiseFire()
	{
		enum : uint8 { Begun, Burns, Ends };
		constexpr int32 LetsItGo = 3, HasBegun = 9;
		bool bOver = false;
		if (Beat() == Begun)
		{
			if (BeatBegins()) { Restart(FireBegins); }
			else if (KeyBegins(HasBegun)) { EnterBeat(Burns); }
			if (KeyBegins(LetsItGo))
			{
				FClassicActor& Raised = World.Add(std::make_unique<FClassicSalamanderThing>(World, Flags, FClassicSalamanderThing::EIs::IsPillar, bElder));
				Raised.Face(Side);
				Raised.Place = Place;
				Raised.Scale = Scale;
			}
		}
		if (Beat() == Burns && !Presses(Strikes)) { EnterBeat(Ends); }
		if (Beat() == Ends)
		{
			if (BeatBegins()) { Restart(FireEnds); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(SalamanderMoves);
		return bOver;
	}

	bool FClassicSalamander::Stagger()
	{
		bool bOver = false;
		if (BeatBegins())
		{
			FaceStriker();
			ThrowByBlow(0.7f, 0.7f, true, true, {0.1f, 0.0f});
			Restart(Staggering);
		}
		else { bOver = AnimationOver(); }
		MoveBy(SalamanderMoves);
		return bOver;
	}

	bool FClassicSalamander::Fly()
	{
		enum : uint8 { IsFlying, Lands, Lies, Rises };
		constexpr int32 LiesFor = 60, Phozons = 1, OfElders = 3;
		if (Beat() == IsFlying)
		{
			if (BeatBegins())
			{
				FaceStriker();
				ThrowByBlow(0.8f, 0.8f, false, true, {0.2f, 0.2f});
				Restart(Thrown);
			}
			if (Landed()) { EnterBeat(Lands); }
			else { Press(KeepsFlying); }
		}
		if (Beat() == Lands)
		{
			if (BeatBegins()) { Restart(Landing); }
			if (AnimationOver()) { EnterBeat(Lies); }
		}
		if (Beat() == Lies)
		{
			if ((BeatBegins() && IsDead()) || LiesFor <= BeatSteps()) { EnterBeat(Rises); }
		}
		bool bOver = false;
		if (Beat() == Rises)
		{
			if (BeatBegins()) { Restart(IsDead() ? LiesDead : GettingUp); }
			else if (AnimationOver())
			{
				bOver = true;
				const int32 Many = bElder ? OfElders : Phozons;
				if (IsDead()) { Leave(Many, Many); }
			}
		}
		MoveBy(SalamanderMoves);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicSalamander(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		using EIs = FClassicSalamanderThing::EIs;
		const bool bElder = (Variant & 1) != 0;
		if (Variant < 2) { return std::make_unique<FClassicSalamander>(World, Flags, bElder); }
		return std::make_unique<FClassicSalamanderThing>(World, Flags, Variant < 4 ? EIs::IsFire : Variant < 6 ? EIs::IsBall : EIs::IsPillar, bElder);
	}
}

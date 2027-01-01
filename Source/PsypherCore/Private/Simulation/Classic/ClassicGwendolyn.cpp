#include "Simulation/Classic/ClassicCast.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles Art{"GWENDLYN.MBP", "GWENDLYN.FTP"};
		constexpr FClassicIconFiles Icon{{"GWENDLYN_ICON.MBS", "GWENDLYN_ICON.FTX"}, -13};

		constexpr FClassicPace GwendolynPace{{0.5f, 0.5f}, {10.0f, 12.0f}, 2.0f, 0.7f, 32.0f, 0.3f};

		constexpr FClassicKind GwendolynKind{.Life = 90, .Firmness = 100, .Unrest = 3, .Halt = 60, .Nature = 5, .Character = 6};

		constexpr FClassicSkill First{8, 4, 0, 4, 4, 0, 100.0f, {-10.0f, 0.0f}, {-10.0f, -10.0f}, 2, 0x15};
		constexpr FClassicSkill Second{12, 4, 0, 4, 4, 0, 100.0f, {-10.0f, 0.0f}, {-10.0f, -10.0f}, 5, 0x15};
		constexpr FClassicSkill Third{20, 4, 0, 4, 4, 0, 100.0f, {-10.0f, 0.0f}, {-10.0f, -10.0f}, 8, 0x15};
		constexpr FClassicSkill Whirl{1, 0, 0, 2, 2, 0, 100.0f, {}, {0.0f, -15.0f}};
		constexpr FClassicSkill WhirlOn{1, 0, 0, 2, 2, 0, 100.0f, {}, {0.0f, -15.0f}};
		constexpr FClassicSkill Last{36, 4, 180, 20, 20, 0, 100.0f, {-15.0f, 0.0f}, {-5.0f, -15.0f}, 13, 0x15, 0x21};
		constexpr FClassicSkill AirFirst{10, 4, 0, 4, 8, 0, 100.0f, {-5.0f, 0.0f}, {-10.0f, -10.0f}, 2, 0x15};
		constexpr FClassicSkill AirSecond{12, 4, 0, 4, 8, 0, 100.0f, {-5.0f, 0.0f}, {-10.0f, -10.0f}, 5, 0x15};
		constexpr FClassicSkill AirThird{14, 4, 0, 4, 8, 0, 100.0f, {-5.0f, 0.0f}, {-10.0f, -10.0f}, 8, 0x15};
		constexpr FClassicSkill AirWhirl{2, 4, 0, 2, 8, 0, 100.0f, {}, {-10.0f, -10.0f}, 0, 0x15};
		constexpr FClassicSkill AirLast{32, 4, 30, 10, 10, 0, 100.0f, {-15.0f, 0.0f}, {-10.0f, -10.0f}, 13, 0x15, 0x21};
		constexpr FClassicSkill LowBlow{15, 0x1C, 120, 20, 20, 0, 100.0f, {-5.0f, 0.0f}, {-10.0f, -10.0f}, 30, 0x15, 0x81};
		constexpr FClassicSkill DiveBlow{10, 0, 0, 4, 4, 0, 100.0f, {}, {}, 10, 0x15, 0x21};
		/** The blow upward, as its trail goes on. */
		constexpr std::array<FClassicSkill, 3> Upward{{
			{7, 4, 40, 8, 4, 0, 100.0f, {}, {}, 5, 0x15},
			{7, 0x44, 20, 8, 4, 0, 100.0f, {}, {}, 0, 0x15},
			{7, 0x44, 20, 8, 4, 0, 100.0f, {}, {}, 0, 0x15}}};

		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		constexpr float FirstLeap = 18.0f, SecondLeapUp = 15.0f;
		/** How the stick moves her off the ground. */
		constexpr float AirPush = 0.2f, AirMost = 10.0f, AirSlows = 0.3f, AirMostStriking = 4.0f;
		constexpr float GlideMost = 14.0f, GlideSinks = 0.1f, GlideSinksMost = 1.0f, GlideLift = 1.0f, GlideLiftMost = 2.0f;
		/** So high over the ground she may glide; over it she is brought down, so much a step from so far over it on. */
		constexpr float GlideCeiling = 300.0f, CeilingFrom = 30.0f, CeilingBack = 3.0f;
		constexpr float DiveHop = 10.0f, DiveGain = 4.0f, DiveMost = 20.0f;
		/** Low as she strikes she holds to a ground that falls away under her. */
		constexpr float LowReach = 30.0f;
		/** With the quicker blows: the step from which each may be broken off whatever it met. */
		constexpr int32 LowBreaksFrom = 0x3C, UpBreaksFrom = 0x32, LastBreaksFrom = 0x2D;
	}

	/**
	 * Gwendolyn: she walks and comes to run, leaps and leaps again off the air and glides from there, and dives out of it;
	 * she strikes five blows one after another, as many in the air, one low, one upward, and takes others' on her spear.
	 */
	class FClassicGwendolyn final : public FClassicPlayer
	{
	public:
		using FClassicPlayer::FClassicPlayer;

	private:
		/** The animations of her art. */
		enum EShows : int16
		{
			Standing = 0x00, TurnsRound = 0x02, TurnsOnly = 0x03, TurnsOn = 0x04, GoesDown = 0x05, Crouched = 0x06, LooksAbout = 0x07,
			TurnsLow = 0x08, GetsUp = 0x09, SetsOut = 0x0A, Walking = 0x0B, LastWalking = 0x0E, WalkToRun = 0x0F, Running = 0x10,
			LastRunning = 0x13, StopsWalk = 0x14, StopsRun = 0x15, Springs = 0x16, SpringsLow = 0x17, GoesUp = 0x18, ComesDown = 0x19,
			LandsOn = 0x1A, LandsLow = 0x1B, SecondSpring = 0x1C, TakesWing = 0x1E, Glides = 0x1F, RisesAloft = 0x20, SoarsUp = 0x21,
			LevelsOff = 0x22, TurnsAloft = 0x23, DropsOff = 0x25, DropsFromRise = 0x26,
			TakesGuard = 0x2A, HoldsGuard = 0x2B, GuardStruck = 0x2D, GuardOn = 0x2E, GuardBack = 0x2F, LetsGuardDown = 0x30,
			Staggers = 0x31, FliesBack = 0x32, FallsBack = 0x33, LandsBack = 0x34, LiesBack = 0x35, LandsDead = 0x36, LiesDead = 0x37,
			RisesAgain = 0x38, RaisesStone = 0x39, HoldsStone = 0x3A, HoldsStoneUp = 0x3C, CastsSpell = 0x3D, LowersStone = 0x3E,
			OpensHerBag = 63, LooksIntoBag = 64, TakesFromBag = 65, HoldsThing = 66, ClosesBag = 68, PutsItDown = 69, Bites = 70, Chews = 71,
			IsDone = 72, Drinks = 73, DrinksOn = 74, PlantsSeed = 75, Pours = 76, PoursOut = 77, ThrowsIt = 78,
			LooksUp = 0x4F, SeesUp = 0x50, LooksDown = 0x51,
			StrikesFirst = 0x52, EndsFirst = 0x53, StrikesSecond = 0x54, EndsSecond = 0x55, StrikesThird = 0x56, EndsThird = 0x57,
			Whirls = 0x58, StrikesLast = 0x59,
			AirStrikesFirst = 0x5A, AirEndsFirst = 0x5B, AirStrikesSecond = 0x5C, AirEndsSecond = 0x5D, AirStrikesThird = 0x5E,
			AirEndsThird = 0x5F, AirWhirls = 0x60, AirStrikesLast = 0x61,
			StrikesLow = 0x62, StaysLow = 0x63, GetsUpFromLow = 0x64, StrikesUp = 0x65,
			HopsToDive = 0x66, DivesOn = 0x67, EndsDive = 0x6A, SpentOut = 0x6B, SpentEnds = 0x6C, IsFrozen = 0x6D,
			Listens = 0x6F, Talks = 0x70, StepsBack = 0x90
		};
		/** A blow of her row on the ground: what it is, how it drives her, and the parts that end it and follow it. */
		struct FRow
		{
			EShows Strikes;
			EShows Ends;
			const FClassicSkill& Skill;
			std::array<FDrive, 3> Drives;
		};

		const FMoves& OwnMoves() const override
		{
			static constexpr FMoves Mine{Standing, ComesDown, LandsOn, LandsLow, {RaisesStone, HoldsStone, LowersStone}, {SpentOut, SpentEnds}, EShows::Staggers,
				{FliesBack, FallsBack, LandsBack, LiesBack, RisesAgain}, IsFrozen,
				{OpensHerBag, LooksIntoBag, ClosesBag, TakesFromBag, HoldsThing}, {Bites, Chews, IsDone}, ThrowsIt, PutsItDown, PutsItDown, PlantsSeed, ClosesBag,
				{EShows::Drinks, EShows::DrinksOn, IsDone}, {EShows::Pours, PoursOut}, 10, 0, 19,
				{50.0f, -176.0f}, {50.0f, -176.0f}, {RaisesStone, HoldsStoneUp, LowersStone}, CastsSpell, 24};
			return Mine;
		}
		FPoint PhozonsGoTo() const override { return {19.0f * Side + Place[0], Place[1] - 167.0f}; }
		int32 StoneLooks(int32 Level) const override
		{
			static constexpr std::array<int32, 6> From{0, 10, 15, 22, 28, 34};
			return static_cast<int32>(std::ranges::upper_bound(From, Level) - From.begin());
		}
		int32 HoldsFor(int32 Animation) const override;
		int32 Shown(int32 Animation) const override;
		const FDining* Dining() const override
		{
			static constexpr FDining Mine{{0x91, 0x8F, 0x91, 0x92, 0x95}, 0x96, 0x97, {{{0x9B, 0x9C, 0x9D}, {0x9E, 0x9F, 0xA0}, {0xA1, 0xA2, 0xA3}}},
				{0x94, -1, 2, 3, 0x8F, 0x91}};
			return &Mine;
		}
		void Does() override;
		const FTalking& Talking() const override
		{
			static constexpr FTalking Mine{{{{Listens, Listens, Talks, Listens, -1}, {0x71, 0x72, 0x73, 0x72, 0x74}, {0x75, 0x76, 0x77, 0x76, 0x78},
				{0x79, 0x7A, 0x7B, 0x7A, 0x7C}, {0x79, 0x7A, 0x7B, 0x7A, 0x7C}}}, StepsBack, TurnsRound, TurnsOnly};
			return Mine;
		}
		int32 StopsBy(int32 Now) const override
		{
			return Running <= Now && Now <= LastRunning ? StopsRun : Walking <= Now && Now <= WalkToRun ? StopsWalk : -1;
		}

		void StandsOrGoes();
		void Looks();
		void TurnsBack();
		void GoesOn();
		void Crouches();
		/** False when nothing follows it in this step. */
		bool StrikesFromLow();
		void Leaps();
		void InTheAir();
		void Gliding();
		void StrikesInAir();
		void Diving();
		void StrikesOnGround();
		void GuardsHerself();

		/** Ahead or down on the stick: the strike in the air is the dive. */
		bool AsksDive() const { return AsksAhead() || Asks(AskDown); }
		/** The blow upward, from any state. */
		void StrikesUpward()
		{
			SetState(ClassicDoes::Strikes);
			Enter(1);
		}
		/** The parts of her leap, and of her blows on the ground. */
		enum ELeapPart : uint8 { Readies, LeavesGround, Airborne, TouchesDown, OnWings, StrikesAloft, DivesDown };
		enum EStrikePart : uint8 { Chooses, PartUpward, PartFirst, PartWhirls = 8, PartLast };

		enum class ELeap : uint8 { First, Second, Wings };
		ELeap Leap = ELeap::First;
	};

	int32 FClassicGwendolyn::HoldsFor(int32 Animation) const
	{
		struct FHold { int16 Of; int16 Steps; };
		static constexpr FHold Holds[] = {{TurnsLow, 9}, {GetsUp, 5}, {StopsWalk, 5}, {StopsRun, 0x13}, {LandsOn, 0xA}, {LetsGuardDown, 3},
			{Staggers, 0x13}, {RisesAgain, 0xE}, {CastsSpell, 0x35}, {LowersStone, 0x10}, {0x48, 0x3F}, {0x4B, 0x3E}, {0x4D, 0x20}, {0x4E, 0x3F},
			{StrikesLast, 0x33}, {AirStrikesLast, 0x18}, {StrikesLow, 0x55}, {StrikesUp, 0x39}, {0x69, 0x19}, {EndsDive, 0x1C}};
		if (FliesBack <= Animation && Animation <= LiesDead) { return 0x7FFF; }
		for (const FHold& Each : Holds)
		{
			if (Each.Of == Animation) { return Each.Steps; }
		}
		return 0;
	}

	int32 FClassicGwendolyn::Shown(int32 Index) const
	{
		if (IsFrog()) { return Index; }
		const int32 Now = Animation();
		const auto IsNow = [Now](int32 From, int32 To) { return From <= Now && Now <= To; };
		switch (Index)
		{
			case Standing:
			case 1:
				if (Index == Standing && IsAtHome()) { return Listens; }
				return IsNow(Walking, WalkToRun) ? StopsWalk : IsNow(Running, LastRunning) ? StopsRun : Index;
			case Springs:
				return IsNow(GoesDown, GetsUp) || Now == SpringsLow || IsNow(StrikesLow, GetsUpFromLow) ? SpringsLow : Index;
			case DropsOff:
				if (IsNow(RisesAloft, SoarsUp)) { return DropsFromRise; }
				return Now == AirEndsFirst || Now == AirEndsSecond || Now == AirEndsThird || Now == AirStrikesLast ? ComesDown : Index;
			case LandsBack: return IsDead() ? LandsDead : Index;
			case LiesBack: return IsDead() ? EShows::LiesDead : Index;
			default:
				return Index;
		}
	}

	void FClassicGwendolyn::Does()
	{
		switch (State())
		{
			case ClassicDoes::Stands:
				if (IsSpent() || 0 < Ailment(EClassicAilment::Dizzy)) { break; }
				return StandsOrGoes();
			case ClassicDoes::Leaps: return Leaps();
			case ClassicDoes::Crouches: return Crouches();
			case ClassicDoes::Guards: return GuardsHerself();
			case ClassicDoes::Strikes: return StrikesOnGround();
			default: break;
		}
		FClassicPlayer::Does();
	}

	void FClassicGwendolyn::Looks()
	{
		enum : uint8 { Ahead, Raises, Stays, Back };
		if (Beat() == Ahead)
		{
			Play(Standing);
			if (Asks(AskUp)) { EnterBeat(Raises); }
		}
		if (Beat() == Raises)
		{
			Play(LooksUp);
			if (AnimationOver()) { EnterBeat(Stays); }
		}
		if (Beat() == Stays)
		{
			Play(SeesUp);
			if (!Asks(AskUp)) { EnterBeat(Back); }
		}
		if (Beat() == Back)
		{
			Play(LooksDown);
			if (AnimationOver()) { EnterBeat(Ahead); }
		}
	}

	void FClassicGwendolyn::TurnsBack()
	{
		enum : uint8 { Round, ToWalk, ToStand };
		if (Beat() == Round)
		{
			if (BeatBegins())
			{
				Face(-Side);
				Gait = 0;
				Restart(TurnsRound);
			}
			if (AnimationOver()) { EnterBeat(AsksAhead() ? ToWalk : ToStand); }
			else if (AsksBack())
			{
				Enter(Part());
				Wait();
			}
		}
		if (Beat() == ToWalk)
		{
			Play(TurnsOn);
			if (AnimationOver()) { Enter(3); }
			else if (AsksBack()) { Enter(1); }
		}
		else if (Beat() == ToStand)
		{
			Play(TurnsOnly);
			if (AnimationOver())
			{
				ComesToRest();
				Enter(0);
			}
			else if (AsksBack()) { Enter(1); }
		}
	}

	void FClassicGwendolyn::GoesOn()
	{
		static constexpr int16 Going[3][4] = {{0x0B, 0x0C, 0x0D, 0x0E}, {0x0F, 0x0F, 0x0F, 0x0F}, {0x10, 0x11, 0x12, 0x13}};
		enum : uint8 { Goes, Stops };
		if (Beat() == Goes)
		{
			if (BeatBegins()) { Play(Going[Gait][World.Random.Next() & 3]); }
			if (AnimationOver())
			{
				const float Fast = std::fabs(Speed[0]);
				if (Gait == 2) { Gait = Fast < MostSpeed(Gait) ? 0 : 2; }
				else if (Gait == 1) { Gait = 2; }
				else if (MostSpeed(0) <= Fast) { Gait = 1; }
				EnterBeat(Goes);
				return;
			}
			if (AsksBack()) { return Enter(1); }
			if (!AsksAhead()) { EnterBeat(Stops); }
		}
		if (Beat() != Stops) { return; }
		ComesToRest();
		if (BeatBegins()) { Restart(Gait == 0 ? StopsWalk : StopsRun); }
		if (AnimationOver()) { Enter(0); }
		else if (AsksBack()) { Enter(1); }
	}

	void FClassicGwendolyn::StandsOrGoes()
	{
		enum : uint8 { Stays, Turns, Starts, Goes };
		if (Part() == Stays && Begins()) { ForgetMet(); }
		const uint8 Barred = Part() == Stays ? 0 : BarBags;
		if (!OnGround()) { return SetState(ClassicDoes::Falls); }
		if (Part() == Stays)
		{
			Looks();
			Gait = 0;
			if (AsksAhead()) { Enter(Starts); }
			else if (AsksBack()) { Enter(Turns); }
		}
		if (Part() == Turns) { TurnsBack(); }
		if (Part() == Starts)
		{
			Play(SetsOut);
			if (AnimationOver()) { Enter(Goes); }
			else if (AsksBack()) { Enter(Turns); }
			else if (!AsksAhead())
			{
				ComesToRest();
				Enter(Stays);
			}
		}
		if (Part() == Goes) { GoesOn(); }

		Rest();
		const ETurn To = TurnsTo(Barred);
		if (To == ETurn::Strikes && TapsUpward()) { StrikesUpward(); }
		else if (To != ETurn::Walks && !TurnTo(To))
		{
			Slow(0.5f);
			Fall(Gravity, MostFall);
		}
		// Whatever she turns to, on the ground she may speak to whom she is near.
		if (OnGround() && Speaks()) { SetState(ClassicDoes::Speaks); }
	}

	void FClassicGwendolyn::Crouches()
	{
		enum : uint8 { Lowers, Stays, Rises, Strikes = 4, Ends };
		constexpr uint16 ReachesDown = 7;
		if (Part() == Lowers)
		{
			if (Steps() == ReachesDown) { TakesUp(); }
			if (Begins())
			{
				ForgetMet();
				Restart(GoesDown);
			}
			if (AnimationOver()) { Enter(Stays); }
			if (!OnGround()) { SetState(ClassicDoes::Falls); }
			else
			{
				Slow(0.3f);
				if (!Asks(AskDown)) { SetState(ClassicDoes::Stands); }
				else if (Asks(AskStrike)) { Enter(Strikes); }
			}
			if (State() != ClassicDoes::Crouches) { return; }
		}
		if (Part() == Stays)
		{
			if (Begins())
			{
				Play((World.Random.Next() & 1) == 0 ? Crouched : LooksAbout);
				bGrips = true;
			}
			if (AnimationOver()) { Enter(Stays); }
			if (!OnGround()) { return SetState(ClassicDoes::Falls); }
			Rest();
			if (IsSpent() || !Asks(AskDown)) { Enter(Rises); }
			else
			{
				if (TurnsRoundTo(Asks(AskLeft) ? -1.0f : Asks(AskRight) ? 1.0f : Side, TurnsLow)) { Play(Crouched); }
				const ETurn To = TurnsTo(BarWalk | BarCrouch);
				if (To == ETurn::Strikes && (SharesStrike() || !Asks(AskStrikeHeld))) { Enter(Strikes); }
				else if (!TurnTo(To))
				{
					Slow(0.3f);
					Fall(Gravity, MostFall);
				}
			}
			if (State() != ClassicDoes::Crouches) { return; }
		}
		if (Part() == Rises)
		{
			Play(GetsUp);
			if (AnimationOver()) { SetState(ClassicDoes::Stands); }
			if (!OnGround()) { SetState(ClassicDoes::Falls); }
			else if (!TurnTo(TurnsTo(BarCrouch)))
			{
				Slow(0.5f);
				Fall(Gravity, MostFall);
			}
			return;
		}
		if (Part() == Strikes && !StrikesFromLow()) { return; }
		if (Part() != Ends) { return; }

		if (IsQuick()) { ForgetMet(); }
		enum : uint8 { Decides, Low, Up };
		Fall(Gravity, MostFall);
		Reaches = LowReach;
		Slow(1.0f);
		if (Beat() == Decides)
		{
			EnterBeat(Pad.Held(EClassicButton::Down) && (static_cast<float>(LowBlow.Pow) <= Pow() || IsQuick()) ? Low : Up);
		}
		if (Beat() == Low)
		{
			Play(StaysLow);
			if (AnimationOver()) { Enter(Stays); }
		}
		else if (Beat() == Up)
		{
			Play(GetsUpFromLow);
			if (AnimationOver()) { SetState(ClassicDoes::Stands); }
		}
		if (!IsQuick() || IsSpent()) { return; }
		const ETurn To = TurnsTo(0);
		if (To == ETurn::Strikes && Asks(AskDown)) { Enter(Strikes); }
		else if (To != ETurn::Walks && To != ETurn::Crouches) { TurnTo(To); }
	}

	bool FClassicGwendolyn::StrikesFromLow()
	{
		static constexpr FDrive Drives[] = {{EDrive::Slow, 0, 0x12}, {EDrive::Slide, 0x13, 0x4A, 0.3f}, {EDrive::Slow, 0x4B, -1}};
		constexpr uint8 Ends = 5;
		Stance.bStrikesLow = true;
		Reaches = LowReach;
		Fall(Gravity, MostFall);
		Drive(Drives);
		StrikeWith(LowBlow);
		const bool bQuick = IsQuick();
		if (bQuick)
		{
			Play(StrikesLow);
			if (AnimationOver())
			{
				Enter(Ends);
				return false;
			}
		}
		FBlow Low{bQuick ? StrikesLow : -1, &LowBlow, true, false, bQuick ? LowBreaksFrom : -1};
		Low.bFollowsFoe = true;
		Low.bLow = true;
		switch (Blow(Low))
		{
			case EBlow::GoesOn:
				if (bQuick) { break; }
				Play(StrikesLow);
				if (AnimationOver()) { Enter(Ends); }
				break;
			case EBlow::Over: Enter(Ends); break;
			case EBlow::Next:
			case EBlow::Guard: SetState(ClassicDoes::Guards); break;
			case EBlow::Leap: SetState(ClassicDoes::Leaps); break;
			case EBlow::Crouch:
				if (!bQuick || (Asks(AskStrike) && !IsSpent())) { Enter(Ends); }
				break;
			case EBlow::Up:
				if (bQuick) { StrikesUpward(); }
				else { SetState(ClassicDoes::Stands); }
				break;
		}
		return State() == ClassicDoes::Crouches;
	}

	void FClassicGwendolyn::Leaps()
	{
		bMeetsFloors = true;
		if (Part() == Readies)
		{
			ForgetMet();
			Leap = ELeap::First;
			Enter(LeavesGround);
		}
		if (Part() == LeavesGround)
		{
			Play(Leap == ELeap::First ? Springs : SecondSpring);
			if (AnimationOver())
			{
				PassLesson(Leap == ELeap::First ? ClassicLesson::FirstLeap : ClassicLesson::SecondLeap);
				const float Up = Leap == ELeap::First ? FirstLeap : SecondLeapUp;
				Speed = {std::fabs(Speed[0]) * Side, 0.0f};
				Lift(-Up, Up);
				Enter(Airborne);
			}
			else if (Leap == ELeap::First) { bMeetsFloors = false; }
			if (AsksAhead()) { Push(AirPush, AirMost); }
			if (AsksBack()) { Slow(AirSlows); }
		}
		if (Part() == Airborne) { InTheAir(); }
		if (Part() == OnWings) { Gliding(); }
		if (Part() == DivesDown)
		{
			Diving();
			if (State() != ClassicDoes::Leaps) { return; }
		}
		if (Part() == TouchesDown) { return SetState(ClassicDoes::Lands); }
		if (Part() == StrikesAloft) { StrikesInAir(); }
	}

	void FClassicGwendolyn::InTheAir()
	{
		enum : uint8 { Rises, Sinks };
		if (Leap != ELeap::Wings)
		{
			if (Fall(Gravity, MostFall)) { Enter(TouchesDown); }
			if (Beat() == Rises)
			{
				if (BeatBegins()) { Restart(Animation() == Springs || Animation() == SecondSpring ? GoesUp : ComesDown); }
				if (0.0f < Speed[1])
				{
					if (Leap == ELeap::First) { EnterBeat(Sinks); }
					else
					{
						Leap = ELeap::Wings;
						Enter(OnWings);
					}
				}
			}
			if (Beat() == Sinks) { Play(ComesDown); }
			if (Leap == ELeap::First && Pad.Pressed(EClassicButton::Jump))
			{
				Leap = ELeap::Second;
				Enter(LeavesGround);
			}
			else if (Asks(AskStrike) && Leap != ELeap::Wings)
			{
				Enter(Leap == ELeap::Second && AsksDive() ? DivesDown : StrikesAloft);
			}
		}
		else
		{
			if (Beat() == Rises && BeatBegins()) { Play(DropsOff); }
			if (Asks(AskStrike) && !IsSpent()) { Enter(AsksDive() ? DivesDown : StrikesAloft); }
			else if (Fall(Gravity, MostFall)) { Enter(TouchesDown); }
		}
		if (AsksAhead()) { Push(AirPush, AirMost); }
		if (AsksBack())
		{
			Face(-Side);
			Slow(AirSlows);
		}
	}

	void FClassicGwendolyn::Gliding()
	{
		enum : uint8 { Opens, Level, Turns, Rises = 4, Soars, TurnsHigh, Levels };
		bCaughtRising = true;
		bMeetsFloors = false;
		const auto GoesRound = [this](uint8 Then)
		{
			if (BeatBegins()) { Face(-Side); }
			Play(TurnsAloft);
			if (AnimationOver()) { EnterBeat(Then); }
		};
		if (Beat() == Opens)
		{
			Play(TakesWing);
			if (AnimationOver())
			{
				EnterBeat(Level);
				PassLesson(ClassicLesson::TakesWing);
			}
			else if (AsksBack())
			{
				PassLesson(ClassicLesson::TakesWing);
				EnterBeat(Turns);
			}
		}
		if (Beat() == Level)
		{
			Rest();
			if (Asks(AskUp)) { EnterBeat(Rises); }
			else
			{
				Play(Glides);
				if (AsksBack()) { EnterBeat(Turns); }
			}
		}
		if (Beat() == Turns) { GoesRound(Level); }
		if (Beat() == Rises)
		{
			Play(RisesAloft);
			if (AnimationOver()) { EnterBeat(Soars); }
		}
		if (Beat() == Soars)
		{
			Play(SoarsUp);
			if (AsksBack()) { EnterBeat(TurnsHigh); }
			if (!Asks(AskUp)) { EnterBeat(Levels); }
		}
		if (Beat() == TurnsHigh) { GoesRound(Soars); }
		if (Beat() == Levels)
		{
			Play(LevelsOff);
			if (AnimationOver()) { EnterBeat(Level); }
		}

		if (Asks(AskStrike) && !IsSpent()) { Enter(AsksDive() ? DivesDown : StrikesAloft); }
		if (Asks(AskJump) || WasStopped())
		{
			SetDown(0.0f);
			Enter(Airborne);
		}
		const float Top = Ground - GlideCeiling;
		if (!Asks(AskUp | AskDown))
		{
			Push(AirPush, GlideMost);
			Fall(GlideSinks, GlideSinksMost);
		}
		else
		{
			if (Asks(AskUp) && Top < Place[1])
			{
				Lift(-GlideLift, GlideLiftMost);
				PassLesson(ClassicLesson::Soars);
			}
			if (Asks(AskDown)) { Lift(GlideLift, GlideLiftMost); }
			Slow(0.1f);
			if (std::fabs(Speed[0]) < 0.1f) { Enter(Airborne); }
		}
		if (OnGround()) { Enter(TouchesDown); }
		if (Place[1] < Top)
		{
			const float Over = Top - Place[1];
			Place[1] += CeilingFrom <= Over ? CeilingBack : Over * CeilingBack / CeilingFrom;
		}
	}

	void FClassicGwendolyn::Diving()
	{
		enum : uint8 { Hops, Dives, Lies = 3 };
		Stance.bPassesThrough = true;
		if (Beat() == Hops)
		{
			if (BeatBegins())
			{
				SetDown(0.0f);
				Lift(-DiveHop, DiveHop);
				Play(HopsToDive);
			}
			Slow(0.5f);
			Fall(0.3f, 4.0f);
			if (AnimationOver())
			{
				SetDown(0.0f);
				EnterBeat(Dives);
			}
		}
		if (Beat() == Dives)
		{
			if (BeatBegins())
			{
				Spend(static_cast<float>(DiveBlow.Pow));
				PassLesson(ClassicLesson::Dives);
			}
			Push(DiveGain, DiveMost);
			Lift(DiveGain, DiveMost);
			StrikeWith(DiveBlow);
			Play(DivesOn);
			if (OnGround()) { EnterBeat(Lies); }
		}
		if (Beat() != Lies) { return; }
		if (BeatBegins()) { SetDown(0.0f); }
		Slow(1.0f);
		Play(EndsDive);
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
		if (IsQuick() && !IsSpent()) { TurnAside(); }
	}

	void FClassicGwendolyn::StrikesInAir()
	{
		static constexpr FDrive FirstDrives[] = {{EDrive::Ease, 0, 7}, {EDrive::Thrust, 8, -1}};
		static constexpr FDrive SecondDrives[] = {{EDrive::Ease, 0, 0xA}, {EDrive::Thrust, 0xB, -1}};
		static constexpr FDrive ThirdDrives[] = {{EDrive::Ease, 0, 9}, {EDrive::Thrust, 0xA, -1}};
		static constexpr FDrive WhirlDrives[] = {{EDrive::Slow, 0, -1}};
		static constexpr FDrive LastDrives[] = {{EDrive::Thrust, 0, -1}};
		struct FAirBlow
		{
			EShows Strikes, Ends;
			const FClassicSkill& Skill;
			std::span<const FDrive> Drives;
			int32 Haste;
		};
		static constexpr FAirBlow Row[] = {
			{AirStrikesFirst, AirEndsFirst, AirFirst, FirstDrives, 5},
			{AirStrikesSecond, AirEndsSecond, AirSecond, SecondDrives, 8},
			{AirStrikesThird, AirEndsThird, AirThird, ThirdDrives, 10}};
		enum : uint8 { Begin, RowFrom, WhirlsOn = 7, StrikesOut, Over = 10 };

		if (AsksAhead()) { Push(AirPush, AirMostStriking); }
		if (AsksBack()) { Slow(AirSlows); }
		if (Beat() == Begin)
		{
			BeginsAirBlows();
			EnterBeat(RowFrom);
		}
		uint8 At = RowFrom;
		for (const FAirBlow& Each : Row)
		{
			if (Beat() == At)
			{
				Drive(Each.Drives);
				const EBlow Comes = BlowInAir(Each.Strikes, Each.Skill, Each.Haste);
				if (Comes == EBlow::Over) { EnterBeat(At + 1); }
				else if (Comes == EBlow::Next) { EnterBeat(At + 2); }
			}
			if (Beat() == At + 1)
			{
				Play(Each.Ends);
				if (AnimationOver()) { EnterBeat(Over); }
			}
			At += 2;
		}
		if (Beat() == WhirlsOn)
		{
			Speed[0] = 0.0f;
			Drive(WhirlDrives);
			StrikeWith(AirWhirl);
			Play(AirWhirls);
			if (AnimationOver()) { EnterBeat(StrikesOut); }
		}
		if (Beat() == StrikesOut)
		{
			Drive(LastDrives);
			if (BlowInAir(AirStrikesLast, AirLast, -1) != EBlow::GoesOn) { EnterBeat(Over); }
		}
		if (Beat() == Over) { Enter(Leap == ELeap::Wings && !IsSpent() ? OnWings : Airborne); }
		if (OnGround()) { Enter(TouchesDown); }
	}

	void FClassicGwendolyn::StrikesOnGround()
	{
		static constexpr FDrive UpDrives[] = {{EDrive::Slow, 0, 0xC}, {EDrive::Thrust, 0xD, 0x37}, {EDrive::Slow, 0x38, -1}};
		static constexpr FDrive WhirlDrives[] = {{EDrive::Ease, 0, 8}, {EDrive::Slow, 9, -1}};
		static constexpr FDrive LastDrives[] = {{EDrive::Thrust, 0, 2}, {EDrive::Ease, 3, -1}};
		static constexpr FRow Row[] = {
			{StrikesFirst, EndsFirst, First, {{{EDrive::Slow, 0, 7}, {EDrive::Thrust, 8, 0xE}, {EDrive::Ease, 0xF, -1}}}},
			{StrikesSecond, EndsSecond, Second, {{{EDrive::Slow, 0, 9}, {EDrive::Thrust, 0xA, 0x16}, {EDrive::Slow, 0x17, -1}}}},
			{StrikesThird, EndsThird, Third, {{{EDrive::Slow, 0, 0xB}, {EDrive::Thrust, 0xC, 0x10}, {EDrive::Ease, 0x11, -1}}}}};
		const bool bQuick = IsQuick();
		const auto Takes = [this](EBlow Comes, uint8 Ends, uint8 Follows)
		{
			switch (Comes)
			{
				case EBlow::GoesOn: break;
				case EBlow::Over: Enter(Ends); break;
				case EBlow::Next: Enter(Follows); break;
				case EBlow::Guard: SetState(ClassicDoes::Guards); break;
				case EBlow::Leap: SetState(ClassicDoes::Leaps); break;
				case EBlow::Crouch: SetState(ClassicDoes::Crouches); break;
				case EBlow::Up: Enter(PartUpward); break;
			}
			return State() == ClassicDoes::Strikes;
		};

		Fall(Gravity, MostFall);
		if (Part() == Chooses)
		{
			ForgetMet();
			Enter(Asks(AskUp) ? PartUpward : PartFirst);
		}
		if (Part() == PartUpward)
		{
			Drive(UpDrives);
			const int32 Gone = TrackKey(6);
			const FClassicSkill& Skill = Upward[Gone < 5 ? 0 : Gone < 0xD ? 1 : 2];
			StrikeWith(Skill);
			const EBlow Comes = Blow({StrikesUp, &Skill, true, false, bQuick ? UpBreaksFrom : -1, true});
			if (Comes == EBlow::Over || (!bQuick && Comes != EBlow::GoesOn)) { return SetState(ClassicDoes::Stands); }
			if (!Takes(Comes == EBlow::Up ? EBlow::Guard : Comes, Chooses, PartFirst)) { return; }
		}
		uint8 At = PartFirst;
		for (const FRow& Each : Row)
		{
			if (Part() == At)
			{
				Drive(Each.Drives);
				StrikeWith(Each.Skill);
				FBlow Struck{Each.Strikes, &Each.Skill, true, true};
				Struck.bFollowsFoe = true;
				if (!Takes(Blow(Struck), At + 1, At + 2)) { return; }
			}
			if (Part() == At + 1)
			{
				Play(Each.Ends);
				if (AnimationOver()) { SetState(ClassicDoes::Stands); }
				else if (bQuick && !IsSpent()) { TurnAside(); }
				return;
			}
			At += 2;
		}
		if (Part() == PartWhirls)
		{
			const FClassicSkill& Skill = Animation() == Whirls && 8 < TrackKey(5) ? WhirlOn : Whirl;
			StrikeWith(Skill);
			Drive(WhirlDrives);
			FBlow Round{Whirls, &Skill};
			Round.bFollowsFoe = true;
			if (!Takes(Blow(Round), PartLast, PartLast)) { return; }
		}
		if (Part() == PartLast)
		{
			Drive(LastDrives);
			FBlow Ends{StrikesLast, &Last};
			Ends.BreaksFrom = bQuick ? LastBreaksFrom : -1;
			Ends.bStrikesLate = true;
			// Its lesson is passed as it is struck: quick, once it may be broken off.
			if (!bQuick || LastBreaksFrom <= BeatSteps()) { PassLesson(ClassicLesson::LastBlow); }
			const EBlow Comes = Blow(Ends);
			if (Comes == EBlow::Over || Comes == EBlow::Next || Comes == EBlow::Guard)
			{
				PassLesson(ClassicLesson::LastBlow);
				return SetState(ClassicDoes::Stands);
			}
			Takes(Comes, Chooses, Chooses);
		}
	}

	void FClassicGwendolyn::GuardsHerself()
	{
		switch (Guard({Standing, TakesGuard, HoldsGuard, GuardStruck, LetsGuardDown, GuardOn, GuardBack}))
		{
			case EBlow::Up: StrikesUpward(); break;
			case EBlow::Next: SetState(ClassicDoes::Strikes); break;
			case EBlow::Over: SetState(ClassicDoes::Stands); break;
			default: break;
		}
	}

	std::unique_ptr<FClassicPlayer> MakeClassicGwendolyn(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags)
	{
		auto Made = std::make_unique<FClassicGwendolyn>(World, Pad, Flags, GwendolynPace, GwendolynKind, Icon);
		Made->UseArt(World.FindArt(Art));
		return Made;
	}

	FClassicPlayed ClassicGwendolynPlayed()
	{
		constexpr int16 WalksOn = 0x0C;
		return {{Art, Icon.Art}, WalksOn, MakeClassicGwendolyn};
	}
}

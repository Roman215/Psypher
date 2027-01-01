#include "Simulation/Classic/ClassicCast.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles Art{"POOKA01.MBP", "POOKA01.FTP"}, UnarmedArt{"POOKA01_NOARMSPLAYER.MBP", "POOKA01_NOARMSPLAYER.FTP"};
		constexpr FClassicIconFiles Icon{{"POOKA01_ICON.MBS", "POOKA01_ICON.FTX"}, -12};

		constexpr FClassicPace CorneliusPace{{0.2f, 0.02f}, {10.0f, 12.0f}, 2.0f, 0.7f, 32.0f, 0.5f};

		constexpr FClassicKind CorneliusKind{.Life = 75, .Firmness = 100, .Unrest = 3, .Halt = 60, .Nature = 5, .Character = 0x16};

		constexpr FClassicSkill First{6, 4, 0, 6, 6, 0, 100.0f, {-10.0f, 0.0f}, {-5.0f, -20.0f}, 2, 0x15};
		constexpr FClassicSkill Second{12, 4, 0, 8, 8, 0, 100.0f, {-10.0f, 0.0f}, {-5.0f, -20.0f}, 5, 0x15};
		constexpr FClassicSkill Third{16, 4, 0, 10, 10, 0, 100.0f, {-10.0f, 0.0f}, {-5.0f, -20.0f}, 8, 0x15};
		constexpr FClassicSkill Last{36, 4, 180, 20, 20, 0, 100.0f, {-10.0f, 0.0f}, {-5.0f, -20.0f}, 13, 0x15, 0x21};
		constexpr FClassicSkill AirFirst{6, 4, 0, 7, 7, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 2, 0x15};
		constexpr FClassicSkill AirSecond{10, 4, 0, 7, 7, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 5, 0x15};
		constexpr FClassicSkill AirThird{14, 4, 0, 7, 7, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 8, 0x15};
		constexpr FClassicSkill AirLast{30, 4, 180, 20, 20, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 13, 0x15, 0x21};
		constexpr FClassicSkill WhirlDown{6, 0, 0, 2, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 1, 0x15, 0x1};
		constexpr FClassicSkill LowBlow{15, 0xC, 120, 20, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 30, 0x15, 0x81};
		constexpr FClassicSkill Upward{10, 4, 40, 8, 8, 0, 100.0f, {0.0f, 20.0f}, {-5.0f, -20.0f}, 5, 0x15};

		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		constexpr float FirstLeap = 18.0f;
		/** Off the air he leaps up again so fast at once, held to so much, and whirls as he falls. */
		constexpr float WhirlUp = 10.0f, WhirlUpMost = 15.0f, WhirlGravity = 0.4f, WhirlMostFall = 16.0f;
		constexpr float AirPush = 0.2f, AirMost = 12.0f, WhirlPush = 0.1f, WhirlMost = 18.0f;
		/** So near over the ground the whirl ends. */
		constexpr float WhirlEndsOver = 100.0f;
		/** Whirling down he is thrown off whom he strikes, but high up over a ground that holds nothing. */
		constexpr float Rebound = 6.0f, FastRebound = 2.0f, ReboundWithin = 300.0f;
		/** The whirl down takes its power each time so many steps are gone, and at each blow. */
		constexpr int32 WhirlTakesEvery = 8;
		/** Low as he strikes he holds to a ground that falls away under him, from a step of it on. */
		constexpr float LowReach = 30.0f;
		constexpr int32 LowReachFrom = 0x18;
		/** With the quicker blows: the step from which each may be broken off whatever it met. */
		constexpr int32 LowBreaksFrom = 0x3C, UpBreaksFrom = 0x28;
	}

	/**
	 * Cornelius, a pooka: he walks and comes to run, leaps, whirls up off the air and may whirl down on whom is under him; he
	 * strikes four blows one after another, as many in the air, one low, one upward, and takes others' on his sword.
	 */
	class FClassicCornelius : public FClassicPlayer
	{
	public:
		using FClassicPlayer::FClassicPlayer;

	protected:
		/** How he talks: at home with the way back he has there. */
		static const FTalking& TalkingAs(bool bAtHome, bool bAnew)
		{
			static constexpr std::array<FMood, 5> Moods{{{Stands, Stands, Talks, Stands, -1}, {0x71, 0x72, 0x75, 0x72, 0x71}, {Stands, Stands, Talks, Stands, -1},
				{0x76, 0x77, 0x79, 0x78, 0x76}, {0x76, 0x77, 0x79, 0x78, 0x76}}};
			static constexpr FTalking Armed{Moods, StepsBack, TurnsRound, TurnsOnly}, AtHome{Moods, StepsBackUnarmed, TurnsRound, TurnsOnly},
				Anew{.Moods = Moods, .StepsBack = StepsBackUnarmed, .TurnsRound = EShows::TurnsRound, .TurnsOnly = EShows::TurnsOnly, .bAnew = true};
			return bAnew ? Anew : bAtHome ? AtHome : Armed;
		}

	private:
		/** The animations of his art. */
		enum EShows : int16
		{
			TurnsRound = 0x02, TurnsOnly = 0x03, TurnsOn = 0x04, StrikesFirst = 0x05, StrikesSecond = 0x06, StrikesThird = 0x07, StrikesLast = 0x08,
			SetsOut = 0x09, Walking = 0x0A, Running = 0x0B, StopsShort = 0x0C, GoesDown = 0x0D, GetsUp = 0x0E, Crouched = 0x0F, TurnsLow = 0x11,
			TakesGuard = 0x12, LetsGuardDown = 0x13, OpensHisBag = 0x14, ClosesBag = 0x15, Springs = 0x16, GoesUp = 0x17, Tips = 0x18,
			ComesDown = 0x19, LandsOn = 0x1A, LandsLow = 0x1B, WhirlsUp = 0x1C, WhirlsOn = 0x1D, Tumbles = 0x1E, WhirlEnds = 0x1F,
			RaisesStone = 0x20, LowersStone = 0x21, RisesAgain = 0x22, AirStrikesFirst = 0x23, AirStrikesSecond = 0x24, AirStrikesThird = 0x25,
			AirStrikesLast = 0x26, StrikesLow = 0x27, WhirlsDown = 0x28, IsDone = 0x29, SeesUp = 0x2A, LooksUp = 0x2B, StrikesUp = 0x2C,
			WalksUnarmed = 0x3D, RunsUnarmed = 0x3E,
			Staggers = 0x4A, FliesBack = 0x4B, FallsBack = 0x4C, LandsBack = 0x4D, LiesBack = 0x4F,
			HoldsGuard = 0x50, GuardStruck = 0x51, GuardOn = 0x52, GuardBack = 0x53, HoldsStone = 0x54,
			ReadiesSpell = 0x55, HoldsStoneUp = 0x56, LowersSpell = 0x57, CastsSpell = 0x58, LooksIntoBag = 0x59, HoldsThing = 0x5B,
			ThrowsIt = 0x5D, Bites = 0x5E, Chews = 0x5F, Drinks = 0x60, DrinksOn = 0x61, PlantsSeed = 0x63, PutsItDown = 0x65,
			Pours = 0x66, PoursOut = 0x68, SpentOut = 0x69, SpentEnds = 0x6A, IsFrozen = 0x6B, Stands = 0x6D, StandsFree = 0x6E,
			Talks = 0x70, StepsBackUnarmed = 0x8D, StepsBack = 0x8E
		};

		const FMoves& OwnMoves() const override
		{
			static constexpr FMoves Mine{StandsFree, 0x43, LandsOn, LandsLow, {RaisesStone, HoldsStone, LowersStone}, {SpentOut, SpentEnds}, EShows::Staggers,
				{FliesBack, FallsBack, LandsBack, LiesBack, RisesAgain}, IsFrozen,
				{OpensHisBag, LooksIntoBag, ClosesBag, HoldsThing, HoldsThing}, {Bites, Chews, IsDone}, ThrowsIt, PutsItDown, PutsItDown, PlantsSeed, ClosesBag,
				{EShows::Drinks, EShows::DrinksOn, IsDone}, {EShows::Pours, PoursOut}, 16, 15, 24,
				{38.0f, -111.0f}, {38.0f, -111.0f}, {ReadiesSpell, HoldsStoneUp, LowersSpell}, CastsSpell, 31,
				{GoesDown, Crouched, GetsUp, GetsUp, TurnsLow}, 2};
			return Mine;
		}
		FPoint PhozonsGoTo() const override { return {7.0f * Side + Place[0], Place[1] - 196.0f}; }
		int32 StoneLooks(int32 Level) const override
		{
			static constexpr std::array<int32, 6> From{0, 5, 10, 16, 24, 29};
			return static_cast<int32>(std::ranges::upper_bound(From, Level) - From.begin());
		}
		int32 HoldsFor(int32 Animation) const override;
		/** To stand still he stops short, when he was about to go. */
		int32 Shown(int32 Index) const override
		{
			static constexpr std::array<int16, 6> Still{Stands, StandsFree, 0x6F, 0x72, 0x73, 0x74};
			if (IsFrog()) { return Index; }
			const int32 Is = std::ranges::find(Still, Index) != Still.end() && IsGoing(Animation()) ? static_cast<int32>(StopsShort) : Index;
			return IsAtHome() ? Unarmed(Is) : Is;
		}
		/** At home he is without his sword, and has other animations for it. */
		static int32 Unarmed(int32 Index);
		static bool IsGoing(int32 Now) { return Now == Walking || Now == Running || Now == WalksUnarmed || Now == RunsUnarmed; }
		const FDining* Dining() const override
		{
			static constexpr FDining Mine{{0x8F, 0x8C, 0x8F, 0x90, 0x93}, 0x94, 0x95, {{{0x96, 0x97, 0x98}, {0x99, 0x9A, 0x9B}, {0x9C, 0x9D, 0x9E}}},
				{0x92, -1, 0x2D, 0x2E, 0x8C, 0x8F}};
			return &Mine;
		}
		const FTalking& Talking() const override { return TalkingAs(IsAtHome(), false); }
		int32 StopsBy(int32 Now) const override { return IsGoing(Now) ? StopsShort : -1; }
		bool IsHasty() const override { return true; }

		void Does() override;
		void StandsOrGoes();
		void Looks();
		/** He stands, turns, sets out, goes on and stops; what he may not turn to in it is told. */
		uint8 Goes();
		void StrikesFromLow();
		void Leaps();
		/** False when nothing follows it in this step. */
		bool InTheAir();
		bool Whirls();
		void StrikesInAir();
		void StrikesOnGround();
		/** What a blow on the ground comes to, and the part that follows it. */
		void Takes(EBlow Comes, uint8 Follows);
		void GuardsHimself();

		/** He faces the way that is asked, and goes that way. */
		void GoesInAir(float Gains, float Most, bool bTurnsSpeed);
		void StrikesUpward()
		{
			SetState(ClassicDoes::Strikes);
			Enter(PartUpward);
		}

		enum EStandPart : uint8 { Stays, Turns, TurnsToStand, TurnsToGo, Starts, GoesOn, Stops };
		enum ELeapPart : uint8 { Readies, Airborne, TouchesDown, OnWhirl, StrikesAloft, AloftFirst };
		enum EStrikePart : uint8 { Chooses, PartFirst, PartLast = 4, PartUpward };

		/** He has leapt off the air. */
		bool bLeaptAgain = false;
	};

	int32 FClassicCornelius::Unarmed(int32 Index)
	{
		struct FOther { int16 Of, Unarmed; };
		static constexpr FOther Others[] = {{0x00, 0x7A}, {0x01, 0x7A}, {0x02, 0x2D}, {0x03, 0x2E}, {0x04, 0x2F}, {0x09, 0x3B},
			{0x0A, 0x3D}, {0x0B, 0x3E}, {0x0C, 0x3C}, {0x0D, 0x30}, {0x0E, 0x31}, {0x0F, 0x32}, {0x10, 0x33}, {0x11, 0x34}, {0x12, 0x35},
			{0x13, 0x36}, {0x14, 0x37}, {0x15, 0x38}, {0x16, 0x3F}, {0x17, 0x41}, {0x18, 0x42}, {0x19, 0x43}, {0x1A, 0x44}, {0x1C, 0x45},
			{0x1E, 0x46}, {0x20, 0x39}, {0x21, 0x3A}, {0x29, 0x47}, {0x2A, 0x7D}, {0x2B, 0x7C}, {0x5D, 0x5C}, {0x65, 0x64}, {0x67, 0x68},
			{0x6D, 0x7A}, {0x6E, 0x7A}, {0x70, 0x7B}, {0x71, 0x7C}, {0x72, 0x7D}, {0x73, 0x7D}, {0x74, 0x7D}, {0x75, 0x7E}, {0x76, 0x7F},
			{0x77, 0x80}, {0x78, 0x80}, {0x79, 0x81}};
		const FOther* const Found = std::ranges::find(Others, Index, [](const FOther& Each) { return static_cast<int32>(Each.Of); });
		return Found != std::end(Others) ? Found->Unarmed : Index;
	}

	int32 FClassicCornelius::HoldsFor(int32 Animation) const
	{
		struct FHold { int16 Of; int16 Steps; };
		static constexpr FHold Holds[] = {{StrikesFirst, 0x21}, {StrikesSecond, 0x23}, {StrikesThird, 0x2E}, {StrikesLast, 0x2C}, {StopsShort, 7},
			{GetsUp, 4}, {TurnsLow, 7}, {LetsGuardDown, 6}, {ClosesBag, 0x2F}, {LandsOn, 0xD}, {Tumbles, 0x16}, {LowersStone, 7}, {RisesAgain, 0x24},
			{AirStrikesFirst, 0x21}, {AirStrikesSecond, 0x1E}, {AirStrikesThird, 0x1C}, {AirStrikesLast, 0x1C}, {StrikesLow, 0x36}, {IsDone, 0x42},
			{StrikesUp, 0x27}, {0x31, 4}, {0x34, 7}, {0x38, 8}, {0x3C, 0xC}, {0x44, 0xF}, {0x46, 0x16}, {0x47, 0x23}, {0x48, 0x34}, {0x49, 0x30},
			{Staggers, 0xC}, {FliesBack, 0x7FFF}, {FallsBack, 0x7FFF}, {LandsBack, 0x7FFF}, {LiesBack, 0x7FFF}, {GuardStruck, 0xC},
			{LowersSpell, 0xA}, {CastsSpell, 0x3D}, {0x5C, 0x27}, {ThrowsIt, 0x40}, {0x62, 0x3A}, {0x64, 0x10}, {PutsItDown, 0x2A}, {0x67, 0x15},
			{PoursOut, 0x2F}, {SpentEnds, 0xA}};
		const FHold* const Found = std::ranges::find(Holds, Animation, [](const FHold& Each) { return static_cast<int32>(Each.Of); });
		return Found != std::end(Holds) ? Found->Steps : 0;
	}

	void FClassicCornelius::Does()
	{
		switch (State())
		{
			case ClassicDoes::Stands:
				if (IsSpent() || 0 < Ailment(EClassicAilment::Dizzy)) { break; }
				return StandsOrGoes();
			case ClassicDoes::Leaps: return Leaps();
			case ClassicDoes::Crouches: return CrouchesAsMost();
			case ClassicDoes::StrikesLow: return StrikesFromLow();
			case ClassicDoes::Guards: return GuardsHimself();
			case ClassicDoes::Strikes: return StrikesOnGround();
			default: break;
		}
		FClassicPlayer::Does();
	}

	void FClassicCornelius::Looks()
	{
		enum : uint8 { Ahead, Raises, Stays, Back };
		if (Beat() == Ahead)
		{
			Play(StandsFree);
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
			Play(LooksUp);
			if (AnimationOver()) { EnterBeat(Ahead); }
		}
	}

	uint8 FClassicCornelius::Goes()
	{
		constexpr uint8 GoingBars = BarBags;
		uint8 Barred = 0;
		if (Part() == Stays)
		{
			Gait = 0;
			if (AsksAhead()) { Enter(Starts); }
			else if (AsksBack()) { Enter(Turns); }
			else { Looks(); }
		}
		if (Part() == Turns)
		{
			if (BeatBegins())
			{
				Face(-Side);
				Restart(TurnsRound);
			}
			else if (AsksBack()) { Enter(Turns); }
			if (AnimationOver()) { Enter(AsksAhead() ? TurnsToGo : TurnsToStand); }
			Barred = GoingBars;
		}
		if (Part() == TurnsToStand)
		{
			if (!Begins() && AsksBack()) { Enter(Turns); }
			Play(TurnsOnly);
			Barred = GoingBars;
			if (AnimationOver())
			{
				ComesToRest();
				Enter(Stays);
				return Barred;
			}
		}
		if (Part() == TurnsToGo)
		{
			if (!Begins() && AsksBack()) { Enter(Turns); }
			Play(TurnsOn);
			Barred = GoingBars;
			if (AnimationOver()) { Enter(GoesOn); }
		}
		if (Part() == Starts)
		{
			if (Begins())
			{
				if (Animation() == Tumbles) { Enter(GoesOn); }
				else { Play(SetsOut); }
			}
			if (AnimationOver()) { Enter(GoesOn); }
			// At home he need not have set out to stop.
			if (IsAtHome() && !AsksAhead()) { Enter(Stops); }
		}
		if (Part() == GoesOn)
		{
			if (Begins()) { Gait = 0; }
			if (Gait == 0)
			{
				Play(Walking);
				if (AnimationOver() && MostSpeed(0) <= std::fabs(Speed[0])) { Gait = 1; }
			}
			else { Play(Running); }
			Barred = GoingBars;
			if (!AsksAhead()) { Enter(Stops); }
		}
		if (Part() == Stops)
		{
			ComesToRest();
			Play(StopsShort);
			if (AnimationOver()) { SetState(ClassicDoes::Stands); }
			else if (AsksBack()) { Enter(Turns); }
		}
		return Barred;
	}

	void FClassicCornelius::StandsOrGoes()
	{
		const uint8 Barred = Goes();
		Rest();
		if (!OnGround()) { return SetState(ClassicDoes::Falls); }
		if (Speaks()) { return SetState(ClassicDoes::Speaks); }
		const ETurn To = TurnsTo(Barred);
		if (To == ETurn::Strikes && TapsUpward()) { StrikesUpward(); }
		else if (To != ETurn::Walks && !TurnTo(To))
		{
			Slow(0.5f);
			Fall(Gravity, MostFall);
		}
	}

	void FClassicCornelius::StrikesFromLow()
	{
		static constexpr FDrive Drives[] = {{EDrive::Slow, 0, 0x16}, {EDrive::Thrust, 0x17, -1}};
		Drive(Drives);
		Stance.bPassesThrough = true;
		FBlow Low{StrikesLow, &LowBlow, true, false, IsQuick() ? LowBreaksFrom : -1};
		Low.bStrikesLate = true;
		Low.bFollowsFoe = true;
		Low.bLow = true;
		switch (Blow(Low))
		{
			case EBlow::GoesOn: break;
			case EBlow::Over: CrouchesAgain(2); break;
			case EBlow::Next:
			case EBlow::Guard: SetState(ClassicDoes::Guards); break;
			case EBlow::Leap: SetState(ClassicDoes::Leaps); break;
			case EBlow::Crouch: CrouchesAgain(1); break;
			case EBlow::Up: StrikesUpward(); break;
		}
		if (LowReachFrom <= BeatSteps())
		{
			Stance.bStrikesLow = true;
			Reaches = LowReach;
		}
	}

	void FClassicCornelius::GoesInAir(float Gains, float Most, bool bTurnsSpeed)
	{
		for (const auto& [Asking, Way] : {std::pair{AskRight, 1.0f}, std::pair{AskLeft, -1.0f}})
		{
			if (!Asks(Asking)) { continue; }
			Face(Way);
			if (bTurnsSpeed) { Speed[0] = std::fabs(Speed[0]) * Side; }
			Push(Gains, Most);
		}
	}

	void FClassicCornelius::Leaps()
	{
		if (Part() == Readies)
		{
			if (Begins())
			{
				bLeaptAgain = false;
				Play(Springs);
			}
			if (!AnimationOver()) { return; }
			if (Asks(AskRight)) { Face(1.0f); }
			if (Asks(AskLeft)) { Face(-1.0f); }
			SetDown(0.0f);
			Lift(-FirstLeap, FirstLeap);
			PassLesson(ClassicLesson::FirstLeap);
			Enter(Airborne);
		}
		bMeetsFloors = true;
		if (Part() == Airborne && !InTheAir()) { return; }
		if (Part() == OnWhirl && !Whirls()) { return; }
		if (Part() == TouchesDown) { return SetState(ClassicDoes::Lands); }
		if (Part() == StrikesAloft)
		{
			BeginsAirBlows();
			bLeaptAgain = true;
			Enter(AloftFirst);
		}
		if (AloftFirst <= Part()) { StrikesInAir(); }
	}

	bool FClassicCornelius::InTheAir()
	{
		enum : uint8 { Rises, Turns, Sinks };
		if (Beat() == Rises)
		{
			Play(GoesUp);
			if (0.0f <= Speed[1]) { EnterBeat(Turns); }
		}
		if (Beat() == Turns)
		{
			Play(Tips);
			if (AnimationOver()) { EnterBeat(Sinks); }
		}
		if (Beat() == Sinks) { Play(ComesDown); }
		if (Fall(Gravity, MostFall))
		{
			SetState(ClassicDoes::Lands);
			return false;
		}
		GoesInAir(AirPush, AirMost, false);
		if (!bLeaptAgain && Asks(AskJump))
		{
			bLeaptAgain = true;
			Enter(OnWhirl);
		}
		else if (Asks(AskStrike)) { Enter(StrikesAloft); }
		return true;
	}

	bool FClassicCornelius::Whirls()
	{
		enum : uint8 { Rises, Whirling, Ends, Down };
		if (Beat() == Rises)
		{
			if (BeatBegins())
			{
				SetDown(0.0f);
				Lift(-WhirlUp, WhirlUpMost);
				PassLesson(ClassicLesson::SecondLeap);
			}
			Play(WhirlsUp);
			if (AnimationOver()) { EnterBeat(Whirling); }
		}
		if (Beat() == Whirling)
		{
			Play(WhirlsOn);
			if (Ground - Place[1] <= WhirlEndsOver) { EnterBeat(Ends); }
			else if (Steps() != 0 && !IsSpent())
			{
				const bool bStrikes = Pad.Pressed(EClassicButton::Strike);
				if (Pad.Held(EClassicButton::Down) && (bStrikes || (IsQuick() && Pad.Held(EClassicButton::Strike)))) { EnterBeat(Down); }
				else if (bStrikes) { Enter(StrikesAloft); }
			}
		}
		if (Part() == OnWhirl && Beat() == Ends)
		{
			Play(WhirlEnds);
			if (OnGround()) { Enter(TouchesDown); }
			else if (AnimationOver()) { Enter(Airborne); }
		}
		if (Part() == OnWhirl && Beat() == Down)
		{
			if (BeatBegins()) { PassLesson(ClassicLesson::WhirlsDown); }
			Play(WhirlsDown);
			StrikeWith(WhirlDown);
			Stance.bPassesThrough = true;
			if (BeatSteps() % WhirlTakesEvery == 0) { Spend(static_cast<float>(WhirlDown.Pow)); }
			if (bHit || bHitGuard)
			{
				Spend(static_cast<float>(WhirlDown.Pow));
				if (World.Area != ClassicArea::Groundless || Ground - Place[1] < ReboundWithin)
				{
					Speed[1] = Speed[1] <= WhirlMostFall ? -Rebound : -FastRebound - std::fabs(Speed[1]);
				}
			}
			if (!Pad.Held(EClassicButton::Down) || IsSpent()) { EnterBeat(Whirling); }
		}
		if (Fall(WhirlGravity, WhirlMostFall))
		{
			SetState(ClassicDoes::Lands);
			return false;
		}
		GoesInAir(WhirlPush, WhirlMost, true);
		return true;
	}

	void FClassicCornelius::StrikesInAir()
	{
		struct FAirBlow
		{
			EShows Strikes;
			const FClassicSkill& Skill;
			FDrive Drives[1];
			int32 Haste, LeavesOut;
		};
		static constexpr FAirBlow Row[] = {
			{AirStrikesFirst, AirFirst, {{EDrive::Thrust, 0xE, -1}}, 5, 0},
			{AirStrikesSecond, AirSecond, {{EDrive::Thrust, 0xB, -1}}, 8, 5},
			{AirStrikesThird, AirThird, {{EDrive::Thrust, 9, -1}}, 10, 4},
			{AirStrikesLast, AirLast, {{EDrive::Thrust, 0xA, -1}}, -1, 0}};
		uint8 At = AloftFirst;
		for (const FAirBlow& Each : Row)
		{
			if (Part() == At)
			{
				Drive(Each.Drives);
				const EBlow Comes = BlowInAir(Each.Strikes, Each.Skill, Each.Haste, Each.LeavesOut);
				if (Comes == EBlow::Over) { return Enter(Airborne); }
				if (Comes == EBlow::Next) { Enter(At + 1); }
			}
			++At;
		}
	}

	void FClassicCornelius::Takes(EBlow Comes, uint8 Follows)
	{
		switch (Comes)
		{
			case EBlow::GoesOn: break;
			case EBlow::Over: SetState(ClassicDoes::Stands); break;
			case EBlow::Next: Enter(Follows); break;
			case EBlow::Guard: SetState(ClassicDoes::Guards); break;
			case EBlow::Leap: SetState(ClassicDoes::Leaps); break;
			case EBlow::Crouch: SetState(ClassicDoes::Crouches); break;
			case EBlow::Up: Enter(PartUpward); break;
		}
	}

	void FClassicCornelius::StrikesOnGround()
	{
		static constexpr FDrive UpDrives[] = {{EDrive::Slow, 0, 0xF}, {EDrive::Thrust, 0x10, -1}};
		static constexpr FDrive RowDrives[] = {{EDrive::Slow, 0, 9}, {EDrive::Thrust, 0xA, 0xD}, {EDrive::Ease, 0xE, -1}};
		static constexpr FDrive LastDrives[] = {{EDrive::Slow, 0, 0xF}, {EDrive::Thrust, 0x10, 0x2A}, {EDrive::Ease, 0x2B, -1}};
		static constexpr std::pair<EShows, const FClassicSkill&> Row[] = {{StrikesFirst, First}, {StrikesSecond, Second}, {StrikesThird, Third}};

		Fall(Gravity, MostFall);
		if (Part() == Chooses) { Enter(Asks(AskUp) ? PartUpward : PartFirst); }
		if (Part() == PartUpward)
		{
			Drive(UpDrives);
			const bool bQuick = IsQuick();
			FBlow Up{StrikesUp, &Upward, false, false, bQuick ? UpBreaksFrom : -1, true, true};
			const EBlow Comes = Blow(Up);
			if (!bQuick && Comes != EBlow::GoesOn) { return SetState(ClassicDoes::Stands); }
			Takes(Comes == EBlow::Up ? EBlow::Guard : Comes, PartFirst);
			if (State() != ClassicDoes::Strikes) { return; }
		}
		uint8 At = PartFirst;
		for (const auto& [Strikes, Skill] : Row)
		{
			if (Part() == At)
			{
				Drive(RowDrives);
				FBlow Struck{Strikes, &Skill, true, true};
				Struck.bStrikesLate = true;
				Struck.bFollowsFoe = true;
				const EBlow Comes = Blow(Struck);
				if (Comes != EBlow::GoesOn) { Takes(Comes, At + 1); }
				else if (const ETurn To = TurnsTo(0); To == ETurn::Strikes || !TurnTo(To)) { Fall(Gravity, MostFall); }
				if (State() != ClassicDoes::Strikes) { return; }
			}
			++At;
		}
		if (Part() != PartLast) { return; }
		Drive(LastDrives);
		FBlow Ends{StrikesLast, &Last};
		Ends.bStrikesLate = true;
		Ends.bFollowsFoe = true;
		Takes(Blow(Ends), PartFirst);
	}

	void FClassicCornelius::GuardsHimself()
	{
		switch (Guard({Stands, TakesGuard, HoldsGuard, GuardStruck, LetsGuardDown, GuardOn, GuardBack}))
		{
			case EBlow::Up: StrikesUpward(); break;
			case EBlow::Next: SetState(ClassicDoes::Strikes); break;
			case EBlow::Over: SetState(ClassicDoes::Stands); break;
			default: break;
		}
	}

	/** Cornelius as he goes about at home in some of his chapters: art that has nothing of his sword, with numbers of its own. */
	class FClassicCorneliusUnarmed final : public FClassicCornelius
	{
	public:
		using FClassicCornelius::FClassicCornelius;

	private:
		int32 Shown(int32 Index) const override
		{
			struct FOther { int16 Of, Is; };
			static constexpr FOther Others[] = {{0x00, 0x1C}, {0x01, 0x1C}, {0x02, 0x00}, {0x03, 0x01}, {0x04, 0x02}, {0x09, 0x0A}, {0x0A, 0x0C}, {0x0B, 0x0D},
				{0x0C, 0x0B}, {0x0D, 0x03}, {0x0E, 0x04}, {0x0F, 0x05}, {0x10, 0x06}, {0x11, 0x07}, {0x14, 0x08}, {0x15, 0x09}, {0x29, 0x0E}, {0x2A, 0x1F},
				{0x2B, 0x1E}, {0x3D, 0x0C}, {0x3E, 0x0D}, {0x59, 0x0F}, {0x5A, 0x10}, {0x5B, 0x11}, {0x5C, 0x12}, {0x5D, 0x12}, {0x5E, 0x13}, {0x5F, 0x14},
				{0x60, 0x15}, {0x61, 0x16}, {0x63, 0x17}, {0x65, 0x18}, {0x66, 0x19}, {0x67, 0x1A}, {0x68, 0x1A}, {0x6D, 0x1C}, {0x6E, 0x1C}, {0x6F, 0x1C},
				{0x70, 0x1D}, {0x71, 0x1E}, {0x72, 0x1F}, {0x74, 0x1F}, {0x75, 0x20}, {0x76, 0x21}, {0x77, 0x22}, {0x78, 0x22}, {0x79, 0x23}, {0x8D, 0x2F},
				{0x8E, 0x2F}};
			const FOther* const Found = IsFrog() ? std::end(Others) : std::ranges::find(Others, Index, [](const FOther& Each) { return static_cast<int32>(Each.Of); });
			return Found != std::end(Others) ? Found->Is : Index;
		}
		int32 HoldsFor(int32 Animation) const override
		{
			struct FHold { int16 Of, Steps; };
			static constexpr FHold Holds[] = {{0x04, 4}, {0x07, 7}, {0x09, 9}, {0x0E, 0x23}, {0x12, 0x24}, {0x17, 0x3A}, {0x18, 0x10}, {0x1A, 0x1C}};
			const FHold* const Found = std::ranges::find(Holds, Animation, [](const FHold& Each) { return static_cast<int32>(Each.Of); });
			return Found != std::end(Holds) ? Found->Steps : 0;
		}
		const FTalking& Talking() const override { return TalkingAs(true, true); }
	};

	FClassicPlayed ClassicCorneliusUnarmedPlayed()
	{
		return {{UnarmedArt, Icon.Art}, 0, [](FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags) -> std::unique_ptr<FClassicPlayer>
		{
			auto Made = std::make_unique<FClassicCorneliusUnarmed>(World, Pad, Flags, CorneliusPace, CorneliusKind, Icon);
			Made->UseArt(World.FindArt(UnarmedArt));
			return Made;
		}};
	}

	std::unique_ptr<FClassicPlayer> MakeClassicCornelius(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags)
	{
		auto Made = std::make_unique<FClassicCornelius>(World, Pad, Flags, CorneliusPace, CorneliusKind, Icon);
		Made->UseArt(World.FindArt(Art));
		return Made;
	}

	FClassicPlayed ClassicCorneliusPlayed()
	{
		constexpr int16 WalksOn = 0x0A;
		return {{Art, Icon.Art}, WalksOn, MakeClassicCornelius};
	}
}

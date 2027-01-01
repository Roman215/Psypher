#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicShots.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		/** What they strike with, in the order it is written down. */
		enum EGeistBlow : uint8 { OfPunch, OfSinking, OfRising, OfSpittle, OfBite, OfLying };
		constexpr float Radian = 0.017453292f;
	}

	/** What a darkstalker spits: it flies in an arc until it meets somebody, is met or comes down. */
	class FClassicGeistSpittle final : public FClassicFoe
	{
	public:
		FClassicGeistSpittle(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, ItsKind)
		{
			constexpr uint8 LayerOfThem = 5;
			bLeavesArea = bHidesLife = true;
			SetLayer(LayerOfThem);
			SetState(IsOut);
		}

		/** How many of them there are. */
		static std::ptrdiff_t About(const FClassicWorld& World)
		{
			return std::ranges::count_if(World.Listed(), [](FClassicActor* const Actor)
			{
				const FClassicCharacter* const Each = Actor->AsCharacter();
				const FClassicFoe* const Foe = Each != nullptr ? Each->AsFoe() : nullptr;
				return Foe != nullptr && Foe->Kind() == ClassicFoeKinds::Darkstalker && Foe->State() == IsOut;
			});
		}

	private:
		enum EState : uint8 { IsOut = 0x10 };
		enum EBeat : uint8 { Flies, HasMetOne, IsOnGround };
		enum EShows : int16 { InFlight = 0x0F, Bursting = 0x10, Spilt = 0x11 };
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::Darkstalker, {100, 100, 10, 60, 13, 0}, {"GEIST.MBS", "GEIST.FTX"}};

		bool Carry(uint8) override;
		void Choose() override { SetState(IsOut); }
		void Struck(FClassicCharacter*) override { EnterBeat(HasMetOne); }
		void HasMet(FClassicCharacter&) override { EnterBeat(HasMetOne); }
	};

	bool FClassicGeistSpittle::Carry(uint8)
	{
		constexpr int32 TurnsEvery = 3;
		StrikeWith(GeistBlows[OfSpittle]);
		bNear = Stance.bUnmarked = Stance.bNeverHalts = Stance.bPassesThrough = true;
		if (Beat() == Flies)
		{
			if (BeatBegins())
			{
				Play(InFlight);
				bNoShadow = true;
			}
			if (Landed()) { EnterBeat(IsOnGround); }
			else
			{
				Press(FallsNow);
				if (BeatSteps() % TurnsEvery == 0) { TurnToFlight(); }
			}
		}
		if (Beat() == HasMetOne || Beat() == IsOnGround)
		{
			if (BeatBegins())
			{
				Play(Beat() == HasMetOne ? Bursting : Spilt);
				Tilt = 0.0f;
				Rest();
			}
			else if (AnimationOver()) { LeaveAtOnce(0, 0); }
		}
		MoveBy(SpittleFalls);
		return false;
	}

	/**
	 * The darkstalker, that punches, spits, and sinks into the ground to rise elsewhere; and the geist, that drifts about hardly to
	 * be seen and cannot be hurt so, until it has a body to bite with: as it goes for her, or once she draws phozons near it.
	 */
	class FClassicGeist final : public FClassicFoe
	{
	public:
		enum EVariant : int32 { OfDarkstalker, OfGeist, OfGeistElse, OfSpittle };

		FClassicGeist(FClassicWorld& World, const FClassicFlags& Flags, bool bGeist)
			: FClassicFoe(World, Flags, Geists[bGeist ? 1 : 0]), Form(bGeist ? Unseen : Walking), ComesAgain(bGeist ? AgainOfGeist : AgainOfDarkstalker)
		{
			constexpr uint8 LayerOverGround = 4;
			SetLayer(LayerOverGround);
			Press(bGeist ? SlowsAloft : FallsDown | SlowsDown | SlowsAloft);
			Stance.bNeverAils = bGeist;
			SetState(Comes);
			for (uint8 Each = 0; Each < Ways; ++Each) { NotAgainYet(static_cast<EWay>(Each)); }
		}

	private:
		/** What it is: the darkstalker; the geist without a body, or with one. */
		enum EForm : uint8 { Walking, Unseen, Bodily, Forms };
		enum EPlan : uint8 { DriftsAbout = 0, GoesForHer = 2, FightsHer = 3 };
		enum EMove : uint8 { Nothing = 1, Stands = 4, Turns, Goes, Comes, Sinks, Staggers, IsThrown, HopsBack, Punches, Spits, Changes, Bites };
		/** What it does to her, each from its own time on. */
		enum EWay : uint8 { ByHand, SpitsAhead, SpitsUp, BySinking, ByHop, Ways };
		enum EShows : int16
		{
			TurnsRound = 0x01, Halting = 0x05, Stepping = 0x07, Hopping = 0x09, HasHopped = 0x0A, Punching = 0x0C, SpitsOne = 0x0D, SpitsThree = 0x0E,
			SinksIn = 0x13, Reeling = 0x14, IsFrozen = 0x15, IsHit = 0x16, IsTorn = 0x17, Shreds = 0x18, FallsApart = 0x19, IsWhole = 0x1C, Dies = 0x1D, RisesFirst = 0x1E,
			RisesAgain = 0x1F, GeistComes = 0x28, GeistSinks = 0x29, GeistRises = 0x2A, TakesBody = 0x30, LosesBody = 0x34, TurnsBodily = 0x3B, Biting = 0x3C,
			HasBitten = 0x3D, ReelsBodily = 0x3E, IsHitBodily = 0x40, ShredsBodily = 0x41, WholeBodily = 0x43, DiesBodily = 0x46,
		};

		static constexpr uint32 Never = 0xFFFFFFFF;
		static constexpr std::array<uint32, Ways> AgainOfDarkstalker{180, 360, 1500, 720, 900}, AgainOfGeist{1500, 480, 900, 1200, Never};
		/** Where she is within its reach, too near for it, and far enough to be spat at; and as the geist drifts, near it and right by it. */
		static constexpr FZone Reach{-50.0f, -200.0f, 200.0f, 50.0f}, Crowded{-80.0f, -350.0f, 120.0f, 50.0f}, SpitReach{350.0f, -270.0f, 670.0f, 50.0f},
			Close{-150.0f, -200.0f, 230.0f, 20.0f}, Closer{-100.0f, -150.0f, 100.0f, 20.0f};
		/** About her: where the geist goes, and where it bites. */
		static constexpr FZone BesideHer{200.0f, -120.0f, 650.0f, -50.0f}, AtHer{30.0f, -80.0f, 80.0f, 20.0f};

		void Reflect() override;
		bool Carry(uint8 Number) override;
		void Choose() override { SetState(Form == Walking ? FightsHer : Form == Unseen ? DriftsAbout : GoesForHer); }
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter& Whom) override
		{
			if (&Whom == Her()) { ++TimesMet; }
		}
		int32 HeardAsStruck(int32 Sound) const override { return Form == Unseen ? ClassicBlowSound::None : Sound; }
		int32 RestsFor() override;
		void ShowsFrozen() override { Play(IsFrozen); }

		bool DriftAbout();
		bool GoForHer();
		bool FightHer();
		/** The moves. */
		bool Stand();
		bool Walk();
		bool Float();
		bool Come();
		bool Sink();
		bool Stagger();
		bool Fly();
		bool HopBack();
		bool Punch();
		bool Spit();
		bool Change();
		bool Bite();

		bool IsTime(EWay Which) const { return NotBefore[Which] != Never && NotBefore[Which] <= Clock; }
		void NotAgainYet(EWay Which) { NotBefore[Which] = ComesAgain[Which] == Never ? Never : Clock + ComesAgain[Which]; }
		const FClassicFoeMotion& Motion() const { return Form == Walking ? DarkstalkerMoves : GeistMoves; }
		const FClassicFoeMotion& MotionStruck() const { return Form == Walking ? DarkstalkerMoves : GeistIsStruck; }
		bool PressesOnly(uint32 Which) const { return (Presses() & AnyWay) == Which; }
		/** An animation as the beat begins; true once it is over. */
		bool Plays(int16 Animation);
		/** Some way off, at chance, in either direction. */
		void Trembles(int32 Of);
		/** As a part begins, straight to a place beside her; there or after a while it lets go, if it may. */
		void FloatsBesideHer(bool bMayStop);
		/** Something near it draws it out: phozons drawn in, or a light in the dark. */
		bool IsDrawnOut() const;
		/** Where it rises again, by what it presses. */
		FPoint RisesAt();
		void LetGoOfSpittle(int32 Which);
		void FallsToShreds();

		EForm Form;
		const std::array<uint32, Ways>& ComesAgain;
		std::array<uint32, Ways> NotBefore{};
		uint32 Clock = 0;
		/** Since it began to bite. */
		int32 TimesMet = 0;
		int32 SunkFor = 0;
	};

	void FClassicGeist::Reflect()
	{
		constexpr float Appears = 0.0111f, AppearsBodily = 0.05f;
		if (Form != Walking)
		{
			bNear = true;
			if (Form == Unseen) { Stance.bUnmarked = Stance.bNeverHalts = Stance.bPassesThrough = Stance.bNeverAils = true; }
			Fade = std::min(1.0f, Fade + (Form == Unseen ? Appears : AppearsBodily));
		}
		++Clock;
	}

	void FClassicGeist::Struck(FClassicCharacter* By)
	{
		constexpr float Faintest = 0.1f;
		if (Form == Unseen) { Fade = Faintest; }
		else { Hurt(By, Staggers, IsThrown); }
	}

	int32 FClassicGeist::RestsFor()
	{
		static constexpr int32 AsDarkstalker[]{1, 10, 20, 30}, AsGeist[]{90, 120, 30};
		if (Form != Walking) { return AsGeist[Pick({3, 2, 1})]; }
		int32 Shortest = 0, Short = 0;
		if (HasHerIn(Reach))
		{
			Shortest += 5;
			Short += 3;
		}
		if (HasHerIn(Crowded))
		{
			Shortest += 3;
			Short += 1;
		}
		if (HasHerIn(SpitReach))
		{
			Shortest += 5;
			Short += 3;
		}
		return AsDarkstalker[Pick({Shortest, Short, 3, 1})];
	}

	bool FClassicGeist::Carry(uint8 Number)
	{
		switch (Number)
		{
			case DriftsAbout: return DriftAbout();
			case GoesForHer: return GoForHer();
			case FightsHer: return FightHer();
			case Stands: return Stand();
			case Turns:
			{
				const bool bOver = Form == Unseen || TurnsAbout(Form == Walking ? TurnsRound : TurnsBodily);
				MoveBy(Motion());
				return bOver;
			}
			case Goes: return Form == Walking ? Walk() : Float();
			case Comes: return Come();
			case Sinks: return Sink();
			case Staggers: return Stagger();
			case IsThrown: return Fly();
			case HopsBack: return HopBack();
			case Punches: return Punch();
			case Spits: return Spit();
			case Changes: return Change();
			case Bites: return Bite();
			default: return false;
		}
	}

	bool FClassicGeist::FightHer()
	{
		enum : uint8 { Decides, HopsOff, TurnsFirst, GoesAhead, HasGone, PunchesHer, HasPunched, SpitsAtHer, HasSpat, SinksDown, RestsThen };
		static constexpr uint8 Moves[]{Nothing, HopsBack, Turns, Goes, Nothing, Punches, Nothing, Spits, Nothing, Sinks, Stands};
		constexpr std::ptrdiff_t MostSpittle = 6;
		constexpr int32 GoesFor = 180, Rather = 5;
		static constexpr float Far[]{300.0f, 600.0f, 100.0f};
		const bool bInReach = HasHerIn(Reach), bPunches = bInReach && IsTime(ByHand);
		int32 Ahead = 0, Up = 0;
		if (HasHerIn(SpitReach))
		{
			const FZone::EWhere Where = WhereIn(SpitReach);
			const bool bInMiddle = Where == FZone::Far || Where == FZone::Near;
			if (IsTime(SpitsAhead)) { Ahead = bInMiddle ? 1 : Rather; }
			if (IsTime(SpitsUp) && FClassicGeistSpittle::About(World) < MostSpittle) { Up = bInMiddle ? Rather : 1; }
		}
		if (Part() == Decides)
		{
			uint8 To = TurnsFirst;
			if (IsTime(ByHand) || IsTime(SpitsAhead) || IsTime(SpitsUp) || IsTime(BySinking) || IsTime(ByHop))
			{
				switch (Pick({0, bPunches ? Rather : 0, HasHerIn(Crowded) && IsTime(BySinking) ? Rather : 0, Ahead + Up}))
				{
					case 1: To = PunchesHer; break;
					case 2: To = SinksDown; break;
					case 3: To = SpitsAtHer; break;
					default: To = bInReach && IsTime(ByHop) ? HopsOff : TurnsFirst; break;
				}
			}
			Enter(To == TurnsFirst && IsTime(BySinking) ? SinksDown : To);
		}
		TurnsToHer(TurnsFirst);
		if (Part() == GoesAhead)
		{
			if (Begins())
			{
				Goal = {Far[Pick({3, 2, 1})] * Side + Place[0], Place[1]};
				Hold(WayAhead());
				Until = GoesFor;
			}
			LetGoOf(WaysPast(Goal));
			if (Holds() && (Ahead != 0 || Up != 0 || bPunches || Until <= Steps())) { Hold(0); }
		}
		if (Part() == HasGone || Part() == HasPunched || Part() == HasSpat) { Enter(RestsThen); }
		if (Part() == SpitsAtHer && Begins()) { Hold(Pick({Ahead, Up}) == 1 ? GoesUp : 0); }
		if (Part() == SinksDown && Begins())
		{
			const bool bLooksRight = Her() != nullptr && 0.0f < Her()->Side, bBehindHer = Pick({6, 5}) == 1;
			Hold(bLooksRight != bBehindHer ? GoesRight : GoesLeft);
			const std::size_t HowFar = bInReach ? Pick({1, 3, 3}) : HasHerIn(SpitReach) ? Pick({2, 3, 1}) : Pick({1, 2, 2});
			std::size_t HowLong = 0;
			if (HowFar == 0)
			{
				HoldToo(GoesDown);
				HowLong = Pick({1, 2, 1});
			}
			else if (HowFar == 2)
			{
				HoldToo(GoesUp);
				HowLong = Pick({3, 2, 1, 1});
			}
			else { HowLong = Pick({1, 2, 3}); }
			static constexpr uint32 For[]{0, Strikes, StrikesElse, Runs};
			HoldToo(For[HowLong]);
		}
		if (Part() == RestsThen)
		{
			if (Begins())
			{
				Until = RestsFor();
				Hold(GoesOn);
			}
			if (Until <= Steps()) { return true; }
		}
		return Row(Moves);
	}

	void FClassicGeist::FloatsBesideHer(bool bMayStop)
	{
		constexpr float OverGround = 50.0f, LowerFrom = 200.0f;
		constexpr int32 GoesFor = 120;
		if (Begins() && Her() != nullptr)
		{
			const FPoint About = NearGround(Her()->Place, Her()->Ground, LowerFrom, OverGround);
			Goal = PlaceIn(BesideHer, Her()->SideOf(Place[0]), About);
			Until = GoesFor;
			Hold(WaysTo(Goal) | GoesStraight);
		}
		LetGoOf(WaysPast(Goal));
		if (Presses(AnyWay) && (bMayStop || Until <= Steps())) { Hold(0); }
	}

	bool FClassicGeist::DriftAbout()
	{
		enum : uint8 { Decides, SinksOff, FloatsThere, RestsThere, SinksToHer, BitesHer, IsDone, TakesItsBody };
		static constexpr uint8 Moves[]{Nothing, Sinks, Goes, Stands, Sinks, Bites, Nothing, Changes};
		constexpr int32 Rather = 5, BitesFor = 180;
		const bool bDrawnOut = IsDrawnOut();
		const bool bHerSideIsLeft = Her() != nullptr && Her()->Side < 0.0f;
		if (Part() == Decides)
		{
			const bool bBehind = Her() != nullptr && (Her()->Place[0] - Place[0]) * Side < 0.0f;
			static constexpr uint8 InTurn[]{FloatsThere, SinksOff, SinksToHer};
			Enter(InTurn[Pick({0, bBehind ? 1 : 0, IsTime(ByHand) ? Rather : 0})]);
			if (bDrawnOut) { Enter(TakesItsBody); }
		}
		if (Part() == SinksOff && Begins())
		{
			const uint32 Before = bHerSideIsLeft ? GoesLeft : GoesRight, Behind = bHerSideIsLeft ? GoesRight : GoesLeft;
			const std::array<uint32, 4> InTurn{Before | GoesDown, Before | GoesUp, Behind | GoesDown, Behind | GoesUp};
			Hold(InTurn[Pick({8, 6, 6, 5})]);
		}
		if (Part() == FloatsThere) { FloatsBesideHer(bDrawnOut); }
		if (Part() == RestsThere)
		{
			if (Begins())
			{
				Until = RestsFor();
				Hold(GoesOn);
				if (bDrawnOut) { Enter(TakesItsBody); }
			}
			if (bDrawnOut) { Enter(TakesItsBody); }
			if (Until <= Steps())
			{
				if (!IsTime(SpitsAhead) && !IsTime(SpitsUp)) { return true; }
				Enter(TakesItsBody);
			}
		}
		if (Part() == SinksToHer && Begins())
		{
			constexpr int32 OfThese = 9;
			const int32 ToHerLeft = bHerSideIsLeft ? 4 : 5;
			Hold(Pick({ToHerLeft, OfThese - ToHerLeft}) == 1 ? GoesRight : GoesLeft);
			if (Pick({5, 1}) == 1) { HoldToo(GoesUp); }
		}
		if (Part() == BitesHer)
		{
			if (Begins())
			{
				NotAgainYet(ByHand);
				const bool bInReach = HasHerIn(Reach);
				Hold(bInReach ? Strikes : 0);
				Until = bInReach ? BitesFor : 0;
			}
			if (Presses(Strikes) && (Until < Steps() || 1 < TimesMet)) { Hold(0); }
		}
		if (Part() == IsDone && Begins()) { return true; }
		return Row(Moves);
	}

	bool FClassicGeist::GoForHer()
	{
		enum : uint8 { TurnsFirst, FloatsThere, BitesHer, RestsThen, SinksOff, IsDone, LosesItsBody };
		static constexpr uint8 Moves[]{Turns, Goes, Bites, Stands, Sinks, Nothing, Changes};
		constexpr int32 FollowsFor = 90, AimsEvery = 30;
		TurnsToHer(TurnsFirst);
		if (Part() == FloatsThere) { FloatsBesideHer(false); }
		if (Part() == BitesHer)
		{
			if (Begins())
			{
				Hold(Strikes);
				if (IsTime(SpitsUp))
				{
					Until = FollowsFor;
					NotAgainYet(SpitsUp);
					HoldToo(StrikesElse | GoesStraight);
				}
				else if (IsTime(SpitsAhead))
				{
					Until = 0;
					NotAgainYet(SpitsAhead);
				}
				else { Enter(RestsThen); }
			}
			if (Presses(StrikesElse) && Her() != nullptr)
			{
				if (Steps() % AimsEvery == 0) { Goal = PlaceIn(AtHer, Her()->SideOf(Place[0]), Her()->Place); }
				if (!HasHerIn(Close)) { Press(WaysTo(Goal)); }
				else if (HasHerIn(Closer)) { Press(WayBack()); }
			}
			if (Presses(Strikes) && (1 < TimesMet || WhereIn(Close) == FZone::TooNear || Until <= Steps())) { Hold(0); }
		}
		if (Part() == RestsThen)
		{
			if (Begins())
			{
				Until = RestsFor();
				Hold(GoesOn);
			}
			if (HasHerIn(Closer) && IsTime(BySinking)) { Enter(SinksOff); }
			if (Until <= Steps())
			{
				if (IsDrawnOut()) { return true; }
				Enter(LosesItsBody);
			}
		}
		if (Part() == IsDone) { return true; }
		if (Part() == SinksOff && Begins()) { NotAgainYet(BySinking); }
		return Row(Moves);
	}

	bool FClassicGeist::IsDrawnOut() const
	{
		return std::ranges::any_of(World.Listed(), [this](FClassicActor* const Each) { return IsClassicLightNear(*this, *Each); });
	}

	bool FClassicGeist::Plays(int16 Animation)
	{
		if (!BeatBegins()) { return AnimationOver(); }
		Restart(Animation);
		return false;
	}

	bool FClassicGeist::Stand()
	{
		static constexpr int16 Standing[Forms]{0x00, 0x2B, 0x36};
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Play(Standing[Form]); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(Motion());
		return bOver && !Presses(GoesOn);
	}

	bool FClassicGeist::Walk()
	{
		enum : uint8 { Begun, Walks, Halts };
		constexpr int32 HaltsAtKey = 0x0B, HaltsAtKeyElse = 0x13;
		bool bOver = false;
		if (Beat() == Begun)
		{
			if (PressesOnly(WayAhead())) { EnterBeat(Walks); }
			else { bOver = true; }
		}
		if (Beat() == Walks)
		{
			if (BeatBegins()) { Restart(Stepping); }
			if ((KeyBegins(HaltsAtKey) || KeyBegins(HaltsAtKeyElse)) && !PressesOnly(WayAhead())) { EnterBeat(Halts); }
			Stride(DarkstalkerSteps);
		}
		if (Beat() == Halts) { bOver = Plays(Halting); }
		MoveBy(Motion());
		return bOver;
	}

	bool FClassicGeist::Float()
	{
		enum : uint8 { Begun, SetsOff, IsOff, Halts, BacksOff, IsBacking, HaltsToo };
		/** By these four, without a body and with one. */
		static constexpr int16 InTurn[2][4]{{0x2C, 0x2D, 0x2E, 0x2F}, {0x37, 0x38, 0x39, 0x3A}};
		const int16 (&Its)[4] = InTurn[Form == Bodily ? 1 : 0];
		bool bOver = false;
		if (Beat() == Begun)
		{
			if (PressesOnly(WayAhead())) { EnterBeat(SetsOff); }
			else if (PressesOnly(WayBack())) { EnterBeat(BacksOff); }
			else { bOver = true; }
		}
		const auto Along = [&](uint8 From, uint32 Pressed, int16 Off, int16 Rests)
		{
			if (Beat() == From)
			{
				if (BeatBegins()) { Restart(Off); }
				else { EnterBeat(static_cast<uint8>(From + 1)); }
			}
			if (Beat() == From + 1)
			{
				if (PressesOnly(Pressed))
				{
					GoBy(Motion());
					RiseBy(Motion());
				}
				else { EnterBeat(static_cast<uint8>(From + 2)); }
			}
			if (Beat() == From + 2) { bOver = Plays(Rests) || bOver; }
		};
		Along(SetsOff, WayAhead(), Its[0], Its[1]);
		Along(BacksOff, WayBack(), Its[2], Its[3]);
		MoveBy(Motion());
		return bOver;
	}

	bool FClassicGeist::Come()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				if (Form != Bodily) { Restart(Form == Walking ? RisesFirst : GeistComes); }
			}
			else if (AnimationOver()) { bOver = true; }
			else if (Form == Walking) { StrikeWith(GeistBlows[OfRising]); }
		}
		MoveBy(Motion());
		return bOver;
	}

	FClassicFoe::FPoint FClassicGeist::RisesAt()
	{
		constexpr float Beyond = 150.0f, OverGround = -150.0f;
		FPoint At = Place;
		const auto GroundThere = [this](float X) { return World.Floors.At(World.Within(X)).value_or(0.0f); };
		if (Form == Walking)
		{
			constexpr float FarOff = 550.0f, Off = 300.0f;
			const float Apart = Presses(GoesDown) ? Beyond : Presses(GoesUp) ? FarOff : Off;
			if (Her() != nullptr && Presses(AnyWay)) { At[0] = Presses(GoesLeft) ? Her()->Place[0] - Apart : Her()->Place[0] + Apart; }
			At[1] = GroundThere(At[0]);
			return At;
		}
		if (Form != Unseen || Her() == nullptr) { return {}; }
		constexpr float FarOff = 350.0f, Off = 150.0f;
		const float Apart = Presses(GoesDown) ? FarOff : Off;
		At[0] = Her()->Place[0];
		if (Presses(GoesLeft)) { At[0] -= Apart; }
		else if (Presses(GoesRight)) { At[0] += Apart; }
		else { At[0] = static_cast<float>((Draw() & 1) * 2 - 1) * Apart + At[0]; }
		At[1] = GroundThere(At[0]) + (Presses(GoesUp) ? OverGround : 0.0f);
		return At;
	}

	bool FClassicGeist::Sink()
	{
		enum : uint8 { Begun, GoesIn, IsUnder, ComesOut };
		constexpr int32 LosesBodyAt = 2, StaysFor = 30;
		if (Beat() == Begun)
		{
			if (BeatBegins())
			{
				NotAgainYet(BySinking);
				if (Form == Bodily) { Restart(LosesBody); }
				else { EnterBeat(GoesIn); }
			}
			else if (AnimationOver()) { EnterBeat(GoesIn); }
			else if (Animation() == LosesBody && KeyBegins(LosesBodyAt)) { Form = Unseen; }
		}
		if (Beat() == GoesIn)
		{
			if (BeatBegins())
			{
				if (Form != Bodily) { Play(Form == Walking ? SinksIn : GeistSinks); }
			}
			else if (AnimationOver()) { EnterBeat(IsUnder); }
			else if (Form == Walking) { StrikeWith(GeistBlows[OfSinking]); }
		}
		if (Beat() == IsUnder)
		{
			if (BeatBegins())
			{
				Rest();
				SunkFor = Presses(Runs) ? 0 : StaysFor + (Presses(Strikes) ? StaysFor : 0) + (Presses(StrikesElse) ? 2 * StaysFor : 0);
			}
			if (SunkFor <= BeatSteps())
			{
				bHidden = true;
				EnterBeat(ComesOut);
			}
		}
		bool bOver = false;
		if (Beat() == ComesOut)
		{
			if (BeatBegins())
			{
				bHidden = false;
				Place = RisesAt();
				Face(Place[0] < NearerX(HerX()) ? 1.0f : -1.0f);
				if (Form != Bodily) { Play(Form == Walking ? RisesAgain : GeistRises); }
			}
			else if (AnimationOver()) { bOver = true; }
			else if (Form == Walking) { StrikeWith(GeistBlows[OfRising]); }
		}
		MoveBy(Motion());
		return bOver;
	}

	bool FClassicGeist::Stagger()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins() && Form != Unseen)
			{
				Restart(Form == Bodily ? ReelsBodily : Reeling);
				FaceStriker();
				ThrowByBlow(0.7f, 0.7f, true, true, {0.3f, 0.3f});
			}
			bOver = AnimationOver();
		}
		MoveBy(MotionStruck());
		return bOver;
	}

	void FClassicGeist::FallsToShreds()
	{
		FClassicEffect& Its = World.Effects.emplace_back();
		Its.Picture.Use(World.FindArt(Geists[0].Art));
		Its.Picture.Set(Form == Walking ? Shreds : ShredsBodily);
		Its.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + Layer);
		Its.Place = Place;
		Its.bMirrored = Side < 0.0f;
		// What is left of it lies where that comes from.
		const FPoint Aside = Form == Walking ? FPoint{-130.0f, -120.0f} : FPoint{-55.0f, -102.0f};
		Place = {Side * Aside[0] + Place[0], Place[1] + Aside[1]};
	}

	bool FClassicGeist::Fly()
	{
		enum : uint8 { Begun, IsOff, IsDownNow, LiesThere, IsWholeAgain, Ends = 10 };
		constexpr int32 TurnsEvery = 3, LiesFor = 0x1F;
		constexpr float WholeOver = -137.0f;
		Press(KeepsFlying | SlowsDownNow | FallsNow);
		bool bOver = false;
		if (Beat() == Begun)
		{
			if (BeatBegins())
			{
				FaceStriker();
				if (IsDead()) { EnterBeat(Ends); }
				else if (Form != Unseen)
				{
					Restart(Form == Walking ? IsHit : IsHitBodily);
					ThrowByBlow(1.5f, 0.5f, false, true, {0.2f, 0.1f});
				}
			}
			else if (AnimationOver()) { EnterBeat(IsOff); }
		}
		if (Beat() == IsOff)
		{
			if (BeatBegins())
			{
				Restart(IsTorn);
				FallsToShreds();
			}
			else if (Landed())
			{
				EnterBeat(IsDownNow);
				Tilt = 0.0f;
			}
			else if (BeatSteps() % TurnsEvery == 0)
			{
				// Its head goes before, a quarter off its flight.
				const float Down = -(Speed[1] * Side), Across = Side * Speed[0];
				Tilt = -(Atan2f(-Across, Side * Down) * Side);
			}
		}
		if (Beat() == IsDownNow && Plays(FallsApart)) { EnterBeat(LiesThere); }
		if (Beat() == LiesThere && LiesFor <= BeatSteps()) { EnterBeat(IsWholeAgain); }
		if (Beat() == IsWholeAgain)
		{
			/** Where it stands then, from where it lay, by how it got up. */
			static constexpr float Asides[]{-168.0f, 182.0f, 282.0f};
			if (BeatBegins()) { Restart(Form == Walking ? static_cast<int32>(IsWhole) : WholeBodily + static_cast<int32>(Pick({1, 1, 1}))); }
			else if (AnimationOver())
			{
				bOver = true;
				if (Form == Bodily) { Place = {Side * Asides[Animation() - WholeBodily] + Place[0], Place[1] + WholeOver}; }
			}
			StrikeWith(GeistBlows[OfLying]);
		}
		if (Beat() == Ends)
		{
			Press(Aloft | KeepsGoing | KeepsFlying);
			if (Plays(Form == Walking ? Dies : DiesBodily))
			{
				if (Form == Walking) { Leave(2, 1); }
				else { Leave(3, 3); }
			}
		}
		MoveBy(MotionStruck());
		return bOver;
	}

	bool FClassicGeist::HopBack()
	{
		enum : uint8 { Begun, IsAloft, IsDownNow };
		constexpr int32 HopsAtKey = 6;
		Press(KeepsFlying);
		bool bOver = false;
		if (Beat() == Begun)
		{
			if (BeatBegins())
			{
				Restart(Hopping);
				NotAgainYet(ByHop);
			}
			if (KeyBegins(HopsAtKey))
			{
				Lift(Motion().Lifts, Motion().MostLift);
				Push(Motion().Gain, Motion().Most);
				EnterBeat(IsAloft);
			}
		}
		if (Beat() == IsAloft && !BeatBegins() && Landed()) { EnterBeat(IsDownNow); }
		if (Beat() == IsDownNow) { bOver = Plays(HasHopped); }
		MoveBy(Motion());
		return bOver;
	}

	bool FClassicGeist::Punch()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				NotAgainYet(ByHand);
				Restart(Punching);
			}
			else { bOver = AnimationOver(); }
		}
		StrikeWith(GeistBlows[OfPunch]);
		MoveBy(Motion());
		return bOver;
	}

	void FClassicGeist::LetGoOfSpittle(int32 Which)
	{
		constexpr float Fast = 12.0f, Lowest = 10.0f, Apart = 20.0f, Quarter = 90.0f;
		auto It = std::make_unique<FClassicGeistSpittle>(World, Flags);
		It->Face(Side);
		It->Place = {Side * 30.0f + Place[0], Place[1] - 135.0f};
		const float Angle = ((static_cast<float>(Which) * Apart + Lowest) * Side - Quarter) * Radian;
		It->Speed = {Cosf(Angle) * Fast, Sinf(Angle) * Fast};
		World.Add(std::move(It));
	}

	bool FClassicGeist::Spit()
	{
		enum : uint8 { Begun, Ahead, Up };
		constexpr std::size_t OfMouth = 1;
		static constexpr int32 AheadAt = 1, UpAt[]{1, 9, 0x11};
		if (Beat() == Begun) { EnterBeat(Presses(GoesUp) ? Up : Ahead); }
		bool bOver = false;
		if (Beat() == Ahead)
		{
			if (BeatBegins())
			{
				NotAgainYet(SpitsAhead);
				Restart(SpitsOne);
			}
			else if (AnimationOver()) { bOver = true; }
			else if (KeyBegins(AheadAt, OfMouth)) { LetGoOfSpittle(1); }
		}
		if (Beat() == Up)
		{
			if (BeatBegins())
			{
				NotAgainYet(SpitsUp);
				Restart(SpitsThree);
			}
			else if (AnimationOver()) { bOver = true; }
			else if (const auto At = std::ranges::find_if(UpAt, [this](int32 Each) { return KeyBegins(Each, OfMouth); }); At != std::end(UpAt))
			{
				LetGoOfSpittle(static_cast<int32>(At - UpAt));
			}
		}
		MoveBy(Motion());
		return bOver;
	}

	void FClassicGeist::Trembles(int32 Of)
	{
		for (float& Each : Place) { Each = static_cast<float>(Draw() % Of - Of / 2) + Each; }
	}

	bool FClassicGeist::Change()
	{
		enum : uint8 { Begun, Takes, Loses };
		constexpr int32 TakesAt = 3, LosesAt = 2, TremblesOf = 5;
		bool bOver = false;
		if (Beat() == Begun && Form != Walking) { EnterBeat(Form == Bodily ? Loses : Takes); }
		if (Beat() == Takes)
		{
			bOver = Plays(TakesBody);
			if (!bOver && Animation() == TakesBody && KeyBegins(TakesAt)) { Form = Bodily; }
			Trembles(TremblesOf);
		}
		if (Beat() == Loses)
		{
			bOver = Plays(LosesBody);
			if (!bOver && Animation() == LosesBody && KeyBegins(LosesAt)) { Form = Unseen; }
		}
		MoveBy(Motion());
		return bOver;
	}

	bool FClassicGeist::Bite()
	{
		enum : uint8 { Begun, SetsOff, IsOff, Ends };
		constexpr int32 TakesAt = 3, SetsOffAt = 4, EndsAt = 9, TremblesOf = 7;
		if (Beat() == Begun)
		{
			if (BeatBegins())
			{
				TimesMet = 0;
				if (Form == Bodily) { EnterBeat(SetsOff); }
				else if (Form == Unseen) { Restart(TakesBody); }
			}
			else
			{
				if (KeyBegins(TakesAt)) { Form = Bodily; }
				if (KeyBegins(SetsOffAt)) { EnterBeat(SetsOff); }
				else { Trembles(TremblesOf); }
			}
		}
		if (Beat() == SetsOff)
		{
			if (BeatBegins()) { Restart(Biting); }
			EnterBeat(IsOff);
		}
		if (Beat() == IsOff)
		{
			if (KeyBegins(EndsAt) && !Presses(Strikes)) { EnterBeat(Ends); }
			else
			{
				GoBy(Motion());
				RiseBy(Motion());
				StrikeWith(GeistBlows[OfBite]);
			}
		}
		const bool bOver = Beat() == Ends && Plays(HasBitten);
		MoveBy(Motion());
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicGeist(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		if (Variant == FClassicGeist::OfSpittle) { return std::make_unique<FClassicGeistSpittle>(World, Flags); }
		return std::make_unique<FClassicGeist>(World, Flags, Variant == FClassicGeist::OfGeist || Variant == FClassicGeist::OfGeistElse);
	}
}

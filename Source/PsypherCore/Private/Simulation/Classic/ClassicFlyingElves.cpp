#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SineCosine.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <bitset>
#include <cmath>
#include <numbers>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr float Pi = std::numbers::pi_v<float>, WholeTurn = 2.0f * Pi, QuarterTurn = 1.5707964f, Degree = 0.017453292f;
		constexpr float NoLength = 1.1920929e-07f;
		constexpr float AboveHer = -100.0f;

		using FPoint = std::array<float, 2>;

		float Length(const FPoint& Of) { return std::sqrt(Of[0] * Of[0] + Of[1] * Of[1]); }
		float Far(const FPoint& From, const FPoint& To) { return Length({From[0] - To[0], From[1] - To[1]}); }
	}

	/** An elf that flies: she keeps off whom she is after, goes about them, and shoots from near and from afar. */
	class FClassicElfHunter : public FClassicFoe
	{
	public:
		FClassicElfHunter(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicElfHunter(InWorld, InFlags, FlyingElves[0]) {}

		/** Whether an arrow of hers met whom she shot at. */
		void Tell(bool bMet)
		{
			Hits[NextHit] = bMet;
			NextHit = (NextHit + 1) % Hits.size();
		}

	protected:
		/** The steps until she does each of three things again: goes about, and two ways to strike from afar. */
		using FWaits = std::array<int32, 3>;
		static constexpr FZone TooNear{-150.0f, -300.0f, 150.0f, 100.0f}, Beside{-750.0f, -250.0f, -250.0f, -150.0f};

		enum EPlan : uint8 { Rests, FliesAbout, ShootsAtHer };
		enum EMove : uint8 { Stands = 3, Turns, Flies, Shoots, SpringsBack, SpringsAway, Staggers, Lies };

		FClassicElfHunter(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicFoeKind& InKind);
		EComes ComesBy() const override { return EComes::FromAbove; }

		bool Carry(uint8 Number) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override { Hurt(By, Staggers, Lies); }
		void Frozen() override
		{
			Play(IsFrozen);
			TumblesAbout();
		}
		void ShowsFrozen() override { Play(IsFrozen); }
		void Reflect() override { ++Clock; }
		int32 RestsFor() override { return Draw() % 30 + 30; }
		/** The phozons she leaves, and how many of them at once. */
		virtual std::array<int32, 2> Phozons() const { return {1, 1}; }
		/** About her goal, in which of the zones she flies to a place next. */
		virtual const FZone& ChooseZone();

		bool IsDue(std::size_t Which) const { return Due[Which] <= Clock; }
		/** The whole wait again, or a share of it by chance. */
		void WaitAgain(std::size_t Which, const FWaits& Waits) { Due[Which] = Waits[Which] + Clock; }
		void WaitAgain(std::size_t Which, const FWaits& Waits, float Least, float Most)
		{
			Due[Which] = static_cast<int32>(Between(Least, Most) * static_cast<float>(Waits[Which])) + Clock;
		}
		bool IsTooNear() const { return Her() != nullptr && TooNear.Holds(Place, Side, Her()->Place); }

		/** Which way she aims. */
		float Aim = 0.0f;

	private:
		static constexpr FWaits HunterWaits{300, 420, 420};
		static constexpr FZone Away{-1200.0f, -170.0f, -800.0f, -30.0f};

		enum EShows : int16
		{
			Standing = 0x00, AheadBegins = 0x01, AheadEnds = 0x02, GoesAhead = 0x03, BackBegins = 0x04, BackEnds = 0x05, GoesBack = 0x06,
			TurnsRound = 0x07, Reels = 0x08, FallsOver = 0x09, FallsDead = 0x0A, Springs = 0x0B, LandsDead = 0x0C, LiesDead = 0x0D,
			IsFrozen = 0x0E, TakesArrow = 0x0F, AimsHigh = 0x10, AimsAhead = 0x14, AimsLow = 0x17, AimsDown = 0x1A,
		};

		bool FliesAboutHer();
		bool PlansShot();
		bool FliesOn();
		bool ShootsArrows();
		/** Her bow held as her aim asks, and she turned to its side. */
		void HoldBow();
		/** From one way of holding it to another, or (turned about) to the same on the other side. */
		void SwingBow(int32 From, int32 To, bool bTurns);
		void LetGo();
		bool Spring(bool bAway);
		bool IsStaggered();
		bool FallsToGround();

		/** For how long the bow is drawn. */
		int32 Drawn = 0;
		int32 Clock = 0;
		FWaits Due{};
		/** Of her last arrows those that met whom she shot at. */
		std::bitset<27> Hits;
		std::size_t NextHit = 0;
	};

	/** What the two let go: it flies from them until it meets somebody or is met, and is gone in its own way. */
	class FClassicElfShot : public FClassicFoe
	{
	protected:
		/** Which of the shots it is, is all the state it has. */
		enum EShot : uint8 { Arrow, Cloud, Blessing };
		static constexpr uint16 ShotsKind = 0x45;

		FClassicElfShot(FClassicWorld& InWorld, const FClassicFlags& InFlags, EShot Which, const FClassicFoeKind& InKind) : FClassicFoe(InWorld, InFlags, InKind)
		{
			constexpr uint8 LayerOfShots = 6;
			SetState(Which);
			bLeavesArea = bNoShadow = true;
			SetLayer(LayerOfShots);
		}
		FClassicElfShot(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicElfHunter& By, EShot Which, const FClassicFoeKind& InKind, const FPoint& Off)
			: FClassicElfShot(InWorld, InFlags, Which, InKind)
		{
			Owner = &By;
			Face(By.Side);
			Place = {Side * Off[0] + By.Place[0], Off[1] + By.Place[1]};
		}
	};

	class FClassicElfArrow final : public FClassicElfShot
	{
	public:
		FClassicElfArrow(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicElfHunter& By, const FPoint& Off, const FPoint& Goes)
			: FClassicElfShot(InWorld, InFlags, By, Arrow, ArrowKind, Off), Hunter(By)
		{
			bOtherWay = true;
			Speed = Goes;
		}

	private:
		enum : uint8 { IsFlying, IsStuck, Misses, IsDone };
		static constexpr FClassicFoeKind ArrowKind{ShotsKind, {}, FlyingElves[0].Art};

		bool Carry(uint8) override
		{
			constexpr float Gravity = 0.2f, Fades = 1.0f / 30.0f;
			constexpr int32 FliesFor = 300, Flying = 0x24;
			Stance.bPassesThrough = true;
			StrikeWith(ElfBlows[0]);
			Lift(Gravity);
			if (Beat() == IsFlying)
			{
				if (Begins())
				{
					Until = FliesFor - (Draw() & 0xF);
					Play(Flying);
				}
				TurnToFlight();
				if (Until <= Steps() || Landed()) { EnterBeat(IsStuck); }
			}
			if (Beat() == IsStuck)
			{
				Stance.bUntouched = true;
				if (FadeAway(Fades) || IsOutOfSight()) { EnterBeat(Misses); }
			}
			if (Landed()) { Rest(); }
			if (Beat() == Misses)
			{
				EnterBeat(IsDone);
				Tell(false);
			}
			bGone = Beat() == IsDone;
			return false;
		}
		void Struck(FClassicCharacter*) override { EnterBeat(Misses); }
		void HasMet(FClassicCharacter& Whom) override
		{
			Tell(&Whom == Her());
			EnterBeat(IsDone);
		}
		void Tell(bool bMet) const
		{
			if (Owner != nullptr) { Hunter.Tell(bMet); }
		}

		FClassicElfHunter& Hunter;
	};

	/** A cloud that makes dizzy. */
	class FClassicElfCloud final : public FClassicElfShot
	{
	public:
		FClassicElfCloud(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicElfHunter& By, const FPoint& Off, const FPoint& Goes)
			: FClassicElfShot(InWorld, InFlags, By, Cloud, CloudKind, Off)
		{
			IsOfAnySize();
			Speed = Goes;
		}
		/** Let go by another than an elf. */
		FClassicElfCloud(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicElfShot(InWorld, InFlags, Cloud, CloudKind) { IsOfAnySize(); }

	private:
		enum : uint8 { Drifts, Bursts = 2 };
		static constexpr FClassicFoeKind CloudKind{ShotsKind, {}, {"EFFECT.MBS", "EFFECT.FTX"}};

		void IsOfAnySize() { Scale[0] = Scale[1] = Between(0.5f, 0.8f); }

		bool Carry(uint8) override
		{
			constexpr int32 DriftsFor = 0xB4, Drifting = 0x51, Bursting = 0x53, SoundOfIt = 0x1E8;
			Stance.bPassesThrough = true;
			if (Beat() == Drifts)
			{
				if (BeatBegins()) { Play(Drifting); }
				if (!Landed() && BeatSteps() < DriftsFor) { Tilt = -(Atan2f(Side * Speed[0], Side * (Side * Speed[1])) * Side); }
				else
				{
					Sounds(SoundOfIt);
					EnterBeat(Bursts);
				}
			}
			if (Beat() == Bursts)
			{
				if (BeatBegins())
				{
					Tilt = 0.0f;
					Rest();
					Play(Bursting);
				}
				else if (AnimationOver()) { bGone = true; }
			}
			StrikeWith(ElfBlows[1]);
			return false;
		}
		void Struck(FClassicCharacter*) override { EnterBeat(Bursts); }
		void HasMet(FClassicCharacter&) override { EnterBeat(Bursts); }
	};

	/** A light that goes to one of the foes in a curve and mends them. */
	class FClassicElfBlessing final : public FClassicElfShot
	{
	public:
		FClassicElfBlessing(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicElfHunter& By, const FPoint& Off, FClassicCharacter& InFor)
			: FClassicElfShot(InWorld, InFlags, By, Blessing, BlessingKind, Off), For(&InFor)
		{
		}

	private:
		enum : uint8 { Starts, GoesNear, GoesFar };
		/** Where each of the two bends between is: so much of the way along, so far beside it, and turned so from it. */
		struct FBeside
		{
			float Along = 0.0f, Off = 0.0f, Turned = 0.0f;
		};
		static constexpr FClassicFoeKind BlessingKind{ShotsKind, {}, {"EFFECT.MBS", "EFFECT.FTX"}};

		bool Carry(uint8) override;
		void ChooseCurve(const FPoint& Way);

		FClassicCharacter* For;
		FPoint From{};
		std::array<FClassicBend, 4> Bends{};
		std::array<FBeside, 2> Middles{};
	};

	/** The one that breathes clouds, and sings so that the wounds of those about her close. */
	class FClassicElfWitch final : public FClassicElfHunter
	{
	public:
		FClassicElfWitch(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicElfHunter(InWorld, InFlags, FlyingElves[1]) {}

	private:
		enum EWitchPlan : uint8 { BreathesAtHer = 12, BlessesAll };
		enum EWitchMove : uint8 { Breathes = 14, Sings };
		static constexpr FWaits WitchWaits{300, 300, 600};
		static constexpr FZone InHerSight{-900.0f, -300.0f, -450.0f, -150.0f}, AboutHer{-450.0f, -Boundless, 450.0f, Boundless};
		static constexpr FPoint Mouth{80.0f, -140.0f};

		bool Carry(uint8 Number) override;
		void Choose() override;
		int32 Shown(int32 Index) const override
		{
			/** What both do she does as herself. */
			constexpr int32 OfBoth = 0x0F, HerOwn = 0x42;
			return 0 <= Index && Index < OfBoth ? Index + HerOwn : Index;
		}
		std::array<int32, 2> Phozons() const override { return {3, 2}; }
		const FZone& ChooseZone() override { return IsSeen() ? InHerSight : Beside; }
		bool IsSeen() const { return Her() != nullptr && SideOf(HerX()) * Her()->Side <= 0.0f; }

		bool PlansBreath();
		bool PlansBlessing();
		bool BreathesClouds();
		bool SingsToAll();
		/** Whom she goes for is straight before her, or before another that stands between. */
		bool IsBeforeHer() const;
		float AimAtHer() const;
		/** Lets a light go to whoever about her is hurt the most; false when nobody is. */
		bool BlessesOne();
	};

	FClassicElfHunter::FClassicElfHunter(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicFoeKind& InKind)
		: FClassicFoe(InWorld, InFlags, InKind)
	{
		constexpr std::array<float, 3> AtFirst{0.3f, 0.5f, 0.3f};
		constexpr uint8 LayerOverGround = 4;
		bOtherWay = true;
		Press(SlowsDown | SlowsAloft);
		for (std::size_t Which = 0; Which < Due.size(); ++Which) { WaitAgain(Which, HunterWaits, 0.0f, AtFirst[Which]); }
		SetLayer(LayerOverGround);
		SetState(Rests);
	}

	bool FClassicElfHunter::Carry(uint8 Number)
	{
		bool bOver = false;
		switch (Number)
		{
			case Rests:
			{
				static constexpr uint8 Moves[]{Turns, Stands};
				TurnsToHer(0);
				return (Part() == 1 && HasRested()) || Row(Moves);
			}
			case FliesAbout: return FliesAboutHer();
			case ShootsAtHer: return PlansShot();
			case Stands:
				if (Beat() == 0)
				{
					if (BeatBegins()) { Play(Standing); }
					else { bOver = AnimationOver(); }
				}
				RiseBy(ElfFlies);
				break;
			case Turns: bOver = TurnsAbout(TurnsRound); break;
			case Flies: return FliesOn();
			case Shoots: return ShootsArrows();
			case SpringsBack: return Spring(false);
			case SpringsAway: return Spring(true);
			case Staggers: return IsStaggered();
			case Lies: return FallsToGround();
			default: return false;
		}
		MoveBy(ElfFlies);
		return bOver;
	}

	void FClassicElfHunter::Choose()
	{
		/** When so few of her last arrows met whom she shot at she goes elsewhere the sooner. */
		constexpr float FewHits = 0.2f;
		constexpr int32 GoesAbout = 2, Sooner = 5, ShootsSo = 5;
		if (IsTooNear()) { return SetState(SpringsBack); }
		const bool bMisses = static_cast<float>(Hits.count()) / static_cast<float>(Hits.size()) < FewHits;
		const std::size_t Which = Pick({1, IsDue(0) ? (bMisses ? GoesAbout * Sooner : GoesAbout) : 0, IsDue(1) ? ShootsSo : 0, IsDue(2) ? ShootsSo : 0});
		if (0 < Which) { WaitAgain(Which - 1, HunterWaits); }
		SetState(Which == 0 ? Rests : Which == 1 ? FliesAbout : ShootsAtHer);
	}

	const FClassicFoe::FZone& FClassicElfHunter::ChooseZone()
	{
		constexpr float FarOff = 600.0f;
		return Pick({1, FarOff < Far(Place, Her()->Place) ? 5 : 0}) == 0 ? Beside : Away;
	}

	bool FClassicElfHunter::FliesAboutHer()
	{
		enum : uint8 { Looks, TurnsFirst, GoesThere, TurnsThen, RestsThen };
		static constexpr uint8 Moves[]{Rests, Turns, Flies, Turns, Stands};
		constexpr float OverGround = 50.0f, LowerFrom = 200.0f, NearHer = 400.0f, NearGoal = 200.0f, StepsBefore = 15.0f;
		if (Her() == nullptr) { return true; }
		if (Part() == Looks && Begins())
		{
			const float Off = Far(Place, Her()->Place);
			const FZone& Zone = ChooseZone();
			Goal = PlaceIn(Zone, Her()->SideOf(Place[0]), NearGround(Place, Ground, LowerFrom, OverGround));
			Enter(Off < NearHer || Far(Place, Goal) < NearGoal ? GoesThere : TurnsFirst);
		}
		if (Part() == TurnsFirst && Begins()) { Press(WayTo(Goal[0])); }
		if (Part() == GoesThere)
		{
			if (Begins())
			{
				Hold(WaysTo(Goal) | GoesStraight);
			}
			// Each way is let go as soon as what is left of it goes by while she slows.
			const FPoint Stops{Goal[0] - Speed[0] * StepsBefore, Goal[1] - Speed[1] * StepsBefore};
			LetGoOf(WaysPast(Stops));
		}
		TurnsToHer(TurnsThen);
		return (Part() == RestsThen && HasRested()) || Row(Moves);
	}

	bool FClassicElfHunter::PlansShot()
	{
		enum : uint8 { TurnsFirst, Shot, AfterShot, Lob, AfterLob, RestsThen };
		static constexpr uint8 Moves[]{Turns, Shoots, Rests, Shoots, Rests, Stands};
		constexpr float NotFar = 500.0f, TooFar = 900.0f, Hastens = 300.0f, Fastest = 0.7853982f;
		constexpr int32 GivesUp = 300, Haste = 5;
		constexpr FPoint Bow{20.0f, -120.0f};
		if (Her() == nullptr) { return true; }
		TurnsToHer(TurnsFirst);
		const FPoint At{Her()->Place[0], Her()->Place[1] + AboveHer};
		const auto DrawsFor = [this](float Least, float Most)
		{
			Until = static_cast<int32>(Between(Least, Most));
			Drawn = 0;
		};
		const auto Hurries = [&]
		{
			if (Far(Place, At) < Hastens) { Until = Until < Haste ? 1 : Until - Haste; }
		};
		if (Part() == Shot)
		{
			if (Begins())
			{
				const float Off = Far(Place, Her()->Place);
				if (TooFar < Off) { Enter(Lob); }
				else if (Off < NotFar) { DrawsFor(5.0f, 30.0f); }
				else { DrawsFor(60.0f, 300.0f); }
			}
			if (Part() == Shot && Steps() < GivesUp)
			{
				Hurries();
				const FPoint Way{At[0] - (Bow[0] * Side + Place[0]), At[1] - (Bow[1] + Place[1])};
				const float Off = Length(Way), Over = NoLength <= Off ? 1.0f / Off : 0.0f;
				Aim = TurnedTo(Aim, Atan2f(Way[1] * Over, Way[0] * Over), Fastest, Degree);
				if (Drawn < Until) { Press(Strikes); }
			}
		}
		if (Part() == Lob)
		{
			if (Begins()) { DrawsFor(150.0f, 300.0f); }
			if (Steps() < GivesUp)
			{
				Hurries();
				Aim = (Side * 10.0f - 90.0f) * Degree;
				if (Drawn == 0 || Drawn < Until) { Press(Strikes); }
			}
			Press(StrikesElse);
		}
		if (Part() == AfterShot || Part() == AfterLob) { Enter(RestsThen); }
		return (Part() == RestsThen && HasRested()) || Row(Moves);
	}

	bool FClassicElfHunter::FliesOn()
	{
		enum : uint8 { Starts, SetsOff, Ahead, ComesToRest, SetsBack, Back, RestsBack };
		const auto Goes = [this](uint32 Way) { return (Presses() & AnyWay) == Way; };
		bool bOver = false;
		if (Beat() == Starts && BeatBegins())
		{
			if (Goes(WayAhead()))
			{
				Restart(AheadBegins);
				EnterBeat(SetsOff);
			}
			else if (Goes(WayBack()))
			{
				Restart(BackBegins);
				EnterBeat(SetsBack);
			}
			else { return true; }
		}
		if (Beat() == SetsOff && AnimationOver())
		{
			Play(GoesAhead);
			EnterBeat(Ahead);
		}
		if (Beat() == Ahead && !Goes(WayAhead())) { EnterBeat(ComesToRest); }
		if (Beat() == SetsBack && AnimationOver())
		{
			Play(GoesBack);
			EnterBeat(Back);
		}
		if (Beat() == Back && !Goes(WayBack())) { EnterBeat(RestsBack); }
		const FClassicFoeMotion& Motion = Beat() < SetsBack ? ElfFlies : ElfBacks;
		if (Beat() == ComesToRest || Beat() == RestsBack)
		{
			if (BeatBegins()) { Restart(Beat() == ComesToRest ? AheadEnds : BackEnds); }
			else { bOver = AnimationOver(); }
		}
		else if (Beat() != Starts)
		{
			GoBy(Motion);
			RiseBy(Motion);
		}
		MoveBy(Motion);
		return bOver;
	}

	void FClassicElfHunter::HoldBow()
	{
		struct FHold
		{
			float To;
			int16 Shows;
		};
		static constexpr std::array<FHold, 3> Holds{{{1.0471976f, AimsHigh}, {1.9198622f, AimsAhead}, {2.6179938f, AimsLow}}};
		float Off = Fmodf(Aim + QuarterTurn, WholeTurn);
		if (Pi < Off) { Off = -(WholeTurn - Off); }
		const float Towards = Off < 0.0f ? -1.0f : 1.0f;
		const auto Way = std::ranges::find_if(Holds, [&](const FHold& Each) { return Off * Towards < Each.To; });
		const int32 Shows = Way == Holds.end() ? AimsDown : Way->Shows;
		const bool bAnew = AnimationOver() || Side != Towards;
		Face(Towards);
		if (bAnew) { Restart(Shows); }
		else { Play(Shows); }
	}

	void FClassicElfHunter::SwingBow(int32 From, int32 To, bool bTurns)
	{
		/** From each way of holding it: up, down, and on the way round, which goes over the top or the bottom. */
		struct FSwing
		{
			int16 From, Up, Down, Round;
		};
		static constexpr std::array<FSwing, 4> Swings{{
			{AimsHigh, 0x11, 0x12, 0x11}, {AimsAhead, 0x13, 0x15, 0x13}, {AimsLow, 0x16, 0x18, 0x18}, {AimsDown, 0x19, 0x1B, 0x1B}}};
		const auto Swing = std::ranges::find(Swings, From, &FSwing::From);
		if (Swing == Swings.end()) { return; }
		Play(bTurns ? Swing->Round : From < To ? Swing->Down : Swing->Up);
		if (bTurns && (From == AimsHigh || From == AimsDown)) { Face(-Side); }
	}

	bool FClassicElfHunter::ShootsArrows()
	{
		enum : uint8 { Takes, Holds, Swings, Looses, Ends };
		constexpr int32 MostDrawn = 300;
		bool bOver = false;
		if (Beat() == Takes)
		{
			if (BeatBegins())
			{
				Restart(TakesArrow);
				Drawn = 0;
			}
			else if (AnimationOver())
			{
				EnterBeat(Holds);
				Play(AimsLow);
				Aim = Side * -0.95993114f + QuarterTurn;
			}
		}
		if (Beat() == Holds)
		{
			const float Before = Side;
			const int32 Showed = Animation();
			HoldBow();
			const bool bTurns = Before * Side < 0.0f;
			const int32 Asked = Animation();
			Drawn = std::min(Drawn + 1, MostDrawn);
			if (Showed != Asked || bTurns)
			{
				// It is not held so at once: she swings it there first.
				EnterBeat(Swings);
				Face(Before);
				SwingBow(Showed, Asked, bTurns);
			}
			else if (!Presses(Strikes)) { EnterBeat(Looses); }
		}
		if (Beat() == Swings && AnimationOver())
		{
			switch (Animation())
			{
				case 0x11:
				case 0x13: Play(AimsHigh); break;
				case 0x12:
				case 0x16: Play(AimsAhead); break;
				case 0x15:
				case 0x19: Play(AimsLow); break;
				case 0x18:
				case 0x1B: Play(AimsDown); break;
				default: break;
			}
			EnterBeat(Holds);
			Again();
			Drawn = 0;
		}
		if (Beat() == Looses)
		{
			if (BeatBegins()) { LetGo(); }
			if (AnimationOver()) { EnterBeat(Ends); }
		}
		if (Beat() == Ends)
		{
			// Each way of letting go has its end right after it.
			if (BeatBegins()) { Play(Animation() + 1); }
			bOver = AnimationOver();
		}
		MoveBy(ElfFlies);
		return bOver;
	}

	void FClassicElfHunter::LetGo()
	{
		/** The arrow of each way of holding the bow: what lets it go, where it starts and which way. */
		struct FLoose
		{
			int16 Holds, Looses;
			FPoint Off;
			float Angle;
		};
		static constexpr std::array<FLoose, 4> Ways{{{AimsHigh, 0x1C, {21.0f, -176.0f}, -2.268928f}, {AimsAhead, 0x1E, {30.0f, -150.0f}, -1.5707964f},
			{AimsLow, 0x20, {25.0f, -128.0f}, -1.0471976f}, {AimsDown, 0x22, {0.0f, -120.0f}, -0.3490659f}}};
		constexpr float MostDrawn = 300.0f, Slowest = 15.0f, Faster = 10.0f, Fastest = 25.0f, Gravity = 0.2f;
		constexpr float Strays = 15.0f, EachStrays = 3.0f, Apart = 14.0f;
		const auto Way = std::ranges::find(Ways, Animation(), &FLoose::Holds);
		if (Way == Ways.end()) { return; }
		Play(Way->Looses);
		const bool bLobs = Presses(StrikesElse);
		const std::size_t Count = bLobs ? Pick({3, 2, 1}) + 1 : 1;
		const float Angle = Side * Way->Angle + QuarterTurn + (bLobs ? Between(-Strays, Strays) * Degree : 0.0f);
		float Fast = static_cast<float>(Drawn) / MostDrawn * Faster + Slowest;
		if (bLobs && Her() != nullptr)
		{
			const FPoint To{Her()->Place[0] - Place[0] - Side * Way->Off[0], Her()->Place[1] + AboveHer - Place[1] - Way->Off[1]};
			Fast = std::min(std::max(Slowest, LobSpeed(Angle, Gravity, To)), Fastest);
		}
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			const float Fan = 1 < Count ? (static_cast<float>(Index) - static_cast<float>(Count - 1) * 0.5f) * Apart * Degree : 0.0f;
			const float Goes = Between(-EachStrays, EachStrays) * Degree + Angle + Fan;
			World.Add(std::make_unique<FClassicElfArrow>(World, Flags, *this, Way->Off, FPoint{Cosf(Goes) * Fast, Sinf(Goes) * Fast}));
		}
	}

	bool FClassicElfHunter::Spring(bool bAway)
	{
		if (BeatBegins())
		{
			const FClassicFoeMotion& Motion = bAway ? ElfSpringsAway : ElfSpringsBack;
			if (Her() != nullptr) { Face(SideOf(HerX())); }
			Restart(Springs);
			Stop();
			Push(Motion.Gain, Motion.Most);
			Lift(Motion.Lifts, Motion.MostLift);
		}
		const bool bOver = AnimationOver();
		if (!bOver) { Press(FallsNow); }
		MoveBy(ElfSpringsBack);
		return bOver;
	}

	bool FClassicElfHunter::IsStaggered()
	{
		bool bOver = false;
		if (BeatBegins())
		{
			FaceStriker();
			ThrowByBlow(0.7f, 0.2f, true, true, {0.2f, 0.1f});
			Restart(Reels);
		}
		else { bOver = AnimationOver(); }
		MoveBy(ElfFlies);
		return bOver;
	}

	bool FClassicElfHunter::FallsToGround()
	{
		enum : uint8 { IsThrown, Catches, Lands, HasLanded };
		constexpr int32 ThrownFor = 0x1E, LiesFor = 0x3C;
		bool bOver = false;
		if (Beat() == IsThrown)
		{
			if (BeatBegins())
			{
				FaceStriker();
				ThrowByBlow(1.0f, 0.2f, false, true, {0.1f, 0.1f});
				Restart(IsDead() ? FallsDead : FallsOver);
			}
			Press(KeepsFlying);
			if (IsDead())
			{
				if (Landed()) { EnterBeat(Lands); }
			}
			else if (AnimationOver() || ThrownFor <= BeatSteps()) { EnterBeat(Catches); }
		}
		if (Beat() == Catches)
		{
			if (BeatBegins()) { Restart(Springs); }
			bOver = AnimationOver();
			if (!bOver) { Press(Aloft); }
		}
		if (Beat() == Lands)
		{
			if (BeatBegins()) { Restart(LandsDead); }
			if (AnimationOver()) { EnterBeat(HasLanded); }
		}
		if (Beat() == HasLanded)
		{
			if (BeatBegins()) { Restart(LiesDead); }
			if (LiesFor <= BeatSteps()) { Leave(Phozons()[0], Phozons()[1]); }
		}
		if (!bOver) { Press(FallsNow); }
		MoveBy(ElfFlies);
		return bOver;
	}

	bool FClassicElfWitch::Carry(uint8 Number)
	{
		switch (Number)
		{
			case BreathesAtHer: return PlansBreath();
			case BlessesAll: return PlansBlessing();
			case Breathes: return BreathesClouds();
			case Sings: return SingsToAll();
			default: return FClassicElfHunter::Carry(Number);
		}
	}

	void FClassicElfWitch::Choose()
	{
		static constexpr std::array<uint8, 4> Plans{Rests, FliesAbout, BreathesAtHer, BlessesAll};
		uint8 Plan = Plans[Pick({1, IsDue(0) ? 5 : 0, IsDue(1) ? 5 : 0, IsDue(2) ? 8 : 0})];
		if (IsTooNear()) { Plan = IsSeen() ? SpringsAway : SpringsBack; }
		if (Plan == BlessesAll) { WaitAgain(2, WitchWaits, 0.5f, 1.0f); }
		else if (Plan == BreathesAtHer) { WaitAgain(1, WitchWaits, 0.3f, 1.0f); }
		else if (Plan == FliesAbout) { WaitAgain(0, WitchWaits); }
		SetState(Plan);
	}

	bool FClassicElfWitch::IsBeforeHer() const
	{
		const float Hers = SideOf(HerX());
		if (0.0f < Side * Her()->Side && 0.0f < Hers * Side) { return true; }
		return std::ranges::any_of(World.Listed(), [&](const auto& Actor)
		{
			const FClassicCharacter* Other = Actor->AsCharacter();
			if (Other == nullptr || Other == this || !Other->IsFoes()) { return false; }
			const float Its = SideOf(Other->Place[0]);
			return 0.0f < Its * Hers && 0.0f < Its * Other->SideOf(HerX());
		});
	}

	float FClassicElfWitch::AimAtHer() const
	{
		constexpr float Lowest = 1.3962634f;
		const FPoint At = Her()->Middle();
		return std::clamp(Atan2f(At[1] - (Mouth[1] + Place[1]), Side * (At[0] - (Side * Mouth[0] + Place[0]))), 0.0f, Lowest);
	}

	bool FClassicElfWitch::PlansBreath()
	{
		enum : uint8 { TurnsFirst, Looks, Straight, AfterStraight, Sweeps, RestsThen };
		enum : uint8 { IsReady = 1, Opens, Blows };
		static constexpr uint8 Moves[]{Turns, Rests, Breathes, Rests, Breathes, Stands};
		constexpr float SweepsFrom = 0.2617994f, Sweep = -30.0f;
		constexpr int32 Long = 50, Short = 25;
		if (Her() == nullptr) { return true; }
		TurnsToHer(TurnsFirst);
		if (Part() == Looks) { Enter(IsBeforeHer() ? Straight : Sweeps); }
		if (Part() == Straight)
		{
			if (Begins()) { Until = std::array{0, Short, Long}[Pick({4, 1, 3})]; }
			if (Beat() == IsReady) { Hold(Strikes); }
			else if (Beat() == Opens) { Aim = AimAtHer(); }
			else if (Beat() == Blows && Until < BeatSteps()) { Hold(0); }
		}
		else if (Part() == AfterStraight) { Enter(RestsThen); }
		if (Part() == Sweeps)
		{
			if (Begins()) { Until = Long; }
			if (Beat() == IsReady) { Hold(Strikes); }
			else if (Beat() == Opens) { Aim = AimAtHer() + SweepsFrom; }
			else if (Beat() == Blows)
			{
				Aim = AimAtHer() + SweepsFrom + static_cast<float>(BeatSteps()) * Sweep / static_cast<float>(Until) * Degree;
				if (Until < BeatSteps()) { Hold(0); }
			}
		}
		return (Part() == RestsThen && HasRested()) || Row(Moves);
	}

	bool FClassicElfWitch::PlansBlessing()
	{
		static constexpr uint8 Moves[]{Turns, Sings, Stands};
		TurnsToHer(0);
		if (Part() == 1 && Begins()) { Hold(Strikes); }
		return (Part() == 2 && HasRested()) || Row(Moves);
	}

	bool FClassicElfWitch::BreathesClouds()
	{
		enum : uint8 { Draws, IsReady, Opens, Blows, IsSpent, Closes };
		constexpr int32 TakesBreath = 0x51, Blowing = 0x52, Closing = 0x53;
		constexpr int32 Every = 25, AtMost = 50, SpentFor = 20;
		constexpr float Fast = 8.0f;
		bool bOver = false;
		if (Beat() == Draws)
		{
			if (BeatBegins()) { Restart(TakesBreath); }
			else if (AnimationOver()) { EnterBeat(IsReady); }
		}
		if (Beat() == IsReady && Presses(Strikes)) { EnterBeat(Opens); }
		if (Beat() == Opens)
		{
			if (BeatBegins()) { Play(Blowing); }
			else if (KeyBegins(2, 2)) { EnterBeat(Blows); }
		}
		if (Beat() == Blows)
		{
			if (BeatSteps() % Every == 0)
			{
				const FPoint Goes{Cosf(Aim * Side) * Fast * Side, Sinf(Aim) * Fast};
				World.Add(std::make_unique<FClassicElfCloud>(World, Flags, *this, Mouth, Goes));
			}
			if (!Presses(Strikes) || AtMost <= BeatSteps()) { EnterBeat(IsSpent); }
		}
		if (Beat() == IsSpent && SpentFor <= BeatSteps()) { EnterBeat(Closes); }
		if (Beat() == Closes)
		{
			if (BeatBegins()) { Play(Closing); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(ElfFlies);
		return bOver;
	}

	bool FClassicElfWitch::SingsToAll()
	{
		enum : uint8 { Draws, IsSinging, IsSpent, Closes };
		constexpr int32 TakesBreath = 0x54, Closing = 0x55, Every = 10, AtMost = 90, SpentFor = 6;
		bool bOver = false;
		if (Beat() == Draws)
		{
			if (BeatBegins()) { Restart(TakesBreath); }
			else if (KeyBegins(4, 1)) { EnterBeat(IsSinging); }
		}
		if (Beat() == IsSinging)
		{
			const bool bNeeded = BeatSteps() % Every != 0 || BlessesOne();
			if (!bNeeded || AtMost <= BeatSteps() || !Presses(Strikes)) { EnterBeat(IsSpent); }
		}
		if (Beat() == IsSpent && SpentFor <= BeatSteps()) { EnterBeat(Closes); }
		if (Beat() == Closes)
		{
			if (BeatBegins()) { Play(Closing); }
			bOver = AnimationOver();
		}
		MoveBy(ElfFlies);
		return bOver;
	}

	bool FClassicElfWitch::BlessesOne()
	{
		constexpr FPoint Hand{45.0f, -175.0f};
		FClassicCharacter* Worst = nullptr;
		float Least = 1.0f;
		for (const auto& Actor : World.Listed())
		{
			FClassicCharacter* Other = Actor->AsCharacter();
			if (Other == nullptr || !Other->IsFoes() || Other->IsDead() || !AboutHer.Holds(Place, Side, Other->Place)) { continue; }
			const float Left = static_cast<float>(Other->Life()) / static_cast<float>(Other->MostLife());
			if (Least <= Left) { continue; }
			Worst = Other;
			Least = Left;
		}
		if (Worst == nullptr) { return false; }
		World.Add(std::make_unique<FClassicElfBlessing>(World, Flags, *this, Hand, *Worst));
		return true;
	}

	void FClassicElfBlessing::ChooseCurve(const FPoint& Way)
	{
		constexpr float OfSteps = 100.0f, Least = 2.0f, Most = 5.0f;
		const float Off = Length(Way), Beside = Atan2f(-Way[0], Way[1]);
		const float Takes = Off / OfSteps;
		const auto Goes = [&](float LeastTurn, float MostTurn, auto&& HowFast) -> FPoint
		{
			const float Angle = Between(LeastTurn, MostTurn) + Beside, Fast = HowFast();
			return {Cosf(Angle) * Fast, Sinf(Angle) * Fast};
		};
		if (Most < Takes || Takes < Least)
		{
			// From too near or too far it swings about in a wide one.
			const bool bOther = (Draw() & 1) == 0;
			const auto Turned = [&](float LeastTurn, float MostTurn)
			{
				const float By = Between(LeastTurn, MostTurn);
				return bOther ? Beside + Pi - By : By + Beside;
			};
			Middles[0] = {0.0f, 150.0f, Turned(-0.5235988f, -1.0471976f)};
			Middles[1] = {0.0f, 100.0f, Turned(0.0f, WholeTurn)};
			const auto Wide = [] { return 500.0f; };
			Bends[1].Goes = Goes(0.7853982f, 2.3561945f, Wide);
			Bends[2].Goes = Goes(-0.7853982f, -2.3561945f, Wide);
			Bends[0].Steps = 30;
			Bends[1].Steps = Bends[2].Steps = 25;
			return EnterBeat(GoesFar);
		}
		Middles[0].Along = Between(0.25f, 0.45f);
		Middles[1].Along = Between(0.5f, 0.75f);
		for (FBeside& Each : Middles) { Each.Off = Between(0.2f, 0.25f); }
		const float FirstSide = (Draw() & 1) != 0 ? 1.0f : -1.0f;
		Middles[0].Turned = Between(0.5235988f, 2.6179938f) * FirstSide;
		Middles[1].Turned = Between(0.5235988f, 2.6179938f) * -FirstSide;
		const auto Narrow = [this] { return Between(250.0f, 350.0f); };
		Bends[1].Goes = Goes(1.3962634f, 1.7453293f, Narrow);
		Bends[2].Goes = Goes(1.3962634f, 1.7453293f, Narrow);
		Bends[0].Steps = Bends[1].Steps = static_cast<int32>(Takes + 12.0f);
		Bends[2].Steps = static_cast<int32>(Takes + 15.0f);
		EnterBeat(GoesNear);
	}

	bool FClassicElfBlessing::Carry(uint8)
	{
		constexpr float Mends = 0.6f, MostBeside = 150.0f;
		constexpr int32 Shining = 0x25;
		Stance.bPassesThrough = bGroundless = true;
		if (std::ranges::none_of(World.Listed(), [this](const auto& Actor) { return Actor == For; }))
		{
			bGone = true;
			return false;
		}
		const auto WayFrom = [this] { const FPoint At = For->Middle(); return FPoint{At[0] - From[0], At[1] - From[1]}; };
		if (Beat() == Starts)
		{
			Restart(Shining);
			From = Place;
			ChooseCurve(WayFrom());
		}
		From[0] = World.Around(From[0]);
		const FPoint Way = WayFrom();
		const float Off = Length(Way);
		for (std::size_t Index = 0; Index < Middles.size(); ++Index)
		{
			const FBeside& Is = Middles[Index];
			FPoint& At = Bends[Index + 1].At;
			if (Beat() == GoesFar)
			{
				At = {Cosf(Is.Turned) * Is.Off + Way[0], Sinf(Is.Turned) * Is.Off + Way[1]};
				continue;
			}
			At = {};
			if (Off < NoLength) { continue; }
			const FPoint Straight{Way[0] * (1.0f / Off), Way[1] * (1.0f / Off)};
			const FSineCosine Angle = SineCosine(Is.Turned);
			const FPoint Turned{Straight[1] * -Angle.Sine + Straight[0] * Angle.Cosine, Straight[1] * Angle.Cosine + Straight[0] * Angle.Sine};
			const float Whole = Length(Turned), Share = NoLength <= Whole ? MinimumOf(MostBeside, Off * Is.Off) / Whole : 0.0f;
			const float Along = Off * Is.Along / Off;
			At = {Turned[0] * Share + Along * Way[0], Turned[1] * Share + Along * Way[1]};
		}
		Bends.back().At = Way;
		if (BeatSteps() < Bends[0].Steps + Bends[1].Steps + Bends[2].Steps)
		{
			const FPoint Goes = PlaceOnCurve(Bends, BeatSteps() + 1);
			Place = {From[0] + Goes[0], From[1] + Goes[1]};
			return false;
		}
		if (!For->IsDead()) { For->Mend(TruncateToInt32(static_cast<float>(For->MostLife()) * Mends)); }
		bGone = true;
		return false;
	}

	std::unique_ptr<FClassicFoe> MakeClassicElfHunter(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicElfHunter>(World, Flags);
	}

	std::unique_ptr<FClassicFoe> MakeClassicElfWitch(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicElfWitch>(World, Flags);
	}

	std::unique_ptr<FClassicFoe> MakeClassicCloud(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicElfCloud>(World, Flags); }
}

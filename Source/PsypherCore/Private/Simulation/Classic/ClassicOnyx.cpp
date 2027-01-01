#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <span>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr FClassicArtFiles ArtOfThings{"ONYX.MBP", "ONYX.FTP"}, ArtOfPuffs{"ONYX.MBS", "ONYX.FTX"};

		enum EBlow : std::size_t { OfLanding, OfHand, OfHandUp, OfSplash, OfHighSplash, OfBall, OfWall, OfWallFarther, OfDash, OfDashLeap, OfHotDash, OfShot, OfFist,
			OfFlungFist = 14, OfFlame };
	}

	class FClassicOnyxThing;

	/** What Onyx and the things he lets go have in common. */
	class FClassicOnyxKin : public FClassicFoe
	{
	protected:
		using FClassicFoe::FClassicFoe;

		static constexpr uint8 OverAll = 7;

		void Quakes() const { ShakeView({0.0f, 8.0f, 8.0f, 0.9f, 0x3C}); }
		/** A puff beside it that stays where it is let go, on a layer over the ground's. */
		FClassicEffect& LetsPuff(int32 Animation, const FPoint& Off, uint8 Above = OverAll) const
		{
			FClassicEffect& Its = World.Effects.emplace_back();
			Its.Of = this;
			Its.Picture.Use(World.FindArt(ArtOfPuffs));
			Its.Picture.Set(Animation);
			Its.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + Above);
			Its.Place = {Side * Off[0] + Place[0], Off[1] + Place[1]};
			Its.bMirrored = Side < 0.0f;
			return Its;
		}
		/** One of the things, beside it and looking the same way. */
		FClassicOnyxThing& LetsGo(uint8 Which, const FPoint& Off = {});
		/** A flame beside it, unless there is one too near to a place. */
		void LetsBurn(float X, const FPoint& Off = {});
	};

	class FClassicOnyx;

	/**
	 * What Onyx lets go: a ball that leaves a flame where it falls, or one that raises a wall of fire; that wall, which goes on along the ground
	 * and hardens to stone about whoever is in it; his two fists, one fast and one slow, which go after her until they are struck back at him;
	 * the flames; and the sparks he strikes out of the ground.
	 */
	class FClassicOnyxThing final : public FClassicOnyxKin
	{
	public:
		enum EIs : uint8 { WallingBall, Ball, Wall, FastFist, SlowFist, Flame, OtherFlame, Spark };

		FClassicOnyxThing(FClassicWorld& InWorld, const FClassicFlags& InFlags, uint8 InIs);
		~FClassicOnyxThing() override;

		bool IsFlame() const { return Is == Flame || Is == OtherFlame; }
		/** A wall that others need not be raised beside. */
		bool IsStandingWall() const { return Is == Wall && Beat() < IsTold; }
		void PutBeside(const FClassicActor& Whom, const FPoint& Off)
		{
			Side = Whom.Side;
			Place = {World.Around(Whom.Side * Off[0] + Whom.Place[0]), Off[1] + Whom.Place[1]};
		}
		/** A fist is somebody's, who waits until it is gone. */
		void BelongsTo(FClassicOnyx& Whose);
		using FClassicActor::Lift;
		using FClassicActor::Push;
		void FliesOff(float Angle);
		void LooksToHer()
		{
			if (Her() != nullptr) { Face(SideOf(HerX())); }
		}

		std::span<FClassicPicture* const> Under() override { return Pictures; }

	private:
		/** The parts of a ball, of a wall and of a fist; a flame and a spark have but the first, and that they go out. */
		enum EOfBall : uint8 { Falls, Lies, Hides, Grows, MakesWall, WaitsForWall, Bursts, IsSpent };
		enum EOfWall : uint8 { Rises, Stands, IsTold, GoesOut, Hardens, IsStone, Crumbles, IsNoMore };
		enum EOfFist : uint8 { Comes, Flies, TurnsBack, IsFlung = 5, Slows, RisesOff, HasLeft };
		enum EOfFlame : uint8 { Burns, DiesDown };
		enum EShows : int16
		{
			FlameBurns = 0x1B, FlameDies, OtherBurns, OtherDies, BallFalls, BallLies, BallGrows, WallRises, WallGoesOut, WallHardens, StoneCrumbles,
			FistRight, FistLeft, FirstJet, SecondJet, JetLast, Smoke, TurnsToLeft, TurnsToRight, JetTurningLast = 0x30, FistFlash, SparkFlies = 0x34, BallBursts,
		};
		/** How a slow fist goes up and down. */
		enum EHeight : int32 { Low, StillLow, High, StillHigh, HowManyHeights, AsHighAsShe };
		static constexpr int32 FistLasts = 900, FistThirds = 300;
		static constexpr FPoint AtJet{0.0f, 5.0f};

		static const FClassicFoeKind& KindOf(uint8 What)
		{
			static constexpr FClassicFoeKind OfOthers{ClassicFoeKinds::OnyxThing, {100, 100, 10, 60, 13, 0}, ArtOfThings, {}};
			return What == Wall ? Onyxes[2] : What == FastFist || What == SlowFist ? Onyxes[1] : OfOthers;
		}
		bool IsFist() const { return Is == FastFist || Is == SlowFist; }
		bool IsBall() const { return Is == WallingBall || Is == Ball; }
		const FClassicFoeMotion& Motion() const { return Is == FastFist ? OnyxFastFist : OnyxSlowFist; }
		int32 FistFlies() const { return (Side <= 0.0f) == (Is == FastFist) ? FistLeft : FistRight; }

		void Reflect() override;
		bool Carry(uint8) override;
		void Choose() override {}
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter&) override;
		std::optional<int32> LosesBy(const FClassicSkill& With) const override;
		void ShowUnder(bool bHeld) override;

		bool BeBall();
		bool BeWall();
		/** She has come into it, and is there yet. */
		bool HasHerInside();
		/** It is one of a row of walls no longer. */
		void LeavesRow();
		void BeFist();
		void Smokes();
		void BeFlame();
		void BeSpark();

		uint8 Is;
		/** Of a ball and a flame, how long it waits; of a fist, how long it flies yet; of a wall, how long there has been its row. */
		int32 Lasts = 0;
		/** Of a wall, those it stands between. */
		FClassicOnyxThing* Before = nullptr;
		FClassicOnyxThing* After = nullptr;
		bool bSheIsIn = false, bToldToGo = false;
		/** Of a fist, how long it does no harm, how high it flies, and whose it is, who may be gone. */
		int32 HarmlessFor = 0;
		int32 Height = Low;
		FClassicOnyx* Of = nullptr;
		std::weak_ptr<const void> His;
		/** What burns behind a fist, one after the other as it burns down. */
		std::array<FClassicPicture, 2> Jets;
		std::array<FClassicPicture*, 2> JetsShown{&Jets[0], &Jets[1]};
		std::span<FClassicPicture* const> Pictures;
	};

	/**
	 * Onyx, the king of the fire: he wards her off and splashes fire about him when she is near, else he throws it, dashes at her or springs, and
	 * now and then walls her in and sends his fists after her.
	 */
	class FClassicOnyx final : public FClassicOnyxKin
	{
	public:
		FClassicOnyx(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicOnyxKin(InWorld, InFlags, Onyxes[0])
		{
			constexpr uint8 UsualLayer = 3;
			ShadeIcon({1.0f, 0.0f, 0.0f, 1.0f});
			SetLayer(UsualLayer);
			Press(FallsDown | SlowsDown | SlowsAloft);
		}

		/** A fist of his is gone. */
		void Loses(const FClassicOnyxThing& Fist)
		{
			for (const FClassicOnyxThing*& Each : Fists) { if (Each == &Fist) { Each = nullptr; } }
		}

	private:
		using FThing = FClassicOnyxThing;
		enum EDoes : uint8 { StrikesHer, WardsHerOff, ThrowsFire, DashesAtHer, SpringsAtHer, LetsAllGo,
			StandsStill, TurnsRound, Springs, StrikesOut, SplashesFire, ThrowsBalls, Dashes, SendsFists, IsThrown };
		enum EShows : int16
		{
			Standing, Turning, StrikingUp, Striking, SpringBegins, SpringRises, SpringFalls, SpringLands, DashBegins, Dashing, DashEnds, DashIsOver, DashTurns,
			DashLeapBegins, DashLeaps, GathersFire, Splashing, SplashingHigh, ThrowBegins, Throwing, ThrowEnds, FistsBegin, FistsLeave, FistsEnd,
			Flung = 0x19, GetsUp, Footprint = 0x32, IsFrozen,
		};
		/** The button that makes more of what he does: a wall of a ball, a high splash, a leap out of his dash. */
		static constexpr uint32 DoesMore = StrikesElse;

		void Reflect() override
		{
			Stance.bPassesThrough = true;
			if (FClassicCharacter* const She = Her(); She != nullptr)
			{
				if (FClassicPlayer* const Played = She->AsPlayer(); Played != nullptr) { Played->bMayNotSwing = false; }
			}
		}
		bool Carry(uint8 Number) override;
		void Choose() override;
		int32 RestsFor() override;
		void Struck(FClassicCharacter* By) override
		{
			Hurt(By, NoState, IsThrown);
			if (By != nullptr && By->AsPlayer() != nullptr) { ++Blows; }
		}
		void ShowsFrozen() override { Play(IsFrozen); }

		/** What each of his plans presses for its moves. */
		void StrikesNear();
		void WardsOff();
		void ThrowsAll();
		void DashesOn();
		void LetsGoOfAll();
		/** So many balls, each a while after the one before. */
		void ThrowsOneByOne();
		int32 WaitsForNext() { return TruncateToInt32(Between(20.0f, 40.0f)); }
		int32 DashWaits() { return TruncateToInt32(Between(60.0f, 120.0f)); }
		/** He has stood for longer than he was to. */
		bool HasStoodLong()
		{
			if (Begins()) { Until = RestsFor(); }
			return Until < Steps();
		}

		bool Spring();
		bool StrikeOut();
		bool Splash();
		bool ThrowBalls();
		bool Dash();
		void LeavesFootprint();
		bool SendFists();
		bool BeThrown();

		/** Which of the five he does from afar comes next. */
		std::size_t NextFromAfar = 0;
		/** How many balls he has yet, and the one of them that raises a wall. */
		uint8 Balls = 0, WallAt = 0;
		/** Her blows on him since he warded her off; how long he waits for the next ball; and for how long he has dashed. */
		int32 Blows = 0, NextBall = 0, HasDashed = 0;
		std::array<const FClassicOnyxThing*, 2> Fists{};
	};

	FClassicOnyxThing& FClassicOnyxKin::LetsGo(uint8 Which, const FPoint& Off)
	{
		auto& Made = static_cast<FClassicOnyxThing&>(World.Add(std::make_unique<FClassicOnyxThing>(World, Flags, Which)));
		Made.PutBeside(*this, Off);
		return Made;
	}

	void FClassicOnyxKin::LetsBurn(float X, const FPoint& Off)
	{
		constexpr float LeastApart = 200.0f, MostApart = 400.0f;
		std::optional<float> Nearest;
		for (FClassicActor* const Each : World.Listed())
		{
			const FClassicCharacter* const Body = Each->AsCharacter();
			const FClassicFoe* const Foe = Body != nullptr ? Body->AsFoe() : nullptr;
			if (Foe == nullptr || Foe->Kind() != ClassicFoeKinds::OnyxThing || !static_cast<const FClassicOnyxThing*>(Foe)->IsFlame()) { continue; }
			const float Away = std::fabs(X - Foe->Place[0]);
			if (!Nearest || Away < *Nearest) { Nearest = Away; }
		}
		if (Nearest && *Nearest <= Between(LeastApart, MostApart)) { return; }
		LetsGo(static_cast<uint8>(FClassicOnyxThing::Flame + Draw() % 2), Off);
	}

	FClassicOnyxThing::FClassicOnyxThing(FClassicWorld& InWorld, const FClassicFlags& InFlags, uint8 InIs)
		: FClassicOnyxKin(InWorld, InFlags, KindOf(InIs)), Is(InIs)
	{
		constexpr uint8 LayerOfThem = 4;
		constexpr float Dim = 64.0f / 255.0f;
		SetState(Is);
		SetAnimation(FlameBurns);
		SetLayer(LayerOfThem);
		ShadeIcon({Is == WallingBall ? Dim : 1.0f, 0.0f, 0.0f, 1.0f});
		if (IsFist()) { Press(SlowsDown | SlowsAloft); }
		if (IsBall()) { Press(FallsDown); }
		bNoShadow = bLeavesArea = bHidesLife = bGoesOnDead = true;
		if (Is == FastFist) { Height = AsHighAsShe; }
		if (Is == SlowFist) { Height = Draw() % HowManyHeights; }
	}

	FClassicOnyxThing::~FClassicOnyxThing()
	{
		LeavesRow();
		if (Of != nullptr && !His.expired()) { Of->Loses(*this); }
	}

	void FClassicOnyxThing::BelongsTo(FClassicOnyx& Whose)
	{
		Of = &Whose;
		His = Whose.Presence();
	}

	void FClassicOnyxThing::FliesOff(float Angle)
	{
		Speed = {Cosf(Angle) * OnyxBallFalls.Most * Side, Sinf(Angle) * OnyxBallFalls.Most};
	}

	void FClassicOnyxThing::Reflect()
	{
		if (IsBall()) { StrikeWith(OnyxBlows[OfBall]); }
		if (IsFist()) { StrikeWith(OnyxBlows[OfFist]); }
		if (Is == Wall) { StrikeWith(OnyxBlows[OfWall]); }
		if (IsFlame()) { StrikeWith(OnyxBlows[OfFlame]); }
		if (Is == Wall || IsFlame()) { Stance.bUnmarked = bGrips = true; }
		if (IsFlame()) { Stance.bNeverHalts = true; }
		if (Is == Spark) { Stance.bUnmarked = Stance.bNeverHalts = true; }
		Stance.bPassesThrough = true;
	}

	bool FClassicOnyxThing::Carry(uint8)
	{
		switch (Is)
		{
			case WallingBall:
			case Ball: return BeBall();
			case Wall: return BeWall();
			case FastFist:
			case SlowFist: BeFist(); break;
			case Flame:
			case OtherFlame: BeFlame(); break;
			case Spark: BeSpark(); break;
			default: break;
		}
		return false;
	}

	std::optional<int32> FClassicOnyxThing::LosesBy(const FClassicSkill& With) const
	{
		constexpr std::array<int32, 3> LostByWay{100, 150, 999};
		const std::size_t Ways = With.Ways & (FClassicSkill::Throws | FClassicSkill::Dizzies);
		return Is == Wall && Ways != 0 ? std::optional(LostByWay[Ways - 1]) : std::nullopt;
	}

	void FClassicOnyxThing::Struck(FClassicCharacter* By)
	{
		constexpr float WallBreaksAt = 0.75f, FistSlowed = 0.3f;
		constexpr int32 HarmlessAfter = 180;
		if (IsBall()) { return EnterBeat(Bursts); }
		if (IsFlame())
		{
			if (Beat() == Burns) { EnterBeat(DiesDown); }
			return;
		}
		if (Is == Spark) { return LeaveAtOnce(0, 0); }
		LoseLife(By, NoState);
		if (Is == Wall)
		{
			const uint8 Ends = Beat() < IsTold ? GoesOut : Crumbles;
			if (!IsDead())
			{
				if (ShareOfLife() <= WallBreaksAt && Beat() == Stands) { EnterBeat(IsTold); }
			}
			else if (Beat() != Ends) { EnterBeat(Ends); }
			return;
		}
		SetTint({1.0f, 0.0f, 0.0f, 1.0f}, 0);
		if (IsDead())
		{
			if (By != nullptr) { Face(By->Side); }
			Speed[0] = Side * Motion().Most;
			SetDown(0.0f);
			return EnterBeat(IsFlung);
		}
		for (float& Each : Speed) { Each *= FistSlowed; }
		HarmlessFor = HarmlessAfter;
	}

	void FClassicOnyxThing::HasMet(FClassicCharacter&)
	{
		constexpr int32 HarmlessAfter = 180;
		if (IsBall()) { EnterBeat(Bursts); }
		else if (IsFlame() && Beat() == Burns) { EnterBeat(DiesDown); }
		else if (IsFist())
		{
			if (Beat() == IsFlung) { EnterBeat(Slows); }
			HarmlessFor = HarmlessAfter;
			Quakes();
		}
	}

	bool FClassicOnyxThing::BeBall()
	{
		constexpr float HidesLeast = 30.0f, HidesMost = 120.0f;
		constexpr uint16 GrowsFor = 12;
		if (Beat() == Falls)
		{
			if (BeatBegins()) { Restart(BallFalls); }
			if (Presses(IsDown)) { EnterBeat(Lies); }
			MoveBy(OnyxBallFalls);
			TurnToFlight();
		}
		if (Beat() == Lies)
		{
			if (BeatBegins())
			{
				Restart(BallLies);
				Rest();
				if (Is == Ball) { LetsBurn(Place[0]); }
			}
			else if (AnimationOver()) { EnterBeat(Is == WallingBall ? Hides : IsSpent); }
		}
		if (Beat() == Hides)
		{
			if (BeatBegins()) { Lasts = TruncateToInt32(Between(HidesLeast, HidesMost)); }
			bHidden = BeatSteps() < Lasts;
			if (!bHidden) { EnterBeat(Grows); }
		}
		if (Beat() == Grows)
		{
			if (BeatBegins()) { Restart(BallGrows); }
			if (GrowsFor <= BeatSteps()) { EnterBeat(MakesWall); }
		}
		if (Beat() == MakesWall)
		{
			const bool bOneStands = std::ranges::any_of(World.Listed(), [](FClassicActor* const Each)
			{
				const FClassicCharacter* const Body = Each->AsCharacter();
				const FClassicFoe* const Foe = Body != nullptr ? Body->AsFoe() : nullptr;
				return Foe != nullptr && Foe->Kind() == ClassicFoeKinds::OnyxThing && static_cast<const FClassicOnyxThing*>(Foe)->IsStandingWall();
			});
			if (!bOneStands) { LetsGo(Wall).LooksToHer(); }
			EnterBeat(WaitsForWall);
		}
		if (Beat() == WaitsForWall && AnimationOver()) { EnterBeat(IsSpent); }
		if (Beat() == Bursts)
		{
			if (BeatBegins())
			{
				Restart(BallBursts);
				Rest();
			}
			else if (AnimationOver()) { EnterBeat(IsSpent); }
		}
		if (Beat() != IsSpent) { return false; }
		LeaveAtOnce(0, 0);
		return true;
	}

	bool FClassicOnyxThing::HasHerInside()
	{
		constexpr float From = 50.0f, To = 495.0f, OverGround = 10.0f;
		constexpr FZone Whole{10.0f, -100.0f, 540.0f, 50.0f}, Upper{60.0f, -280.0f, 490.0f, -50.0f};
		const FClassicCharacter* const She = Her();
		if (She == nullptr) { return false; }
		const float Ahead = (She->Place[0] - Place[0]) * Side;
		if (!bSheIsIn && From < Ahead && Ahead < To && She->Ground - OverGround < She->Place[1]) { bSheIsIn = true; }
		if (bSheIsIn && !HasHerIn(Whole) && !HasHerIn(Upper)) { bSheIsIn = false; }
		return bSheIsIn;
	}

	void FClassicOnyxThing::LeavesRow()
	{
		if (Before != nullptr && Before->After == this) { Before->After = nullptr; }
		if (After != nullptr && After->Before == this) { After->Before = nullptr; }
		Before = After = nullptr;
	}

	bool FClassicOnyxThing::BeWall()
	{
		constexpr float FartherFrom = 272.5f, Length = 545.0f, FarOff = 1000.0f;
		constexpr uint16 StandsFor = 600, StoneFor = 1200;
		constexpr int32 GoesOnFor = 300, GoesOnAt = 3;
		FClassicCharacter* const She = Her();
		const float Ahead = She != nullptr ? (She->Place[0] - Place[0]) * Side : 0.0f;
		const bool bInside = HasHerInside();
		StrikeWith(OnyxBlows[FartherFrom <= Ahead && Ahead < Length ? OfWallFarther : OfWall]);
		if (!bInside) { Stance.bLaysNoFloors = Beat() < IsTold; }
		else if (FClassicPlayer* const Played = She->AsPlayer(); Played != nullptr) { Played->bMayNotSwing = true; }
		if (Beat() == Rises)
		{
			Stance.bKeepsLast = true;
			if (BeatBegins())
			{
				Restart(WallRises);
				Quakes();
				bToldToGo = false;
			}
			else if (AnimationOver()) { EnterBeat(Stands); }
		}
		if (Beat() == Stands)
		{
			bool bBeside = false;
			if (!bInside)
			{
				// Each of them looks for her anew.
				if (After != nullptr) { bBeside = After->HasHerInside(); }
				if (Before != nullptr) { bBeside = Before->HasHerInside() || bBeside; }
			}
			const bool bUnseen = IsOutOfSight() && !IsWithin(FarOff, FarOff);
			if (bUnseen && (!bBeside || bToldToGo)) { EnterBeat(IsNoMore); }
			else if (bToldToGo || (!bBeside && StandsFor <= BeatSteps())) { EnterBeat(IsTold); }
		}
		if (Beat() == IsTold)
		{
			EnterBeat(bInside ? Hardens : GoesOut);
			if (bInside)
			{
				for (FClassicOnyxThing* Each = Before; Each != nullptr; Each = Each->Before) { Each->bToldToGo = true; }
				for (FClassicOnyxThing* Each = After; Each != nullptr; Each = Each->After) { Each->bToldToGo = true; }
			}
			LeavesRow();
		}
		if (Beat() == GoesOut)
		{
			Stance.bUnhurt = true;
			if (BeatBegins()) { Restart(WallGoesOut); }
			else if (AnimationOver()) { EnterBeat(IsNoMore); }
		}
		else if (Beat() == Hardens)
		{
			Stance.bKeepsLast = true;
			if (BeatBegins()) { Restart(WallHardens); }
			else if (AnimationOver()) { EnterBeat(IsStone); }
		}
		if (Beat() == IsStone && StoneFor <= BeatSteps()) { EnterBeat(Crumbles); }
		if (Beat() == Crumbles)
		{
			Stance.bUnhurt = true;
			if (BeatBegins()) { Play(StoneCrumbles); }
			else if (AnimationOver()) { EnterBeat(IsNoMore); }
		}
		const bool bOver = Beat() == IsNoMore;
		if (bOver) { LeavesRow(); }
		if (0.0f < Ahead && Lasts <= GoesOnFor && Animation() == WallRises && KeyBegins(GoesOnAt, 2))
		{
			After = &LetsGo(Wall, {Length, 0.0f});
			After->Lasts = Lasts;
			After->Before = this;
		}
		++Lasts;
		if (bOver) { LeaveAtOnce(0, 0); }
		return bOver;
	}

	void FClassicOnyxThing::Smokes()
	{
		constexpr int32 Every = 10, SmokesFor = 180;
		constexpr float TurnedBy = 0.17453292f;
		if (BeatSteps() % Every != 0 || IsOutOfSight()) { return; }
		const int32 Gone = (Lasts - 1) % FistThirds;
		if (SmokesFor <= Gone || Pick({SmokesFor - 1 - Gone, SmokesFor - 1}) != 0) { return; }
		FClassicEffect& Its = LetsPuff(Smoke, AtJet);
		Its.Turn = Between(-TurnedBy, TurnedBy) + Tilt;
	}

	void FClassicOnyxThing::BeFist()
	{
		constexpr uint16 FlungHarmlessFor = 21, TurnsFrom = 120, TurnsEvery = 30;
		constexpr float Slowest = 15.0f, LowAt = 100.0f, HighAt = 250.0f, SeesHer = 1000.0f, LeavesAt = 1000.0f;
		constexpr FPoint AtFlash{-100.0f, 5.0f};
		if (Beat() == IsFlung)
		{
			if (BeatBegins())
			{
				SetMeets(FoesBody, 0);
				ShadeIcon({1.0f, 1.0f, 1.0f, 1.0f});
			}
			if (AnimationOver()) { Restart(FistFlies()); }
			if (BeatSteps() < FlungHarmlessFor) { Stance.bHarmless = true; }
			// It has a blow for him and his, but no life left to strike with.
			Stance.bStrikesDead = World.Mends.bFistsStrikeBack;
		}
		else if (Beat() == Comes)
		{
			LetsPuff(FistFlash, AtFlash);
			Quakes();
			for (FClassicPicture& Each : Jets) { Each.Use(World.FindArt(ArtOfThings)); }
			Jets[0].Set(FirstJet);
			Jets[1].Set(SecondJet);
			Pictures = JetsShown;
			Restart(FistFlies());
			Lasts = FistLasts;
			Speed[0] = Side * Motion().Most;
			EnterBeat(Flies);
		}
		if (Beat() == Flies || Beat() == IsFlung)
		{
			Smokes();
			const bool bMayTurn = Beat() == Flies && Is == SlowFist && TurnsFrom <= BeatSteps() && Slowest < std::fabs(Speed[0]) && BeatSteps() % TurnsEvery == 0;
			if (bMayTurn && Her() != nullptr && SideOf(HerX()) * Side < 0.0f) { EnterBeat(TurnsBack); }
			else
			{
				if (Beat() == IsFlung) { StrikeWith(OnyxBlows[OfFlungFist]); }
				else if (!IsDead())
				{
					const float HowHigh = Ground - Place[1];
					if (Height < High)
					{
						if (LowAt < HowHigh) { Press(GoesDown); }
					}
					else if (Height < HowManyHeights)
					{
						if (HowHigh < HighAt) { Press(GoesUp); }
					}
					else if (Height == AsHighAsShe && OffHer() < SeesHer)
					{
						const float Down = Her()->Middle()[1] - Place[1];
						if (Down != 0.0f) { Press(0.0f <= Down ? GoesDown : GoesUp); }
					}
				}
				Press(WayAhead());
				GoBy(Motion());
				RiseBy(Motion());
			}
		}
		if (Beat() == TurnsBack)
		{
			if (BeatBegins())
			{
				const int16 Shows = Animation();
				if (Shows == FistRight || Shows == TurnsToRight) { Restart(TurnsToLeft); }
				else if (Shows == FistLeft || Shows == TurnsToLeft) { Restart(TurnsToRight); }
				Face(-Side);
			}
			else if (AnimationOver())
			{
				if (Animation() == TurnsToRight) { Restart(FistRight); }
				else if (Animation() == TurnsToLeft) { Restart(FistLeft); }
				for (FClassicPicture& Each : Jets) { Each.Change(Smoke); }
				EnterBeat(Flies);
				if (Height < HowManyHeights) { Height = (Height + 1) % HowManyHeights; }
			}
		}
		if (Beat() == Slows)
		{
			Stance.bUntouched = true;
			if (Slowest <= std::fabs(Speed[0])) { Smokes(); }
			else { EnterBeat(RisesOff); }
		}
		if (Beat() == RisesOff)
		{
			Stance.bUntouched = true;
			if (Ground - LeavesAt <= Place[1] || !IsOutOfSight())
			{
				Smokes();
				Lift(OnyxFistLeaves.Lifts, OnyxFistLeaves.MostLift);
			}
			else { EnterBeat(HasLeft); }
		}
		if (Beat() == HasLeft)
		{
			if (Of != nullptr && !His.expired()) { Of->Loses(*this); }
			LeaveAtOnce(0, 0);
		}
		if (Lasts != 0) { --Lasts; }
		else if ((Beat() == Flies || Beat() == IsFlung) && Slowest < Side * Speed[0]) { EnterBeat(Slows); }
		if (HarmlessFor != 0)
		{
			--HarmlessFor;
			Stance.bHarmless = true;
		}
		if (Beat() < Slows) { return MoveBy(Motion()); }
		MoveBy(OnyxFistLeaves);
		TurnToFlight();
	}

	void FClassicOnyxThing::ShowUnder(bool bHeld)
	{
		if (Pictures.empty()) { return; }
		constexpr int32 ChangesFor = 60, Full = 255;
		const int32 Left = Lasts - 1, Third = Left / FistThirds, Gone = Left % FistThirds;
		const int32 Coming = Gone < ChangesFor ? TruncateToInt32(static_cast<float>(Gone) / static_cast<float>(ChangesFor - 1) * static_cast<float>(Full)) : Full;
		const int32 Last = Animation() == TurnsToLeft || Animation() == TurnsToRight ? JetTurningLast : JetLast;
		const auto Shows = [this, bHeld](FClassicPicture& Jet, int32 Index, int32 Seen)
		{
			const uint8 Alpha = static_cast<uint8>(Seen);
			Jet.Change(Index);
			Jet.Sprite.Colours[0].A = Jet.Sprite.ColourTargets[0].A = Alpha;
			if (Alpha == 0) { return; }
			ShowAlone(Jet, {Side * AtJet[0] + Place[0], AtJet[1] + Place[1]}, Side < 0.0f, bHeld, true, Tilt);
		};
		if (Third == 0) { return Shows(Jets[0], Last, Full); }
		Shows(Jets[0], Third == 1 ? Last : Last - 2, Third == 1 ? Full - Coming : Coming);
		Shows(Jets[1], Last - 1, Third == 1 ? Coming : Full - Coming);
	}

	void FClassicOnyxThing::BeFlame()
	{
		constexpr float LeastSteps = 900.0f, MostSteps = 3600.0f;
		if (Beat() == Burns)
		{
			if (BeatBegins())
			{
				Restart(Is == OtherFlame ? OtherBurns : FlameBurns);
				Lasts = TruncateToInt32(Between(LeastSteps, MostSteps));
			}
			if (Lasts <= BeatSteps()) { EnterBeat(DiesDown); }
		}
		if (Beat() != DiesDown) { return; }
		if (BeatBegins()) { Restart(Animation() == OtherBurns ? OtherDies : FlameDies); }
		else if (AnimationOver()) { LeaveAtOnce(0, 0); }
	}

	void FClassicOnyxThing::BeSpark()
	{
		constexpr float Gravity = 0.3f, MostFall = 999.0f;
		if (Beat() == Falls)
		{
			if (BeatBegins()) { Restart(SparkFlies); }
			if (Fall(Gravity, MostFall)) { EnterBeat(Lies); }
		}
		if (Beat() != Lies) { return; }
		if (BeatBegins()) { LetsBurn(Place[0]); }
		LeaveAtOnce(0, 0);
	}

	void FClassicOnyx::Choose()
	{
		constexpr float IsNearHim = 600.0f, Recovers = 0.9f;
		static constexpr std::array<uint8, 5> FromAfar{ThrowsFire, DashesAtHer, SpringsAtHer, LetsAllGo, SpringsAtHer};
		uint8 Chosen = 0;
		if (State() != WardsHerOff && OffHer() < IsNearHim && Pick({3, 1}) == 0)
		{
			Chosen = State() == StrikesHer || Pick({3, 1}) == 1 ? WardsHerOff : StrikesHer;
		}
		else
		{
			Chosen = FromAfar[NextFromAfar];
			NextFromAfar = (NextFromAfar + 1) % FromAfar.size();
		}
		BearShock(TruncateToInt32(static_cast<float>(ShockBorne()) * Recovers));
		SetState(Chosen);
	}

	int32 FClassicOnyx::RestsFor()
	{
		constexpr float ByChance = 20.0f, Farthest = 600.0f, ByWay = 40.0f, ByLife = 40.0f;
		const float Longer = Between(0.0f, ByChance);
		const float Away = StraightToHer();
		const float Far = Away <= Farthest ? Away / Farthest * ByWay : ByWay;
		const float Most = ShareOfLife() * ByLife;
		return TruncateToInt32(Far + Longer + Between(Most * 0.5f, Most));
	}

	bool FClassicOnyx::Carry(uint8 Number)
	{
		static constexpr std::array<uint8, 3> StrikesOnce{TurnsRound, StrikesOut, StandsStill}, SplashesOnce{TurnsRound, SplashesFire, StandsStill},
			ThrowsThem{TurnsRound, ThrowsBalls, StandsStill};
		static constexpr std::array<uint8, 4> DashesThen{TurnsRound, Dashes, 0, StandsStill};
		static constexpr std::array<uint8, 2> SpringsThen{Springs, StandsStill};
		static constexpr std::array<uint8, 8> All{TurnsRound, ThrowsBalls, StandsStill, TurnsRound, 0, SplashesFire, SendsFists, StandsStill};
		constexpr float IsNearHim = 600.0f;
		switch (Number)
		{
			case StrikesHer:
				TurnsToHer(0);
				if (Part() == 1) { StrikesNear(); }
				return (Part() == 2 && HasStoodLong()) || Row(StrikesOnce);
			case WardsHerOff:
				TurnsToHer(0);
				if (Part() == 1) { WardsOff(); }
				return (Part() == 2 && HasStoodLong()) || Row(SplashesOnce);
			case ThrowsFire:
				TurnsToHer(0);
				if (Part() == 1) { ThrowsAll(); }
				return (Part() == 2 && HasStoodLong()) || Row(ThrowsThem);
			case DashesAtHer:
			{
				constexpr int32 DashesFor = 1200;
				TurnsToHer(0);
				if (Part() == 1) { DashesOn(); }
				if (Part() == 2)
				{
					if (HasDashed < DashesFor)
					{
						Enter(1);
						CountAnew(static_cast<uint16>(HasDashed));
						return false;
					}
					Enter(3);
				}
				return (Part() == 3 && HasStoodLong()) || Row(DashesThen);
			}
			case SpringsAtHer:
				if (Part() == 0 && Begins() && OffHer() < IsNearHim) { Hold(GoesDown); }
				return (Part() == 1 && HasStoodLong()) || Row(SpringsThen);
			case LetsAllGo:
				LetsGoOfAll();
				return (Part() == 7 && HasStoodLong()) || Row(All);
			case StandsStill:
			{
				bool bOver = false;
				if (BeatBegins()) { Play(Standing); }
				else { bOver = AnimationOver(); }
				MoveBy(OnyxMoves);
				return bOver;
			}
			case TurnsRound:
			{
				const bool bOver = TurnsAbout(Turning);
				MoveBy(OnyxMoves);
				return bOver;
			}
			case Springs: return Spring();
			case StrikesOut: return StrikeOut();
			case SplashesFire: return Splash();
			case ThrowsBalls: return ThrowBalls();
			case Dashes: return Dash();
			case SendsFists: return SendFists();
			case IsThrown: return BeThrown();
			default: return false;
		}
	}

	void FClassicOnyx::StrikesNear()
	{
		constexpr FZone Before{-150.0f, -230.0f, 300.0f, 50.0f}, Above{130.0f, -650.0f, 470.0f, -200.0f};
		constexpr FZone Ahead{-130.0f, -250.0f, 430.0f, 50.0f}, Behind{-500.0f, -500.0f, -100.0f, -150.0f};
		constexpr int32 Surely = 10;
		if (!Begins()) { return; }
		const int32 Up = HasHerIn(Before) || HasHerIn(Above) ? Surely : 4, Along = HasHerIn(Ahead) || HasHerIn(Behind) ? Surely : 6;
		Hold(Pick({Up, Along}) == 0 ? GoesUp : 0);
	}

	void FClassicOnyx::WardsOff()
	{
		constexpr FZone Closely{-300.0f, -Boundless, 200.0f, Boundless}, Farther{-500.0f, -Boundless, 600.0f, Boundless};
		constexpr int32 First = 90, Second = 180, Third = 240, FewBlows = 3, MoreBlows = 5;
		if (Begins())
		{
			const bool bWeak = ShareOfLife() <= 0.5f;
			Until = TruncateToInt32(Between(bWeak ? 180.0f : 90.0f, bWeak ? 240.0f : 190.0f));
			Blows = 0;
		}
		if (Beat() == 0) { Press(Strikes); }
		if (Beat() != 1) { return; }
		const int32 Gone = BeatSteps();
		if (Gone < First) { return Press(Strikes); }
		if (Gone < Third)
		{
			if (Gone < Until) { Press(Strikes); }
			const bool bLater = Second <= Gone;
			if (!HasHerIn(bLater ? Farther : Closely) && (bLater ? Third : Second) < Until) { Press(Strikes); }
		}
		if (Second <= Gone) { Press(DoesMore); }
		if ((Second <= Gone ? MoreBlows : FewBlows) <= Blows) { Release(Strikes); }
	}

	void FClassicOnyx::ThrowsOneByOne()
	{
		if (Beat() == 3) { NextBall = WaitsForNext(); }
		if (Beat() == 5 && Balls != 0 && NextBall <= BeatSteps()) { Press(Strikes); }
	}

	void FClassicOnyx::ThrowsAll()
	{
		constexpr uint8 HowMany = 8;
		if (Begins())
		{
			Balls = HowMany;
			NextBall = WaitsForNext();
		}
		ThrowsOneByOne();
	}

	void FClassicOnyx::DashesOn()
	{
		constexpr FZone OverHim{0.0f, -500.0f, 1800.0f, -150.0f}, Ahead{0.0f, -Boundless, 2400.0f, Boundless}, Close{0.0f, -Boundless, 600.0f, Boundless};
		constexpr float LeapsFrom = 25.0f;
		constexpr int32 LooksEvery = 30, DashesFor = 1800, TurnsUntil = 1200;
		constexpr uint32 OnceIn = 8;
		const int32 Dashed = Steps();
		if (Begins()) { Until = DashWaits(); }
		if (Beat() < 2)
		{
			if (Beat() == 0 || BeatSteps() < Until) { Press(Strikes); }
			Press(WayAhead());
		}
		if (Beat() == 2)
		{
			bool bGoesOn = true;
			if (LeapsFrom <= std::fabs(Speed[0]))
			{
				if (HasHerIn(OverHim) || (HasHerIn(Ahead) && Dashed % LooksEvery == 0 && static_cast<uint32>(Draw()) % OnceIn == 0)) { Press(DoesMore); }
				bGoesOn = Dashed < DashesFor && !HasHerIn(Close);
			}
			if (bGoesOn) { Press(WayAhead()); }
		}
		if (Beat() == 4 || Beat() == 5) { Hold(Dashed < TurnsUntil && Her() != nullptr && SideOf(HerX()) * Side < 0.0f ? WayBack() : 0); }
		if (Beat() == 7)
		{
			Until = DashWaits();
			Hold(0);
		}
		HasDashed = Dashed;
	}

	void FClassicOnyx::LetsGoOfAll()
	{
		enum : uint8 { ThrowsFirst = 1, Rests, TurnsAgain, Decides, WardsNow, SendsNow };
		constexpr uint8 HowMany = 5, WallsAt = 3;
		constexpr int32 GathersFor = 120, StandsFor = 180, WardsFor = 60;
		constexpr float IsNearHim = 800.0f, Farthest = 1800.0f;
		TurnsToHer(0);
		if (Part() == ThrowsFirst)
		{
			if (Begins())
			{
				Balls = HowMany;
				WallAt = WallsAt;
				Until = GathersFor;
				NextBall = WaitsForNext();
			}
			if (Beat() < 2 && Steps() < Until) { Press(Strikes); }
			if (Balls == WallAt) { Press(DoesMore); }
			ThrowsOneByOne();
		}
		if (Part() == Rests)
		{
			if (Begins()) { Until = StandsFor; }
			if (Until < Steps()) { Enter(TurnsAgain); }
		}
		TurnsToHer(TurnsAgain);
		if (Part() == Decides) { Enter(IsWithin(IsNearHim, IsNearHim) ? WardsNow : SendsNow); }
		if (Part() == WardsNow && Begins()) { Until = WardsFor; }
		if (Part() == SendsNow && Begins())
		{
			const float Away = StraightToHer();
			Until = Away <= Farthest ? TruncateToInt32(Away / Farthest * 60.0f * 3.0f) : 180;
		}
		if ((Part() == WardsNow || Part() == SendsNow) && (Beat() == 0 || (Beat() == 1 && BeatSteps() < Until))) { Press(Strikes); }
	}

	bool FClassicOnyx::Spring()
	{
		static constexpr std::array<int16, 4> Shows{SpringBegins, SpringRises, SpringFalls, SpringLands};
		enum : uint8 { Rises = 1, Falls, Lands };
		constexpr float Before = -50.0f, OffBy = 250.0f, AtMost = 1500.0f;
		constexpr uint16 AloftFor = 61;
		StrikeWith(OnyxBlows[OfLanding]);
		const bool bOver = Blown(Shows);
		if (Beat() == Rises)
		{
			if (BeatBegins())
			{
				Lift(OnyxSprings.Lifts, OnyxSprings.MostLift);
				Quakes();
				const float X = Her() != nullptr ? HerX() : Place[0], Way = SideOf(X);
				Face(Way);
				Goal[0] = Way * Before + X;
				if (!Presses(GoesDown)) { Goal[0] = Presses(GoesUp) ? Place[0] : Goal[0] + Between(-OffBy, OffBy); }
				if (AtMost < std::fabs(Goal[0] - Place[0])) { Goal[0] = SideOf(Goal[0]) * AtMost + Place[0]; }
			}
			if (BeatSteps() < AloftFor) { Press(Aloft); }
		}
		if (Beat() == Falls && BeatBegins()) { Place[0] = World.Around(Goal[0]); }
		if (Beat() == Lands && BeatBegins()) { Quakes(); }
		MoveBy(OnyxSprings);
		return bOver;
	}

	bool FClassicOnyx::StrikeOut()
	{
		enum : uint8 { Decides, Up, Along, IsOver };
		constexpr int32 HitsGround = 3, HitsTrack = 0xC, HowMany = 5;
		if (Beat() == Decides) { EnterBeat(Presses(GoesUp) ? Up : Along); }
		if (Beat() == Up)
		{
			StrikeWith(OnyxBlows[OfHandUp]);
			if (BeatBegins()) { Restart(StrikingUp); }
			else if (AnimationOver()) { EnterBeat(IsOver); }
			if (KeyBegins(HitsGround, HitsTrack))
			{
				Quakes();
				for (int32 Each = 0; Each < HowMany; ++Each)
				{
					const float X = Between(250.0f, 350.0f), Y = Between(-370.0f, -470.0f);
					FClassicOnyxThing& Made = LetsGo(FThing::Spark, {X, Y});
					Made.Push(static_cast<float>(Each) * 4.0f + Between(2.0f, -2.0f) - 8.0f);
					Made.Lift(Between(-10.0f, -13.0f));
				}
			}
		}
		if (Beat() == Along)
		{
			StrikeWith(OnyxBlows[OfHand]);
			if (BeatBegins()) { Restart(Striking); }
			else if (AnimationOver()) { EnterBeat(IsOver); }
		}
		const bool bOver = Beat() == IsOver;
		MoveBy(OnyxMoves);
		return bOver;
	}

	bool FClassicOnyx::Splash()
	{
		enum : uint8 { Gathers, Waits, Decides, Low, High };
		constexpr int32 HasGathered = 2, HitsGround = 4;
		bool bOver = false;
		if (Beat() == Gathers)
		{
			if (BeatBegins()) { Restart(GathersFire); }
			else if (KeyBegins(HasGathered, 2)) { EnterBeat(Waits); }
			bGuards = true;
		}
		if (Beat() == Waits)
		{
			if (!Presses(Strikes)) { EnterBeat(Decides); }
			bGuards = true;
		}
		if (Beat() == Decides) { EnterBeat(Presses(DoesMore) ? High : Low); }
		if (Beat() == Low || Beat() == High)
		{
			const bool bHigh = Beat() == High;
			if (BeatBegins()) { Restart(bHigh ? SplashingHigh : Splashing); }
			else { bOver = AnimationOver(); }
			StrikeWith(OnyxBlows[bHigh ? OfHighSplash : OfSplash]);
		}
		if ((Animation() == Splashing || Animation() == SplashingHigh) && KeyBegins(HitsGround, 2)) { Quakes(); }
		MoveBy(OnyxMoves);
		return bOver;
	}

	bool FClassicOnyx::ThrowBalls()
	{
		enum : uint8 { Gathers, Waits, Begun, IsReady, Throws, HasThrown, Ends };
		constexpr int32 HasGathered = 2, LetsBallGo = 1, OfArm = 6, HitsGround = 1;
		constexpr FPoint FromHand{-200.0f, -380.0f};
		constexpr float Flattest = -0.7853982f, Steepest = -1.7453293f;
		bool bOver = false;
		if (Beat() == Gathers)
		{
			if (BeatBegins()) { Restart(GathersFire); }
			else if (KeyBegins(HasGathered, 2)) { EnterBeat(Waits); }
		}
		if (Beat() == Waits && !Presses(Strikes)) { EnterBeat(Begun); }
		if (Beat() == Begun)
		{
			if (BeatBegins()) { Restart(ThrowBegins); }
			else if (AnimationOver()) { EnterBeat(IsReady); }
		}
		if (Beat() == IsReady) { EnterBeat(Throws); }
		if (Beat() == Throws)
		{
			if (BeatBegins()) { Restart(Throwing); }
			if (KeyBegins(LetsBallGo, OfArm))
			{
				LetsGo(Presses(DoesMore) ? FThing::WallingBall : FThing::Ball, FromHand).FliesOff(Between(Flattest, Steepest));
				EnterBeat(HasThrown);
				if (Balls != 0) { --Balls; }
			}
		}
		if (Beat() == HasThrown)
		{
			if (!BeatBegins() && Presses(Strikes)) { EnterBeat(IsReady); }
			if (AnimationOver()) { EnterBeat(static_cast<uint8>(Beat() + 1)); }
		}
		if (Beat() == Ends)
		{
			if (BeatBegins()) { Restart(ThrowEnds); }
			else { bOver = AnimationOver(); }
		}
		if (Animation() == Throwing && KeyBegins(HitsGround, 2)) { Quakes(); }
		MoveBy(OnyxMoves);
		return bOver;
	}

	void FClassicOnyx::LeavesFootprint()
	{
		constexpr std::array<int32, 2> Treads{4, 8};
		constexpr std::array<FPoint, 2> AtFeet{{{-71.0f, -19.0f}, {-110.0f, -4.0f}}};
		constexpr uint8 UnderAll = 6;
		if (Animation() != Dashing) { return; }
		for (std::size_t Foot = 0; Foot < Treads.size(); ++Foot)
		{
			if (!KeyBegins(Treads[Foot])) { continue; }
			ShakeView({0.0f, 4.0f, 4.0f, 0.5f, 10});
			LetsBurn(LetsPuff(Footprint, AtFeet[Foot], UnderAll).Place[0], AtFeet[Foot]);
			return;
		}
	}

	bool FClassicOnyx::Dash()
	{
		enum : uint8 { Begun, Waits, RunsOn, Ends, Slides, HasStopped, StandsUp, ComesRound, LeapBegins, Leaps };
		constexpr float Slowest = 3.0f;
		constexpr int32 HasTurned = 7, LeavesGround = 4;
		const FClassicFoeMotion* Motion = &OnyxDashes;
		bool bOver = false;
		StrikeWith(OnyxBlows[OfDash]);
		if (Beat() == Begun)
		{
			if (BeatBegins()) { Restart(DashBegins); }
			else if (AnimationOver()) { EnterBeat(Waits); }
			StrikeWith(OnyxBlows[OfHotDash]);
		}
		if (Beat() == Waits)
		{
			if (!Presses(Strikes)) { EnterBeat(RunsOn); }
			StrikeWith(OnyxBlows[OfHotDash]);
		}
		if (Beat() == RunsOn)
		{
			if (BeatBegins()) { Restart(Dashing); }
			if ((Presses() & AnyWay) != WayAhead()) { EnterBeat(Ends); }
			else if (Presses(DoesMore)) { EnterBeat(LeapBegins); }
			else { Push(OnyxDashes.Gain, OnyxDashes.Most); }
			if (TrackKey() == 0) { StrikeWith(OnyxBlows[OfHotDash]); }
		}
		if (Beat() == Ends)
		{
			if (BeatBegins()) { Restart(DashEnds); }
			else if (AnimationOver()) { EnterBeat(Slides); }
		}
		if (Beat() == Slides && std::fabs(Speed[0]) < Slowest) { EnterBeat(HasStopped); }
		if (Beat() == HasStopped) { EnterBeat((Presses() & AnyWay) == WayBack() ? ComesRound : StandsUp); }
		if (Beat() == StandsUp)
		{
			if (BeatBegins()) { Restart(DashIsOver); }
			else { bOver = AnimationOver(); }
		}
		if (Beat() == ComesRound)
		{
			if (BeatBegins())
			{
				Face(-Side);
				Restart(DashTurns);
			}
			else if (AnimationOver()) { EnterBeat(Waits); }
			if (HasTurned <= TrackKey(1)) { StrikeWith(OnyxBlows[OfHotDash]); }
		}
		if (Beat() == LeapBegins)
		{
			if (BeatBegins()) { Restart(DashLeapBegins); }
			else if (AnimationOver()) { EnterBeat(Leaps); }
			if (TrackKey(1) == LeavesGround) { StrikeWith(OnyxBlows[OfDashLeap]); }
		}
		if (Beat() == Leaps)
		{
			if (BeatBegins())
			{
				Restart(DashLeaps);
				Lift(OnyxDashLeaps.Lifts, OnyxDashLeaps.MostLift);
			}
			else if (Presses(IsDown))
			{
				Quakes();
				EnterBeat(Ends);
			}
			Motion = &OnyxDashLeaps;
			Push(OnyxDashLeaps.Gain, OnyxDashLeaps.Most);
			StrikeWith(OnyxBlows[OfDashLeap]);
		}
		LeavesFootprint();
		MoveBy(*Motion);
		return bOver;
	}

	bool FClassicOnyx::SendFists()
	{
		enum : uint8 { Begun, Waits, First, Second, WaitsForBoth, Ends, IsOver };
		constexpr int32 LetsFistGo = 1, FirstIsGone = 4, SecondIsGone = 0xB, TheyAreBack = 0xF, OfFeet = 5;
		constexpr FPoint FromFirst{90.0f, -200.0f}, FromSecond{90.0f, -230.0f};
		StrikeWith(OnyxBlows[OfShot]);
		if (Beat() == Begun)
		{
			if (BeatBegins())
			{
				Restart(FistsBegin);
				StandsSteady(true);
				Fists = {};
			}
			else if (AnimationOver()) { EnterBeat(Waits); }
		}
		if (Beat() == Waits && !Presses(Strikes)) { EnterBeat(First); }
		const bool bKeepsOn = First <= Beat() && Beat() <= Ends;
		const auto Sends = [this](std::size_t Which, bool bFast, const FPoint& From)
		{
			if (!KeyBegins(LetsFistGo, 2)) { return; }
			FClassicOnyxThing& Made = LetsGo(bFast ? FThing::FastFist : FThing::SlowFist, From);
			Made.BelongsTo(*this);
			Fists[Which] = &Made;
		};
		if (Beat() == First)
		{
			if (BeatBegins()) { Restart(FistsLeave); }
			else if (Animation() == FistsLeave && KeyBegins(FirstIsGone, 2)) { EnterBeat(Second); }
			Sends(0, Side < 0.0f, FromFirst);
		}
		if (Beat() == Second)
		{
			constexpr float OnceMoreFrom = 1.0f;
			if (BeatBegins()) { Restart(FistsLeave, OnceMoreFrom); }
			else if (KeyBegins(SecondIsGone, 2)) { EnterBeat(WaitsForBoth); }
			Sends(1, 0.0f < Side, FromSecond);
		}
		if (Beat() == WaitsForBoth && Fists[0] == nullptr && Fists[1] == nullptr) { EnterBeat(Ends); }
		if (Beat() == Ends)
		{
			if (BeatBegins()) { Restart(FistsEnd); }
			if (KeyBegins(TheyAreBack, OfFeet))
			{
				Quakes();
				EnterBeat(IsOver);
				StandsSteady(false);
			}
		}
		if (bKeepsOn) { Stance.bKeepsLast = true; }
		const bool bOver = Beat() == IsOver && AnimationOver();
		MoveBy(OnyxMoves);
		return bOver;
	}

	bool FClassicOnyx::BeThrown()
	{
		enum : uint8 { Flies, Lies, Rises };
		constexpr uint16 LiesFor = 300;
		bool bOver = false;
		if (Beat() == Flies)
		{
			if (BeatBegins())
			{
				FaceStriker();
				ThrowByBlow(0.7f, 0.0f, false, true, {0.2f, 0.0f});
				Restart(Flung);
			}
			else if (AnimationOver()) { EnterBeat(Lies); }
		}
		if (Beat() == Lies)
		{
			if (IsDead()) { SetState(StaysDead); }
			else if (LiesFor <= BeatSteps()) { EnterBeat(Rises); }
		}
		if (Beat() == Rises)
		{
			if (BeatBegins()) { Restart(GetsUp); }
			else if (AnimationOver())
			{
				BearShock(0);
				bOver = true;
			}
		}
		MoveBy(OnyxMoves);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicOnyx(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicOnyx>(World, Flags); }
}

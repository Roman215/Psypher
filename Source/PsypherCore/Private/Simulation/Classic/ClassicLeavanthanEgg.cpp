#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <numbers>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		using FSpot = std::array<float, 2>;

		enum EBlow : std::size_t { Bite, Butt, RayAhead, RayDown, Breath, Ball, RunsIntoHer };

		/** Where the ray that sweeps down leaves the egg, and at which angle off straight down, by the keys of its drawing. */
		constexpr std::array<FSpot, 13> RayFrom{{{27.0f, -27.0f}, {27.0f, -27.0f}, {32.0f, -28.5f}, {38.0f, -30.0f}, {42.5f, -31.0f}, {47.0f, -32.33333f},
			{60.0f, -36.0f}, {63.0f, -40.0f}, {68.0f, -45.0f}, {73.0f, -51.0f}, {76.5f, -58.0f}, {80.0f, -61.0f}, {82.5f, -0x1.0054fep+6f}}};
	}

	class FClassicLeavanthanEgg;

	/** What the egg has about it: its crown once that is struck off, the links of its rays and of its breath, its ball of fire. Each is one of these at a time. */
	class FClassicEggPart final : public FClassicFoe
	{
	public:
		enum EIs : uint8
		{
			Away, Crown, FallingBall, HeadOfRay, LinkOfRay, EndOfRay, HeadOfSweep, LinkOfSweep, StartOfSweep, HeadOfBreath, LinkOfBreath, EndOfBreath,
			BrokenHead, BrokenLink, BreathBreaks,
		};
		enum EBeat : uint8 { Begun, IsOn, GoesOut, IsCutOff };

		FClassicEggPart(FClassicWorld& World, const FClassicFlags& Flags, FClassicLeavanthanEgg& InEgg);

		/** Another from now on, beside the egg, as if it were so for so many steps already, and the so-manieth of its row. */
		void Becomes(EIs Which, int32 Already = 0, int32 InNumber = 0);
		void GoesOnWith(EBeat Which) { EnterBeat(Which); }

	private:
		static constexpr FClassicFoeKind ItsKind{0, {100, 100, 10, 60, 13, 0}, {"LEAVANTHANEGG.MBS", "LEAVANTHANEGG.FTX"}};
		static constexpr float LinksOfRay = 95.0f, LinksOfBreath = 300.0f, GrowsBy = 20.0f;
		static constexpr FSpot RayAt{400.0f, -104.0f}, BreathAt{350.0f, -107.0f};
		enum EShows : int16
		{
			CrownFlies = 0x11, CrownLies = 0x14, NothingYet = 0x16, BallFalls = 0x20, BallBursts, LinkShows = 0x24, LinkGoes, HeadShows, HeadGoes,
			SweepsLink = 0x29, SweepsHead, BreathFirst = 0x2D, BreathOn = 0x30, BreathLinkGoes = 0x33, BreathHead, BreathHeadGoes, SweepStarts,
			BreathBreaksOff, LinkBreaks, HeadBreaks,
		};

		bool Carry(uint8) override { return false; }
		void Choose() override {}
		void Do() override;

		/** The same where it is, without a word to the egg. */
		void BecomesHere(EIs Which, int32 Already, int32 InNumber);
		void IsAway() { Becomes(Away); }
		/** So far ahead of the egg, and so much lower. */
		void KeepsAt(const FSpot& From, float Farther);
		/** The links between it and the egg, as far as it has come: each a part that was away. */
		void LeavesLinks(float Apart, EIs Links, EIs Ends);

		void BeCrown();
		void BeBall();
		void BeHead(const FSpot& From, float Apart, EIs Links, EIs Ends);
		void BeLinkOfRay();
		void BeEnd(const FSpot& From, float Apart, int32 Shows);
		void BeHeadOfSweep();
		void BeLinkOfSweep();
		void BeStartOfSweep();
		void BeLinkOfBreath();
		void BeBrokenHead();
		void BeBrokenLink();
		void BeBreathBreaking();

		FClassicLeavanthanEgg& Egg;
		int32 Number = 0;
	};

	/**
	 * The leavanthan's egg: it flies about, bites and butts at her, sweeps the ground with a ray, spits another and a ball of fire,
	 * breathes flames, and sits down and runs at her. Thrown down it loses its crown, and gets up once that lies there.
	 */
	class FClassicLeavanthanEgg final : public FClassicFlier
	{
	public:
		FClassicLeavanthanEgg(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFlier(World, Flags, LeavanthanEggs[0])
		{
			constexpr uint8 LayerOverGround = 4;
			constexpr float AtFirst = -75.0f;
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetLayer(LayerOverGround);
			WantsToBeAt(AtFirst);
		}

		FClassicEggPart* FirstAway() const;
		FClassicEggPart* LastAway() const;
		/** All that are one thing go on with another beat of it. */
		void GoOn(FClassicEggPart::EIs Which, FClassicEggPart::EBeat With) const;
		void CrownLies() { bCrownOff = false; }

	private:
		enum EPlan : uint8 { FliesAhead, FliesBack, SpitsRay, SweepsGround, BreathesAtHer, LetsBallFall, BitesHer, ButtsHer, ComesDown, ComesDownAtOnce };
		enum EMove : uint8 { Hovers = 0x0A, Turns, Bites, Butts, SendsRay, Sweeps, Breathes, SpitsBall, RunsAlong, IsStruck, IsThrown };
		enum EShows : int16
		{
			Idling = 0, KindsOfIdling = 7, TurnsAloft, FliesOn, FliesOnEnds, FliesOff, FliesOffEnds, Biting, Butting, Reels, BlownDown, HitsGround = 0x15, LiesThere, Wakes,
			Sinks, SitsDown, TakesOff, Sitting, TurnsSitting, Running, RunEnds, SpitsBallOut, RayBegins = 0x22, RayEnds, SweepShows = 0x28, BreathBegins = 0x2B, BreathEnds,
		};
		enum ERange : uint8 { ByHerAloft, ByHerLow, NearAloft, NearLow, FarOff };

		EComes ComesBy() const override { return EComes::FromAbove; }
		void Do() override;
		bool Carry(uint8 Which) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override { Hurt(By, IsStruck, IsThrown); }

		bool IsUnder(float Over) const { return Ground + Over < Place[1]; }

		bool FlyAbout(bool bAhead);
		bool SpitRay();
		bool SweepGround();
		bool BreatheAtHer();
		bool LetBallFall();
		bool GoUpToHer(float Over, int32 AndUpTo, EMove Does);
		bool ComeDown(bool bAtOnce);
		void StrikesUnlessThrown(uint32 Way);
		/** One of the parts that was away is this now. */
		void LetsOut(FClassicEggPart::EIs Which) const;
		void EndParts() const;
		void TakeCrownAway() const;

		void FlapsAsItFlies()
		{
			constexpr int32 Down = 4, DownAgain = 0xC;
			if (KeyBegins(Down) || KeyBegins(DownAgain)) { Flaps(EggFlies); }
		}
		uint8 HowItHovers() const;
		bool Hover();
		bool Bite();
		bool ButtAtHer();
		bool SendRay();
		bool Sweep();
		bool Breathe();
		bool SpitBall();
		bool RunAlong();
		bool Reel();
		bool FallDown();
		/** It goes as it is pressed in some keys of what it shows. */
		void GoesIn(int32 First, int32 Last)
		{
			if (First <= TrackKey() && TrackKey() <= Last) { GoBy(EggStrikes); }
		}

		std::array<FClassicEggPart*, 32> Parts{};
		bool bSits = false;
		bool bCrownOff = false;
	};

	FClassicEggPart::FClassicEggPart(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicLeavanthanEgg& InEgg)
		: FClassicFoe(InWorld, InFlags, ItsKind), Egg(InEgg)
	{
		SetIcon({{"LEAVANTHANEGG_ICON.MBS", "LEAVANTHANEGG_ICON.FTX"}, 0});
		Press(FallsDown);
		BecomesHere(Away, 0, 0);
	}

	void FClassicEggPart::BecomesHere(EIs Which, int32 Already, int32 InNumber)
	{
		constexpr uint8 LayerOfThem = 4;
		SetState(Which);
		CountAnew(static_cast<uint16>(Already));
		Number = InNumber;
		Restart(NothingYet);
		SetLayer(LayerOfThem);
		Stop();
		Tilt = 0.0f;
		Do();
	}

	void FClassicEggPart::Becomes(EIs Which, int32 Already, int32 InNumber)
	{
		Face(Egg.Side);
		Place = Egg.Place;
		TakeBlowOf(Egg);
		BecomesHere(Which, Already, InNumber);
	}

	void FClassicEggPart::KeepsAt(const FSpot& From, float Farther)
	{
		Place = {(From[0] + Farther) * Side + Egg.Place[0], Egg.Place[1] + From[1]};
	}

	void FClassicEggPart::LeavesLinks(float Apart, EIs Links, EIs Ends)
	{
		const float Length = std::fabs(static_cast<float>(Steps() + 1) * GrowsBy);
		while (static_cast<float>(Number) * Apart <= Length)
		{
			FClassicEggPart* const Link = Egg.FirstAway();
			if (Link == nullptr) { return; }
			if (Beat() == IsOn) { Link->Becomes(Links, Steps(), Number); }
			else { Link->Becomes(Ends, BeatSteps(), Number); }
			++Number;
		}
	}

	void FClassicEggPart::Do()
	{
		bHidden = false;
		switch (State())
		{
			case FallingBall: StrikeWith(EggBlows[Ball]); break;
			case HeadOfRay:
			case LinkOfRay:
			case EndOfRay: StrikeWith(EggBlows[RayAhead]); break;
			case HeadOfSweep:
			case LinkOfSweep:
			case StartOfSweep: StrikeWith(EggBlows[RayDown]); break;
			case Away:
			case Crown: break;
			default: StrikeWith(EggBlows[Breath]); break;
		}
		switch (State())
		{
			case Crown: return BeCrown();
			case FallingBall: return BeBall();
			case HeadOfRay: return BeHead(RayAt, LinksOfRay, LinkOfRay, EndOfRay);
			case LinkOfRay: return BeLinkOfRay();
			case EndOfRay: return BeEnd(RayAt, LinksOfRay, LinkGoes);
			case HeadOfSweep: return BeHeadOfSweep();
			case LinkOfSweep: return BeLinkOfSweep();
			case StartOfSweep: return BeStartOfSweep();
			case HeadOfBreath: return BeHead(BreathAt, LinksOfBreath, LinkOfBreath, EndOfBreath);
			case LinkOfBreath: return BeLinkOfBreath();
			case EndOfBreath: return BeEnd(BreathAt, LinksOfBreath, BreathLinkGoes);
			case BrokenHead: return BeBrokenHead();
			case BrokenLink: return BeBrokenLink();
			case BreathBreaks: return BeBreathBreaking();
			default: bHidden = bNoShadow = true; return;
		}
	}

	void FClassicEggPart::BeCrown()
	{
		static constexpr int16 Falling[]{0, CrownFlies, CrownFlies, CrownLies};
		constexpr uint8 LayerBehindIt = 3, HasFallen = 4;
		constexpr float Over = 200.0f, Behind = 45.0f, Ahead = 80.0f, Along = 2.7777777f;
		constexpr int32 GoesAlongFor = 0x2E;
		if (Beat() == Begun)
		{
			Place[1] -= Over;
			ThrowByBlow(0.3f, 1.75f, false, true, {0.3f, 0.3f});
			SetLayer(LayerBehindIt);
			EnterBeat(IsOn);
		}
		if (Beat() < HasFallen && Blown(Falling)) { Egg.CrownLies(); }
		Place[0] = Egg.Place[0] + (Steps() < GoesAlongFor ? (static_cast<float>(Steps()) * Along - Behind) * Side : Side * Ahead);
		Speed[0] = 0.0f;
		MoveBy(EggCrownFalls);
	}

	void FClassicEggPart::BeBall()
	{
		constexpr FSpot From{194.0f, 270.0f};
		constexpr float By = 0.3f;
		constexpr int32 HitsAt = 4;
		constexpr std::size_t OfBlast = 5;
		bNear = true;
		if (Beat() == Begun)
		{
			Restart(BallFalls);
			EnterBeat(IsOn);
			Place = {Side * From[0] + Egg.Place[0], From[1] + Egg.Place[1]};
			Face(Egg.Side);
			bStands = false;
		}
		if (Beat() == IsOn)
		{
			if (bStands) { EnterBeat(GoesOut); }
			Push(By, By);
			Lift(By, By);
		}
		if (Beat() == GoesOut)
		{
			if (BeatBegins())
			{
				SetAcross(0.0f);
				SetDown(0.0f);
				Restart(BallBursts);
			}
			if (AnimationOver()) { return IsAway(); }
			if (KeyBegins(HitsAt, OfBlast)) { ShakeView({0.0f, 15.0f, 15.0f, 0.95f, 90}); }
		}
		if (Beat() == IsCutOff) { IsAway(); }
	}

	void FClassicEggPart::BeHead(const FSpot& From, float Apart, EIs Links, EIs Ends)
	{
		const bool bOfRay = Links == LinkOfRay;
		KeepsAt(From, static_cast<float>(Steps()) * GrowsBy);
		if (Beat() == GoesOut)
		{
			if (BeatBegins()) { Restart(bOfRay ? HeadGoes : BreathHeadGoes); }
			if (AnimationOver()) { return IsAway(); }
		}
		else if (Beat() == Begun)
		{
			Restart(bOfRay ? HeadShows : BreathHead);
			EnterBeat(IsOn);
			// The breath's first link is a part of its head.
			if (!bOfRay) { Number = 1; }
		}
		if (Beat() == IsCutOff)
		{
			if (bOfRay) { return IsAway(); }
			const FPoint There = Place;
			BecomesHere(BrokenHead, 0, 0);
			Place = There;
			return;
		}
		LeavesLinks(Apart, Links, Ends);
	}

	void FClassicEggPart::BeLinkOfRay()
	{
		if (Beat() == Begun)
		{
			Restart(LinkShows, static_cast<float>(Steps()));
			EnterBeat(IsOn);
		}
		else
		{
			if (Beat() == GoesOut) { Becomes(EndOfRay, 0, Number); }
			if (Beat() == IsCutOff) { IsAway(); }
		}
		KeepsAt(RayAt, static_cast<float>(Number) * LinksOfRay);
	}

	void FClassicEggPart::BeEnd(const FSpot& From, float Apart, int32 Shows)
	{
		if (Beat() == Begun)
		{
			Restart(Shows, static_cast<float>(Steps()));
			EnterBeat(GoesOut);
		}
		if (Beat() == GoesOut && AnimationOver()) { return IsAway(); }
		if (Beat() == IsCutOff) { IsAway(); }
		KeepsAt(From, static_cast<float>(Number) * Apart);
	}

	void FClassicEggPart::BeHeadOfSweep()
	{
		constexpr float Begins = 200.0f;
		if (Beat() == Begun)
		{
			Restart(SweepsHead);
			EnterBeat(IsOn);
		}
		if (Beat() == IsOn)
		{
			const auto Drawn = static_cast<std::size_t>(TrackKey());
			const FSpot& From = RayFrom[Drawn];
			const float Top = Egg.Place[1] + From[1], Angle = Side * EggSweeps[Drawn], Down = Egg.Ground - Top;
			Place = {Down * Tanf(Angle) + (Egg.Place[0] + Side * From[0]), Down + Top};
			const float Long = Down / Cosf(Angle) - Begins;
			while (0.0f <= Long && static_cast<float>(Number) * LinksOfRay <= Long)
			{
				FClassicEggPart* const Link = Egg.LastAway();
				if (Link == nullptr) { break; }
				Link->Becomes(LinkOfSweep, Steps(), Number);
				++Number;
			}
			if (Drawn < RayFrom.size() && KeyBegins(static_cast<int32>(Drawn)))
			{
				if (FClassicEggPart* const Start = Egg.LastAway()) { Start->Becomes(StartOfSweep, 0, static_cast<int32>(Drawn)); }
			}
			if (AnimationOver()) { EnterBeat(GoesOut); }
		}
		if (Beat() == IsCutOff) { IsAway(); }
		else if (Beat() == GoesOut)
		{
			IsAway();
			Egg.GoOn(StartOfSweep, GoesOut);
		}
	}

	void FClassicEggPart::BeLinkOfSweep()
	{
		constexpr float Quarter = std::numbers::pi_v<float> / 2.0f, Nearer = 40.0f;
		if (Beat() == Begun)
		{
			Restart(SweepsLink, static_cast<float>(Steps()));
			EnterBeat(IsOn);
		}
		if (Beat() == IsOn)
		{
			const auto Drawn = static_cast<std::size_t>(TrackKey() + 1);
			const FSpot& From = RayFrom[Drawn];
			const float Top = Egg.Place[1] + From[1], Angle = Side * EggSweeps[Drawn], Cosine = Cosf(Angle);
			const float Along = (Egg.Ground - Top) / Cosine - Nearer + static_cast<float>(Number + 1) * -LinksOfRay;
			Place = {Sinf(Angle) * Along + (Egg.Place[0] + Side * From[0]), Along * Cosine + Top};
			Tilt = Side * Quarter - Angle;
			if (AnimationOver()) { EnterBeat(GoesOut); }
		}
		if (Beat() == GoesOut || Beat() == IsCutOff) { IsAway(); }
	}

	void FClassicEggPart::BeStartOfSweep()
	{
		constexpr float Quarter = std::numbers::pi_v<float> / 2.0f;
		constexpr int32 IsSeenFor = 6;
		if (Beat() == Begun)
		{
			Restart(SweepStarts);
			EnterBeat(IsOn);
			const auto Drawn = static_cast<std::size_t>(Number);
			Place = {Side * RayFrom[Drawn][0] + Egg.Place[0], Egg.Place[1] + RayFrom[Drawn][1]};
			Tilt = Side * Quarter - Side * EggSweeps[Drawn];
		}
		if (Beat() == IsOn && Steps() < IsSeenFor) { return; }
		if (Beat() != Begun) { IsAway(); }
	}

	void FClassicEggPart::BeLinkOfBreath()
	{
		constexpr int32 Kinds = 3;
		if (Beat() == Begun)
		{
			Restart(Number % Kinds + BreathFirst, static_cast<float>(Steps()));
			EnterBeat(IsOn);
		}
		if (Beat() == IsOn && AnimationOver() && BreathFirst <= Animation() && Animation() < BreathOn) { Restart(Number % Kinds + BreathOn); }
		if (Beat() == GoesOut) { Becomes(EndOfBreath, 0, Number); }
		if (Beat() == IsCutOff) { return BecomesHere(BrokenLink, 0, Number); }
		KeepsAt(BreathAt, static_cast<float>(Number) * LinksOfBreath);
	}

	void FClassicEggPart::BeBrokenHead()
	{
		if (Beat() == Begun)
		{
			Restart(HeadBreaks);
			EnterBeat(GoesOut);
			SteadyView();
			if (FClassicEggPart* const Last = Egg.FirstAway())
			{
				Last->Becomes(BreathBreaks);
				Last->Face(Side);
			}
		}
		if (Beat() == IsCutOff || (Beat() == GoesOut && AnimationOver())) { IsAway(); }
	}

	void FClassicEggPart::BeBrokenLink()
	{
		if (Beat() == Begun)
		{
			Restart(LinkBreaks);
			EnterBeat(GoesOut);
		}
		if (Beat() == IsCutOff || (Beat() == GoesOut && AnimationOver())) { IsAway(); }
	}

	void FClassicEggPart::BeBreathBreaking()
	{
		constexpr uint8 LayerBehindIt = 3;
		if (Beat() == Begun)
		{
			Restart(BreathBreaksOff);
			EnterBeat(GoesOut);
			Place = Egg.Place;
			SetLayer(LayerBehindIt);
		}
		if (Beat() == IsCutOff || (Beat() == GoesOut && AnimationOver())) { IsAway(); }
	}

	FClassicEggPart* FClassicLeavanthanEgg::FirstAway() const
	{
		const auto Found = std::ranges::find_if(Parts, [](const FClassicEggPart* Each) { return Each->State() == FClassicEggPart::Away; });
		return Found == Parts.end() ? nullptr : *Found;
	}

	FClassicEggPart* FClassicLeavanthanEgg::LastAway() const
	{
		const auto Found = std::find_if(Parts.rbegin(), Parts.rend(), [](const FClassicEggPart* Each) { return Each->State() == FClassicEggPart::Away; });
		return Found == Parts.rend() ? nullptr : *Found;
	}

	void FClassicLeavanthanEgg::GoOn(FClassicEggPart::EIs Which, FClassicEggPart::EBeat With) const
	{
		for (FClassicEggPart* const Each : Parts)
		{
			if (Each->State() == Which) { Each->GoesOnWith(With); }
		}
	}

	void FClassicLeavanthanEgg::LetsOut(FClassicEggPart::EIs Which) const
	{
		if (FClassicEggPart* const One = LastAway()) { One->Becomes(Which); }
	}

	void FClassicLeavanthanEgg::EndParts() const
	{
		for (FClassicEggPart* const Each : Parts)
		{
			if (Each->State() == FClassicEggPart::Crown) { Each->Becomes(FClassicEggPart::Away); }
			else { Each->GoesOnWith(FClassicEggPart::IsCutOff); }
		}
	}

	void FClassicLeavanthanEgg::TakeCrownAway() const
	{
		for (FClassicEggPart* const Each : Parts)
		{
			if (Each->State() == FClassicEggPart::Crown) { Each->Becomes(FClassicEggPart::Away); }
		}
	}

	void FClassicLeavanthanEgg::Do()
	{
		if (Parts[0] == nullptr)
		{
			for (FClassicEggPart*& Each : Parts) { Each = static_cast<FClassicEggPart*>(&World.AddTo(*this, std::make_unique<FClassicEggPart>(World, Flags, *this))); }
		}
		FClassicFlier::Do();
	}

	void FClassicLeavanthanEgg::Choose()
	{
		constexpr float ByHer = 120.0f, Nearby = 800.0f, IsLow = -150.0f;
		const bool bLow = IsUnder(IsLow);
		if (IsWithin(ByHer, ByHer)) { NextPlan(bLow ? ByHerLow : ByHerAloft); }
		else if (IsWithin(Nearby, Nearby)) { NextPlan(bLow ? NearLow : NearAloft); }
		else { NextPlan(FarOff); }
	}

	bool FClassicLeavanthanEgg::Carry(uint8 Which)
	{
		switch (Which)
		{
			case FliesAhead: return FlyAbout(true);
			case FliesBack: return FlyAbout(false);
			case SpitsRay: return SpitRay();
			case SweepsGround: return SweepGround();
			case BreathesAtHer: return BreatheAtHer();
			case LetsBallFall: return LetBallFall();
			case BitesHer: return GoUpToHer(-200.0f, 190, Bites);
			case ButtsHer: return GoUpToHer(-150.0f, 140, Butts);
			case ComesDown: return ComeDown(false);
			case ComesDownAtOnce: return ComeDown(true);
			case Hovers: return Hover();
			case Turns:
			{
				Press(Aloft);
				const bool bOver = TurnsAbout(bSits ? TurnsSitting : TurnsAloft);
				MoveBy(EggStrikes);
				return bOver;
			}
			case Bites: return Bite();
			case Butts: return ButtAtHer();
			case SendsRay: return SendRay();
			case Sweeps: return Sweep();
			case Breathes: return Breathe();
			case SpitsBall: return SpitBall();
			case RunsAlong: return RunAlong();
			case IsStruck: return Reel();
			case IsThrown: return FallDown();
			default: return false;
		}
	}

	bool FClassicLeavanthanEgg::FlyAbout(bool bAhead)
	{
		enum : uint8 { TurnsFirst, SetsOff, FliesFirst, FliesAgain, LetsGo, TurnsAgain };
		static constexpr uint8 Moves[]{Turns, Hovers, Hovers, Hovers, Hovers, Turns};
		TurnsToHer(TurnsFirst);
		if (Part() == SetsOff && Begins())
		{
			WantsToBeAbout(-300.0f, bAhead ? 290 : 100);
			Hold(bAhead ? WayAhead() : WayBack());
		}
		if ((Part() == FliesFirst || Part() == FliesAgain) && Begins() && Draw() % (bAhead ? 3 : 5) == 0) { Enter(LetsGo); }
		if (Part() == LetsGo) { Hold(0); }
		TurnsToHer(TurnsAgain);
		return Row(Moves);
	}

	void FClassicLeavanthanEgg::StrikesUnlessThrown(uint32 Way)
	{
		if (!Her()->IsFirm()) { Press(Strikes | Way); }
	}

	bool FClassicLeavanthanEgg::SpitRay()
	{
		enum : uint8 { TurnsFirst, SetsOff, FliesOff, LetsGo, TurnsAgain, SpitsNow };
		static constexpr uint8 Moves[]{Turns, Hovers, Hovers, Hovers, Turns, SendsRay};
		TurnsToHer(TurnsFirst);
		if (Part() == SetsOff && Begins()) { WantsToBeAbout(-150.0f, 140); }
		if (Part() == SetsOff || Part() == FliesOff)
		{
			if (IsWithin(300.0f, 100.0f)) { Hold(WayBack()); }
			else if (Begins()) { Enter(LetsGo); }
		}
		if (Part() == LetsGo) { Hold(0); }
		TurnsToHer(TurnsAgain);
		if (Part() == SpitsNow) { StrikesUnlessThrown(WayBack()); }
		return Row(Moves);
	}

	bool FClassicLeavanthanEgg::SweepGround()
	{
		enum : uint8 { TurnsFirst, SetsOff, FliesUp, LetsGo, TurnsAgain, SweepsNow };
		static constexpr uint8 Moves[]{Turns, Hovers, Hovers, Hovers, Turns, Sweeps};
		constexpr float HighEnough = -150.0f;
		TurnsToHer(TurnsFirst);
		if (Part() == SetsOff && Begins()) { WantsToBeAbout(-300.0f, 130); }
		if (Part() == SetsOff || Part() == FliesUp)
		{
			if (!IsWithin(300.0f, 100.0f))
			{
				if (IsWithin(600.0f, 0.0f)) { Hold(WayAhead()); }
			}
			else if (Begins()) { Enter(LetsGo); }
		}
		if (Part() == LetsGo) { Hold(0); }
		TurnsToHer(TurnsAgain);
		if (Part() == SweepsNow)
		{
			if (IsUnder(HighEnough)) { return true; }
			StrikesUnlessThrown(WayAhead());
		}
		return Row(Moves);
	}

	bool FClassicLeavanthanEgg::BreatheAtHer()
	{
		enum : uint8 { TurnsFirst, SetsOff, TurnsAgain = 4, BreathesNow };
		static constexpr uint8 Moves[]{Turns, Hovers, Hovers, Hovers, Turns, Breathes};
		TurnsToHer(TurnsFirst);
		if (Part() == SetsOff && Begins()) { WantsToBeAbout(-150.0f, 140); }
		TurnsToHer(TurnsAgain);
		if (Part() == BreathesNow) { StrikesUnlessThrown(WayBack()); }
		return Row(Moves);
	}

	bool FClassicLeavanthanEgg::LetBallFall()
	{
		enum : uint8 { TurnsFirst, SetsOff, TurnsAgain = 4, SpitsNow };
		static constexpr uint8 Moves[]{Turns, Hovers, Hovers, Hovers, Turns, SpitsBall, Hovers, Hovers, Hovers};
		constexpr float HighEnough = -200.0f;
		TurnsToHer(TurnsFirst);
		if (Part() == SetsOff && Begins()) { WantsToBeAbout(-350.0f, 150); }
		TurnsToHer(TurnsAgain);
		if (Part() == SpitsNow && IsUnder(HighEnough)) { return true; }
		return Row(Moves);
	}

	bool FClassicLeavanthanEgg::GoUpToHer(float Over, int32 AndUpTo, EMove Does)
	{
		enum : uint8 { TurnsFirst, SetsOff, FliesUp, LetsGo, TurnsAgain };
		const std::array<uint8, 7> Moves{Turns, Hovers, Hovers, Hovers, Turns, Does, Hovers};
		constexpr float Before = 100.0f;
		TurnsToHer(TurnsFirst);
		if (Part() == SetsOff && Begins())
		{
			WantsToBeAbout(Over, AndUpTo);
			if (!IsWithin(Before, 0.0f)) { Hold(WayAhead()); }
		}
		if (Part() == SetsOff || Part() == FliesUp)
		{
			if (!Presses(AnyWay))
			{
				if (Begins()) { Enter(LetsGo); }
			}
			else if (IsWithin(Before, 0.0f)) { Hold(0); }
		}
		if (Part() == LetsGo) { Hold(0); }
		TurnsToHer(TurnsAgain);
		return Row(Moves);
	}

	bool FClassicLeavanthanEgg::ComeDown(bool bAtOnce)
	{
		enum : uint8 { Sinking, TurnsToIt, WaitsThere, RunsNow, TurnsAgain, GoesUp };
		static constexpr uint8 Moves[]{Hovers, Turns, Hovers, RunsAlong, Turns, Hovers};
		constexpr int32 RunsOnceIn = 3;
		if (Part() == Sinking && Begins()) { WantsToBeAt(0.0f); }
		TurnsToHer(TurnsToIt);
		if (Part() == WaitsThere && Begins() && (bAtOnce || Draw() % RunsOnceIn == 0)) { Enter(RunsNow); }
		if (Part() == RunsNow && !bAtOnce) { Press(Strikes); }
		TurnsToHer(TurnsAgain);
		if (Part() == GoesUp && Begins()) { WantsToBeAbout(-100.0f, 90); }
		return Row(Moves);
	}

	namespace
	{
		/** The beats of its hovering: where it is, on its way down or up, there, or on its way along. */
		enum EHovers : uint8 { Decides, StaysAloft, Sinking, Dropping, SittingDown, Sits, TakingOff, FlyingOn, StoppingThere };
	}

	uint8 FClassicLeavanthanEgg::HowItHovers() const
	{
		if (bSits) { return 0.0f <= Height ? Sits : TakingOff; }
		if (0.0f <= Height) { return Sinking; }
		if (Presses(AnyWay)) { return FlyingOn; }
		return Animation() == FliesOn || Animation() == FliesOff ? StoppingThere : StaysAloft;
	}

	bool FClassicLeavanthanEgg::Hover()
	{
		constexpr int32 LetsItselfFall = 10, LeavesGround = 0x12;
		bool bOver = false;
		if (Beat() == Decides) { EnterBeat(HowItHovers()); }
		switch (Beat())
		{
			case StaysAloft:
				if (BeatBegins())
				{
					// One of the ways it idles, which the game takes back at once.
					Play(Draw() % KindsOfIdling);
					Play(Idling);
					break;
				}
				Release(AnyWay);
				FlapsAsItFlies();
				bOver = AnimationOver();
				break;
			case Sinking:
				if (BeatBegins()) { Play(Sinks); }
				if (KeyBegins(LetsItselfFall)) { EnterBeat(Dropping); }
				break;
			case Sits:
				if (BeatBegins()) { Play(Sitting); }
				else { bOver = AnimationOver(); }
				break;
			case TakingOff:
				if (BeatBegins())
				{
					Play(TakesOff);
					bSits = false;
				}
				if (KeyBegins(LeavesGround)) { Flaps(EggFlies); }
				bOver = AnimationOver();
				break;
			case FlyingOn:
				if (BeatBegins()) { Play((Presses() & AnyWay) == WayAhead() ? FliesOn : FliesOff); }
				else if (Presses(AnyWay)) { bOver = AnimationOver(); }
				else if (AnimationOver()) { EnterBeat(StoppingThere); }
				FlapsAsItFlies();
				break;
			default: break;
		}
		if ((Beat() == Sinking || Beat() == Dropping) && Presses(IsDown)) { EnterBeat(SittingDown); }
		if (Beat() == SittingDown)
		{
			if (BeatBegins()) { Play(SitsDown); }
			else if (AnimationOver()) { bOver = bSits = true; }
		}
		if (Beat() == StoppingThere)
		{
			if (BeatBegins()) { Restart(Animation() == FliesOn ? FliesOnEnds : FliesOffEnds); }
			else { bOver = AnimationOver(); }
		}
		bNear = true;
		MoveBy(Beat() == Dropping ? EggDrops : EggFlies);
		return bOver;
	}

	bool FClassicLeavanthanEgg::Bite()
	{
		StrikeWith(EggBlows[EBlow::Bite]);
		Press(Aloft);
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Restart(Biting); }
			bOver = AnimationOver();
		}
		MoveBy(EggStrikes);
		return bOver;
	}

	bool FClassicLeavanthanEgg::ButtAtHer()
	{
		constexpr int32 Lunges = 8;
		constexpr float By = 3.0f;
		StrikeWith(EggBlows[Butt]);
		Press(Aloft);
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				Rest();
				Restart(Butting);
			}
			if (KeyBegins(Lunges))
			{
				Push(By, By);
				Lift(By, By);
			}
			bOver = AnimationOver();
		}
		MoveBy(EggStrikes);
		return bOver;
	}

	bool FClassicLeavanthanEgg::SendRay()
	{
		enum : uint8 { Opens, HoldsOn, Waits, Shuts };
		constexpr int32 LeavesAt = 8, HoldsLongest = 120, GoesFrom = 6, GoesTo = 13;
		constexpr std::size_t OfRay = 1;
		StrikeWith(EggBlows[RayAhead]);
		Press(Aloft);
		bool bOver = false;
		if (Beat() == Opens)
		{
			if (BeatBegins()) { Restart(RayBegins); }
			if (AnimationOver()) { EnterBeat(HoldsOn); }
			else if (KeyBegins(LeavesAt, OfRay)) { LetsOut(FClassicEggPart::HeadOfRay); }
		}
		if (Beat() == HoldsOn && !(Presses(Strikes) && BeatSteps() < HoldsLongest)) { EnterBeat(Waits); }
		if (Beat() == Waits && AnimationOver()) { EnterBeat(Shuts); }
		if (Beat() == Shuts)
		{
			if (BeatBegins())
			{
				Restart(RayEnds);
				GoOn(FClassicEggPart::HeadOfRay, FClassicEggPart::GoesOut);
				GoOn(FClassicEggPart::LinkOfRay, FClassicEggPart::GoesOut);
			}
			GoesIn(GoesFrom, GoesTo);
			bOver = AnimationOver();
		}
		MoveBy(EggStrikes);
		return bOver;
	}

	bool FClassicLeavanthanEgg::Sweep()
	{
		constexpr int32 LeavesAt = 9, GoesFrom = 0x15, GoesTo = 0x1B;
		constexpr std::size_t OfRay = 1;
		StrikeWith(EggBlows[RayDown]);
		Press(Aloft);
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Restart(SweepShows); }
			if (KeyBegins(LeavesAt, OfRay)) { LetsOut(FClassicEggPart::HeadOfSweep); }
			GoesIn(GoesFrom, GoesTo);
			bOver = AnimationOver();
		}
		MoveBy(EggStrikes);
		return bOver;
	}

	bool FClassicLeavanthanEgg::Breathe()
	{
		enum : uint8 { Opens, Shuts = 3 };
		constexpr int32 LeavesAt = 2, TremblesAt = 5, GoesFrom = 0x19, GoesTo = 0x20, SteadyAt = 0x1F;
		constexpr std::size_t OfBreath = 4, OfView = 3, OfEnd = 1;
		constexpr float DrivesBack = -0.15f, DrivesMost = 1.5f;
		StrikeWith(EggBlows[Breath]);
		Press(Aloft);
		bool bOver = false;
		if (Beat() == Opens)
		{
			if (BeatBegins()) { Restart(BreathBegins); }
			if (AnimationOver()) { EnterBeat(Shuts); }
			else
			{
				if (KeyBegins(LeavesAt, OfBreath)) { LetsOut(FClassicEggPart::HeadOfBreath); }
				// Without an end it is never seen.
				if (KeyBegins(TremblesAt, OfView)) { ShakeView({0.0f, 5.0f, 7.0f, 0.99f, -1}); }
			}
		}
		if (Beat() == Shuts)
		{
			if (BeatBegins())
			{
				Restart(BreathEnds);
				GoOn(FClassicEggPart::HeadOfBreath, FClassicEggPart::GoesOut);
				GoOn(FClassicEggPart::LinkOfBreath, FClassicEggPart::GoesOut);
			}
			GoesIn(GoesFrom, GoesTo);
			if (KeyBegins(SteadyAt, OfEnd)) { SteadyView(); }
			bOver = AnimationOver();
		}
		if (Beat() == Opens && 0 < TrackKey(OfView)) { Push(DrivesBack, DrivesMost); }
		MoveBy(EggStrikes);
		return bOver;
	}

	bool FClassicLeavanthanEgg::SpitBall()
	{
		constexpr int32 LeavesAt = 0x18;
		StrikeWith(EggBlows[Ball]);
		Press(Aloft);
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Restart(SpitsBallOut); }
			if (KeyBegins(LeavesAt)) { LetsOut(FClassicEggPart::FallingBall); }
			bOver = AnimationOver();
		}
		MoveBy(EggStrikes);
		return bOver;
	}

	bool FClassicLeavanthanEgg::RunAlong()
	{
		enum : uint8 { IsRunning, Halts };
		constexpr int32 RunsLongest = 210, IsOff = 0xC;
		StrikeWith(EggBlows[RunsIntoHer]);
		bool bOver = false;
		if (Beat() == IsRunning)
		{
			if (BeatBegins()) { Restart(Running); }
			if ((!Presses(Strikes) || RunsLongest < BeatSteps()) && AnimationOver()) { EnterBeat(Halts); }
			if (IsOff < TrackKey())
			{
				Press(WayAhead());
				GoBy(EggRuns);
			}
		}
		if (Beat() == Halts)
		{
			if (BeatBegins()) { Restart(RunEnds); }
			bOver = AnimationOver();
		}
		MoveBy(EggRuns);
		return bOver;
	}

	bool FClassicLeavanthanEgg::Reel()
	{
		constexpr float Higher = 10.0f;
		Press(KeepsFlying);
		bool bOver = false;
		if (BeatBegins())
		{
			FaceStriker();
			ThrowByBlow(0.5f, 1.0f, true, true, {0.5f, 0.0f});
			Restart(Reels);
			EndParts();
		}
		else if (AnimationOver())
		{
			WantsToBeAt(Height - Higher);
			bSits = false;
			bOver = true;
		}
		MoveBy(EggFlies);
		return bOver;
	}

	bool FClassicLeavanthanEgg::FallDown()
	{
		enum : uint8 { Begun, FliesOff, IsDownNow = 4, GetsUp };
		static constexpr int16 Falling[]{0, BlownDown, BlownDown, HitsGround};
		constexpr int32 LiftsCrown = 2;
		using EIs = FClassicEggPart::EIs;
		Press(KeepsFlying);
		if (Beat() == Begun)
		{
			EndParts();
			FaceStriker();
			ThrowByBlow(0.75f, 0.5f, false, true, {0.3f, 0.3f});
			EnterBeat(FliesOff);
			if (FClassicEggPart* const Off = LastAway())
			{
				Off->Becomes(EIs::Crown);
				bCrownOff = true;
			}
			for (const EIs Each : {EIs::HeadOfBreath, EIs::LinkOfBreath, EIs::EndOfBreath}) { GoOn(Each, FClassicEggPart::IsCutOff); }
		}
		if (Beat() < IsDownNow && Blown(Falling)) { EnterBeat(IsDownNow); }
		if (Beat() == IsDownNow)
		{
			if (BeatBegins()) { Restart(LiesThere); }
			if (AnimationOver() && !bCrownOff)
			{
				if (IsDead()) { Leave(0, 0); }
				else { EnterBeat(GetsUp); }
			}
		}
		bool bOver = false;
		if (Beat() == GetsUp)
		{
			if (BeatBegins())
			{
				Restart(Wakes);
				WantsToBeAt(0.0f);
				bSits = true;
			}
			else if (KeyBegins(LiftsCrown)) { TakeCrownAway(); }
			bOver = AnimationOver();
		}
		MoveBy(EggDrops);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicLeavanthanEgg(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicLeavanthanEgg>(World, Flags); }
}

#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		/** What a skulldy strikes with, in the order it is written down. */
		enum ESkulldyBlow : uint8 { OfSword, OfStrongSword, OfSwordStruckOff, OfEye, OfThunder };
		/** Those it calls, each sort counted for itself, whichever skulldy it was. */
		enum ECalled : uint8 { NotCalled, FlingesCalled, BurningsCalled, EyesCalled, GhoulsCalled, SpheresCalled, ThundersCalled, OozesCalled };
		/** How many of each there may be. */
		constexpr std::array<int32, 8> MostOf{0, 6, 6, 3, 6, 1, 5, 3};

		constexpr FClassicArtFiles EyesArt{"WIZERDEYE.MBS", "WIZERDEYE.FTX"}, EffectsArt{"EFFECT.MBS", "EFFECT.FTX"};
		constexpr float Radian = 0.017453292f, QuarterTurn = 1.5707964f, NoEnd = 1e6f, FadesInTwoThirds = 1.0f / 30.0f;

		void PutBeside(FClassicActor& One, const FClassicActor& Of, const std::array<float, 2>& Off)
		{
			One.Face(Of.Side);
			One.Place = {Of.Side * Off[0] + Of.Place[0], Off[1] + Of.Place[1]};
		}
	}

	class FClassicSkulldy;

	/** What a skulldy and its eyes let go: the shot of an eye, a sword and that struck off, a sphere that makes a frog of her, and thunder. */
	class FClassicSkulldyThing final : public FClassicFoe
	{
	public:
		enum EIs : uint8 { EyeShot, Sword, SwordStruckOff, Sphere, ThunderWhereTold, ThunderAbout };
		/** How the swords go at her: one after another straight on, down at once, or turning about in an arc; or they just drop. */
		enum ESwordBeat : uint8 { Appears, IsReady, FallsDown, StandsInGround, ComesOut, RisesAgain, WaitsToFly, Flies, WaitsToTurn, FliesInArc, Drops, FadesAway };

		FClassicSkulldyThing(FClassicWorld& World, const FClassicFlags& Flags, EIs Is) : FClassicFoe(World, Flags, Is == Sword ? OfSwords : Is < Sphere ? OfEyes : OfEffects)
		{
			constexpr FClassicIconFiles EyesIcon{{"WIZERDEYE_ICON.MBS", "WIZERDEYE_ICON.FTX"}, 0}, EffectsIcon{{"EFFECT_ICON.MBS", "EFFECT_ICON.FTX"}, 0};
			constexpr uint8 LayerOfThem = 4;
			SetLayer(LayerOfThem);
			SetState(Is);
			bLeavesArea = bHidesLife = true;
			SetIcon(Is < Sphere ? EyesIcon : EffectsIcon);
			if (Is == Sword || Is == SwordStruckOff) { SetMeets(PlayersBody, AnybodysMark); }
		}

		/** The sword of a number of its row. */
		void IsSwordOf(int32 Number, bool bInStrong)
		{
			constexpr int32 Looks = 3, StandsAtLeast = 60, Later = 20;
			Look = Number % Looks;
			StandsFor = StandsAtLeast + Number * Later;
			WaitsFor = Number * Later;
			bStrong = bInStrong;
		}
		bool Waits() const { return Beat() == IsReady; }
		void Goes(ESwordBeat How) { EnterBeat(How); }

		/** The thunder that comes so many steps later. */
		void ComesAfter(int32 InSteps) { WaitsFor = InSteps; }
		/** Whoever sent it was struck: once its flash is over there is no other. */
		void HasNoMore() { bNoMore = true; }
		bool IsThunder() const { return State() == ThunderWhereTold || State() == ThunderAbout; }
		/** One of these that is thunder (another: null). */
		static FClassicSkulldyThing* AsThunder(FClassicActor& One)
		{
			FClassicCharacter* const Fights = One.AsCharacter();
			if (Fights == nullptr || Fights->AsFoe() == nullptr || Fights->AsFoe()->Kind() != ItsNumber) { return nullptr; }
			auto* const Thing = static_cast<FClassicSkulldyThing*>(Fights);
			return Thing->IsThunder() ? Thing : nullptr;
		}

	private:
		static constexpr uint16 ItsNumber = ClassicFoeKinds::SkulldyThing;
		static constexpr FClassicFoeKind OfEyes{ItsNumber, {100, 100, 10, 60, 13, 0}, EyesArt}, OfEffects{ItsNumber, {100, 100, 10, 60, 13, 0}, EffectsArt};
		/** A blow on one of its swords is heard as one on iron. */
		static constexpr FClassicFoeKind OfSwords{ItsNumber, {100, 100, 10, 60, 13, 0, false, 0xFC}, EyesArt};
		enum EShows : int16 { ShowsSphere = 0x16, ShowsShot = 0x1D, SwordDown = 0x23, SwordInGround = 0x26, SwordOut = 0x29, SwordHangs = 0x2C, ShowsThunder = 0x55 };
		static constexpr float FallsBy = 0.5f, FallsMost = 100.0f, SwordReaches = 50.0f;

		void Reflect() override { Stance.bPassesThrough = true; }
		bool Carry(uint8 Number) override;
		void Choose() override {}
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter&) override;

		void BeShot();
		void BeSword();
		void FlyOn();
		void FlyInArc();
		void BeSphere();
		void BeThunder(bool bAbout);
		void FlashAbout();
		/** It is no longer among those its skulldy holds. */
		void LeavesRow();
		bool FadeIn(float By)
		{
			Fade = std::min(1.0f, Fade + By);
			return 1.0f <= Fade;
		}
		/** It does no more harm, and is gone once it has faded. */
		void FadesOut()
		{
			Stance.bUntouched = true;
			if (FadeAway(FadesInTwoThirds)) { LeaveAtOnce(0, 0); }
		}
		bool IsAtGround() const { return -SwordReaches <= Place[1] + Speed[1] - Ground; }

		int32 Look = 0, StandsFor = 0, WaitsFor = 0;
		bool bStrong = false;
		/** How old a sword is, and for how long it fell. */
		int32 Age = 0, Fell = 0;
		/** Where about her the thunder strikes, of eleven places (the last: nowhere yet), and whether it has met somebody there. */
		static constexpr int32 Columns = 11;
		int32 Column = Columns;
		bool bSpent = false, bNoMore = false;
	};

	/** An eye that flies about her and shoots. */
	class FClassicWizardEye final : public FClassicFoe
	{
	public:
		FClassicWizardEye(FClassicWorld& World, const FClassicFlags& Flags, int32 InVariant) : FClassicFoe(World, Flags, WizardEyes[0]), Variant(InVariant)
		{
			constexpr uint8 LayerOfThem = 5;
			SetLayer(LayerOfThem);
			Press(SlowsAloft);
			// The game draws for how long it lives, and never asks after that.
			Draw();
		}

	private:
		enum EMove : uint8 { GoesAfterHer, StaysThere, Turns, FliesOn, Shoots, WaitsReady, Dies };
		enum EPart : uint8 { TurnsAtFirst, LooksAbout, FliesAbout, ShootsAtHer, RestsAfter };
		enum EShows : int16 { Hovering = 0x17, GoingAcross, GoingUp, LooksUp, LooksDown, Shooting, TurningRound = 0x1E, Struck1, Falling, OnGround };

		EComes ComesBy() const override { return EComes::FromAbove; }
		void Reflect() override { bNear = true; }
		bool Carry(uint8 Number) override;
		void Choose() override { SetState(GoesAfterHer); }
		void Struck(FClassicCharacter* By) override { LoseLife(By, Dies); }

		bool GoAfterHer();
		/** Another way to go: to a place beside her, now and then on her other side. */
		void ChoosesWay();
		bool Stay();
		bool Fly();
		bool Shoot();
		bool Die();

		int32 Variant;
	};

	/** The life a skulldy sends one of the others, a while after. */
	class FClassicSkulldyMends final : public FClassicActor
	{
	public:
		FClassicSkulldyMends(FClassicWorld& World, const FClassicSkulldy& InBy, FClassicCharacter& InWhom, int32 InAfter, float InWithin, float InShare);

	private:
		void Act() override;

		const FClassicSkulldy& By;
		std::weak_ptr<const void> IsThere;
		FClassicCharacter& Whom;
		int32 After;
		float Within, Share;
	};

	/**
	 * The skulldy, a mage: it comes and goes as it likes, has swords stand about, lets clouds go at her, calls thunder down, a sphere
	 * that makes a frog of her and foes of many kinds, and mends those about it.
	 */
	class FClassicSkulldy final : public FClassicFoe
	{
	public:
		FClassicSkulldy(FClassicWorld& World, const FClassicFlags& Flags, uint16 Kind)
			: FClassicFoe(World, Flags, Skulldies[FormOf(Kind)]), Form(FormOf(Kind)), Due(FirstDue())
		{
			constexpr uint8 LayerOfThem = 4;
			// Its art looks left.
			bOtherWay = true;
			SetLayer(LayerOfThem);
			SetState(Comes);
		}

		/** A sword of its row goes its own way. */
		void LetsGoOf(const FClassicSkulldyThing& Which)
		{
			for (FHeldSword& Each : Blades) { if (Each.Sword == &Which) { Each = {}; } }
		}
		float OffTo(const FClassicActor& Whom) const { return FClassicFoe::OffTo(Whom.Place[0]); }

	private:
		enum EForm : uint8 { Common, Weakest, Strong, StrongWithGhouls, Strongest };
		enum EPlan : uint8 { GetsReady = 1, WarpsNear, SendsSwords, LetsCloudsGo, CallsFoes, CallsThunder, CallsSphere, MendsOthers };
		static constexpr std::size_t Plans = 8;
		enum EMove : uint8
		{
			Comes = 0x0A, StaysThere, Turns, ChangesHold, Dies, WarpsStruck, WarpsElse, WarpsHurt, Shoots = 0x13, Swords, Calls, Thunder, Warps, Mends, SendsSphere,
		};
		enum EShows : int16
		{
			Appearing, AppearsWhole, WarpsIn, WarpEnds, StandingFree, TakesStaff, StandingReady, CastsHigh, CastsForOthers, CastsSwords, CastsSphere, CastsClouds,
			TurningRound, WarpsOff, WarpsAway, IsStruck, StruckOver, Thrown = 0x2C, FallsBack, HitsGround, LiesThere,
		};
		enum EWarpBeat : uint8 { IsCaught, WaitsStruck, EndsStruck, GoesOff = 4, IsAway = 6, ComesBack, EndsWarp };
		enum ESwordsBeat : uint8 { ClearsRow, CastsFirst, RowAbove, RowBeside, RowAboutHer, RowInArc, HoldsRow, CastsAgain };

		/** What each form makes of it: how many clouds at a time and rows of them, how fast they are, how many swords, how many it calls
		 * of each at a time, how wide it mends, how often more and how many hundredths. */
		struct FMight
		{
			uint8 Clouds, CloudRows, CloudsFast, Swords;
			uint8 Flinges, Burnings, Eyes, Ghouls, Oozes;
			uint8 MendsWide, MendsMore, MendsBy;
		};
		static constexpr FMight Mights[]{
			{3, 3, 5, 2, 1, 1, 1, 0, 1, 0, 1, 10}, {3, 2, 5, 1, 0, 0, 1, 0, 1, 0, 0, 10}, {5, 5, 8, 4, 3, 3, 1, 0, 3, 1, 3, 20},
			{5, 5, 8, 4, 3, 3, 1, 3, 2, 1, 3, 20}, {5, 5, 10, 4, 2, 2, 2, 0, 3, 1, 3, 20}};
		/** How long after each plan it may follow again: of the weaker forms, and of the stronger. */
		static constexpr std::array<std::array<int32, Plans>, 2> ComesAgain{{{0, 480, 180, 480, 1800, 3600, 4200, 5400}, {0, 3600, 0, 0, 2400, 3000, 4200, 5400}}};
		static constexpr FZone ThunderZone{-1000.0f, -NoEnd, 1000.0f, NoEnd}, CallsZone{-1200.0f, -NoEnd, 1200.0f, NoEnd}, ShotsZone{100.0f, -100.0f, 600.0f, 100.0f},
			SwordsZone{0.0f, -200.0f, 800.0f, 200.0f};
		static constexpr FPoint CloudsFrom{135.0f, -190.0f}, CalledFrom{20.0f, -325.0f};

		static uint8 FormOf(uint16 Kind)
		{
			const auto Found = std::ranges::find(Skulldies, Kind, &FClassicFoeKind::Number);
			return Found == std::end(Skulldies) ? uint8{Weakest} : static_cast<uint8>(Found - std::begin(Skulldies));
		}
		bool IsStrong() const { return Strong <= Form; }
		const FMight& Might() const { return Mights[Form]; }
		const std::array<int32, Plans>& AgainAfter() const { return ComesAgain[IsStrong() ? 1 : 0]; }
		std::array<int32, Plans> FirstDue() const { return AgainAfter(); }

		void Reflect() override;
		bool Carry(uint8 Number) override;
		void Choose() override;
		int32 RestsFor() override;
		void Struck(FClassicCharacter* By) override;

		/** The highest plan whose time has come (none: the first). */
		uint8 HighestDue() const;
		uint8 ChooseAsStrong();

		bool GetReady();
		/** A plan of one move: it turns to her, carries that out as it holds, and rests. */
		bool Cast(uint8 Move);
		bool SendSwords();
		/** The next part, with nothing pressed for the last one and nothing held. */
		void GoesOnFree()
		{
			Next();
			Release(~static_cast<uint32>(Lasting));
			Hold(0);
		}
		bool TurnsAtHer();
		bool RestsAfter();

		/** What it holds as a move begins: which way it is carried out. */
		void HoldsFor(uint8 Move);
		void HoldsForCalls();
		void HoldsForWarp();
		void HoldsForSwords();
		void HoldsToSendSwords();

		bool Come();
		bool Die();
		bool Warp(uint8 How);
		void FindSpot();
		bool Shoot();
		/** What its cast is at: 2, 5 and 8 as a volley begins, 3, 6 and 9 as it ends, 4 and 7 before the next, 10 once it is over; else 0 and 1. */
		int32 CastOfClouds();
		void LetsCloudGo(float Angle);
		bool ShootsAimed();
		bool ShootsFan();
		bool Conjure();
		void ConjureOne();
		void SendRow();
		bool CallFoes();
		bool CallThunder();
		bool CallSphere();
		bool MendThem();

		int32 CountOf(ECalled Which) const;
		int32 RoomFor(ECalled Which) const { return std::max(MostOf[Which] - CountOf(Which), 0); }
		FClassicSkulldyThing& Make(FClassicSkulldyThing::EIs Is, ECalled As = NotCalled)
		{
			auto Made = std::make_unique<FClassicSkulldyThing>(World, Flags, Is);
			Made->CalledAs = As;
			return static_cast<FClassicSkulldyThing&>(World.Add(std::move(Made)));
		}

		struct FHeldSword
		{
			FClassicSkulldyThing* Sword = nullptr;
			std::weak_ptr<const void> IsThere;

			/** One that is gone is in the row until its own next turn. */
			bool Is() const { return !IsThere.expired(); }
		};
		bool AreSwords() const { return std::ranges::any_of(Blades, &FHeldSword::Is); }
		bool AreSwordsReady() const { return std::ranges::all_of(Blades, [](const FHeldSword& Each) { return !Each.Is() || Each.Sword->Waits(); }); }

		uint8 Form;
		/** It has its staff in hand. */
		bool bReady = false;
		/** The step it is at, and when each plan's time comes again. */
		int32 Clock = 0;
		std::array<int32, Plans> Due;
		/** Its last plan, and the last two but for warping near; and how many of them it has chosen. */
		uint8 Last = GetsReady, LastBlow = GetsReady, BlowBefore = GetsReady;
		uint32 Chosen = 0;
		std::array<FHeldSword, 4> Blades;
		/** The step of its cast at which a volley of clouds began (none: below 0). */
		int32 VolleyFrom = -1;
		/** Which of the ghouls is next, and how many its mending reached. */
		uint32 GhoulsSent = 0;
		int32 Reached = 0;
	};

	// What it lets go.

	bool FClassicSkulldyThing::Carry(uint8 Number)
	{
		switch (Number)
		{
			case EyeShot: BeShot(); break;
			case Sword: BeSword(); break;
			case SwordStruckOff:
				Play(SwordHangs);
				StrikeWith(SkulldyBlows[OfSwordStruckOff]);
				if (Fall(FallsBy, FallsMost)) { LeaveAtOnce(0, 0); }
				break;
			case Sphere: BeSphere(); break;
			case ThunderWhereTold: BeThunder(false); break;
			case ThunderAbout: BeThunder(true); break;
			default: break;
		}
		return false;
	}

	void FClassicSkulldyThing::LeavesRow()
	{
		if (Owner != nullptr) { static_cast<FClassicSkulldy*>(Owner)->LetsGoOf(*this); }
		Owner = nullptr;
	}

	void FClassicSkulldyThing::Struck(FClassicCharacter* By)
	{
		if (State() == EyeShot) { return LeaveAtOnce(0, 0); }
		if (State() != Sword || By == nullptr) { return; }
		constexpr int32 MercedesShot = 0x20, MercedesOtherShot = 0x21;
		constexpr float Hard = 8.0f, Lightly = 3.0f, Down = 0.3f, MoreOrLess = 0.1f;
		const bool bByShot = By->Character() == MercedesShot || By->Character() == MercedesOtherShot;
		FaceStriker();
		ThrowByBlow(bByShot ? Hard : Lightly, Down, false, true, {MoreOrLess, MoreOrLess});
		SetState(SwordStruckOff);
		GoOverTo(EClassicTeam::Player);
		SetMeets(FoesBody, 0);
	}

	void FClassicSkulldyThing::HasMet(FClassicCharacter&)
	{
		if (State() < Sphere) { return LeaveAtOnce(0, 0); }
		if (!IsThunder()) { return; }
		// It does no more harm until it strikes again; standing still for the blow it goes on by as much.
		bSpent = true;
		CountBeatAnew(static_cast<uint16>(BeatSteps() + StandsStill()));
	}

	void FClassicSkulldyThing::BeShot()
	{
		enum : uint8 { FliesAtHer, IsSpent };
		StrikeWith(SkulldyBlows[OfEye]);
		if (Beat() == FliesAtHer)
		{
			constexpr int32 FliesFor = 180;
			constexpr float TurnsBy = 0x1.aceeap-6f, WithinTurn = 0x1.921fb6p+0f;
			if (BeatBegins())
			{
				constexpr uint8 OverOthers = 5;
				constexpr int32 LeastAngle = 40, Angles = 11, Speeds = 201;
				constexpr float Hundredths = 100.0f, Least = 3.0f;
				Play(ShowsShot);
				bOtherWay = bNoShadow = true;
				SetLayer(OverOthers);
				const float Angle = static_cast<float>(Draw() % Angles + LeastAngle) * Radian;
				Tilt = Angle * Side;
				const float Fast = static_cast<float>(Draw() % Speeds) / Hundredths + Least;
				AddForward(Cosf(Angle) * Fast);
				Lift(Sinf(Angle) * Fast);
			}
			bNear = true;
			if (Her() != nullptr)
			{
				if (const std::optional<FPoint> At = Her()->MiddleOfBoxes(ClassicBox::Body)) { TurnsFlightTo(*At, TurnsBy, WithinTurn); }
				else { TurnToFlight(); }
			}
			if (Landed() || FliesFor <= BeatSteps()) { EnterBeat(IsSpent); }
		}
		if (Beat() != IsSpent) { return; }
		constexpr float Fades = 0.05f;
		Stance.bUntouched = bGroundless = true;
		if (FadeAway(Fades)) { LeaveAtOnce(0, 0); }
	}

	void FClassicSkulldyThing::BeSword()
	{
		constexpr int32 LastsFor = 600, FallsWith = 0x104;
		StrikeWith(SkulldyBlows[bStrong ? OfStrongSword : OfSword]);
		++Age;
		bNear = true;
		if (Beat() == Appears)
		{
			if (BeatBegins())
			{
				Restart(SwordHangs);
				Fade = 0.0f;
			}
			if (FadeIn(FadesInTwoThirds)) { EnterBeat(IsReady); }
			else { Stance.bHarmless = true; }
		}
		if (Beat() == IsReady)
		{
			if (BeatBegins())
			{
				Rest();
				Play(SwordHangs);
			}
			if (LastsFor <= Age) { EnterBeat(FadesAway); }
		}
		if (Beat() == FallsDown)
		{
			if (BeatBegins())
			{
				Sounds(FallsWith);
				Restart(SwordDown + Look);
			}
			Fall(FallsBy, FallsMost);
			if (IsAtGround())
			{
				Fell = BeatSteps();
				EnterBeat(StandsInGround);
				SetDown(0.0f);
				Place[1] = Ground;
			}
		}
		if (Beat() == StandsInGround)
		{
			if (BeatBegins()) { Restart(SwordInGround + Look); }
			if (BeatSteps() <= StandsFor) { Stance.bHarmless = true; }
			else { EnterBeat(ComesOut); }
		}
		if (Beat() == ComesOut)
		{
			if (BeatBegins()) { Play(SwordOut + Look); }
			if (!AnimationOver()) { Stance.bHarmless = true; }
			else
			{
				EnterBeat(RisesAgain);
				Place[1] -= SwordReaches;
			}
		}
		if (Beat() == RisesAgain)
		{
			if (BeatBegins()) { Play(SwordDown + Look); }
			Lift(-FallsBy, NoEnd);
			if (BeatSteps() <= Fell) { Stance.bHarmless = true; }
			else
			{
				EnterBeat(IsReady);
				Again();
				return;
			}
		}
		if (Beat() == WaitsToFly && WaitsFor < BeatSteps()) { EnterBeat(Flies); }
		if (Beat() == Flies) { FlyOn(); }
		if (Beat() == WaitsToTurn && WaitsFor < BeatSteps()) { EnterBeat(FliesInArc); }
		if (Beat() == FliesInArc) { FlyInArc(); }
		if (Beat() == Drops)
		{
			Stance.bHarmless = true;
			if (BeatBegins())
			{
				Restart(SwordDown + Look);
				LeavesRow();
			}
			Fall(FallsBy, FallsMost);
			if (IsAtGround())
			{
				Play(SwordInGround + Look);
				SetDown(0.0f);
				Place[1] = Ground;
				if (FadeAway(FadesInTwoThirds)) { LeaveAtOnce(0, 0); }
			}
		}
		if (Beat() == FadesAway)
		{
			Stance.bHarmless = true;
			if (BeatBegins())
			{
				Play(SwordHangs);
				LeavesRow();
			}
			FadesOut();
		}
	}

	void FClassicSkulldyThing::FlyOn()
	{
		constexpr int32 FliesFor = 180, FliesWith = 0x102;
		constexpr float Pushed = 0.3f, Most = 8.0f;
		if (BeatBegins())
		{
			Sounds(FliesWith);
			Play(SwordDown + Look);
			LeavesRow();
			Face(SideOf(HerX()));
		}
		Push(Pushed, Most);
		TurnsFlightTo({Place[0] + Speed[0], Place[1] + Speed[1]}, QuarterTurn, QuarterTurn);
		Tilt -= Side * QuarterTurn;
		if (FliesFor < BeatSteps()) { FadesOut(); }
	}

	void FClassicSkulldyThing::FlyInArc()
	{
		constexpr int32 FliesFor = 180, Quickens = 90, FliesWith = 0x102;
		constexpr float EachStep = -1.5f, AtFirst = 30.0f, Farthest = -150.0f, Slowest = 8.0f, Faster = 7.0f, Then = 10.0f;
		if (BeatBegins())
		{
			Sounds(FliesWith);
			Play(SwordDown + Look);
			LeavesRow();
			Face(SideOf(HerX()));
		}
		bGroundless = true;
		const int32 Gone = BeatSteps();
		const float Degrees = std::max(Farthest, static_cast<float>(Gone) * EachStep - AtFirst);
		const float Fast = Gone < Quickens ? static_cast<float>(Gone) / static_cast<float>(Quickens) * Faster + Slowest : Then;
		const float Angle = Degrees * Side * Radian;
		Tilt = Angle;
		Speed = {-(Sinf(Angle) * Fast), Cosf(Angle) * Fast};
		if (FliesFor < Gone) { FadesOut(); }
	}

	void FClassicSkulldyThing::BeSphere()
	{
		enum : uint8 { SlowsHer, Turns };
		constexpr float Reach = 75.0f;
		bGrips = true;
		FClassicCharacter* const She = Her();
		const bool bInIt = She != nullptr && !She->IsOffGround() && OffHer() <= Reach;
		if (Beat() == SlowsHer)
		{
			constexpr uint8 OverOthers = 6;
			constexpr int32 SlowsFor = 120;
			constexpr float Slower = 0.8f;
			if (BeatBegins())
			{
				Play(ShowsSphere);
				SetLayer(OverOthers);
				bNoShadow = true;
			}
			if (SlowsFor <= BeatSteps()) { EnterBeat(Turns); }
			else if (bInIt) { She->Speed[0] = She->Speed[0] < 0.0f ? -(std::fabs(She->Speed[0]) * Slower) : std::fabs(She->Speed[0]) * Slower; }
		}
		if (Beat() != Turns) { return; }
		constexpr int32 SeenFor = 60;
		constexpr float Fades = 1.0f / 180.0f;
		if (BeatBegins() && bInIt) { She->Worsen(EClassicAilment::Frog, 1); }
		if (SeenFor < BeatSteps() && FadeAway(Fades)) { LeaveAtOnce(0, 0); }
	}

	void FClassicSkulldyThing::BeThunder(bool bAbout)
	{
		enum : uint8 { IsToCome, Strikes };
		constexpr int32 LastsFor = 600, StrikesEvery = 100;
		constexpr float TooFar = 500.0f;
		StrikeWith(SkulldyBlows[OfThunder]);
		bGrips = true;
		// Between its flashes, when it can end.
		bool bBetween = false;
		if (Beat() == IsToCome)
		{
			if (BeatBegins())
			{
				constexpr uint8 OverOthers = 6;
				bHidden = bNoShadow = true;
				SetLayer(OverOthers);
				Face(static_cast<float>((Draw() & 1) * 2 - 1));
				Goal = Her() != nullptr ? Her()->Place : Place;
				Column = Columns;
				Until = LastsFor;
			}
			if (BeatSteps() < WaitsFor) { bBetween = true; }
			else { EnterBeat(Strikes); }
		}
		if (Beat() == Strikes)
		{
			if (BeatBegins())
			{
				bHidden = false;
				if (bAbout) { FlashAbout(); }
				constexpr float Smaller = 0.9f, Larger = 1.1f, Leans = 8.0f;
				Face(-Side);
				Scale[0] = Between(Smaller, Larger);
				Scale[1] = Between(Smaller, Larger);
				Tilt = Between(-Leans, Leans) * Radian;
				Restart(ShowsThunder);
				bSpent = false;
			}
			const bool bOver = AnimationOver();
			if (!bAbout)
			{
				if (bOver) { bNoMore = bBetween = true; }
			}
			else
			{
				if (bOver) { bHidden = true; }
				bBetween = bBetween || bHidden;
				if (StrikesEvery <= BeatSteps())
				{
					EnterBeat(Strikes);
					Again();
					bBetween = true;
				}
			}
		}
		if (bAbout && !bNoMore && TooFar < std::fabs(HerX() - Goal[0])) { bNoMore = true; }
		if (Until == 0 || --Until == 0) { bNoMore = true; }
		if (bBetween && bNoMore) { LeaveAtOnce(0, 0); }
		if (bSpent) { Stance.bHarmless = true; }
	}

	void FClassicSkulldyThing::FlashAbout()
	{
		constexpr int32 Tries = 5, MiddleColumn = 5;
		constexpr float Apart = 100.0f;
		const auto IsTaken = [this](const auto& Actor)
		{
			const FClassicSkulldyThing* const Other = AsThunder(*Actor);
			return Other != nullptr && Other != this && Other->Column == Column;
		};
		for (int32 Tried = 0; Tried < Tries; ++Tried)
		{
			Column = Draw() % Columns;
			if (std::ranges::none_of(World.Listed(), IsTaken)) { break; }
		}
		Place = {static_cast<float>(Column - MiddleColumn) * Apart + Goal[0], Goal[1]};
	}

	// The eye.

	bool FClassicWizardEye::Carry(uint8 Number)
	{
		switch (Number)
		{
			case GoesAfterHer: return GoAfterHer();
			case StaysThere: return Stay();
			case Turns:
				MoveBy(EyeMoves);
				return TurnsAbout(TurningRound);
			case FliesOn: return Fly();
			case Shoots: return Shoot();
			case WaitsReady:
				Press(Strikes);
				return Stay();
			case Dies: return Die();
			default: return false;
		}
	}

	bool FClassicWizardEye::GoAfterHer()
	{
		static constexpr uint8 Moves[]{Turns, StaysThere, FliesOn, Shoots, WaitsReady};
		TurnsToHer(TurnsAtFirst);
		if (Part() == FliesAbout)
		{
			constexpr int32 AtMost = 300, LooksEvery = 30, ShootsOnceIn = 10;
			if (AtMost <= Steps()) { Enter(ShootsAtHer); }
			if (SideOf(HerX()) * Side < 0.0f) { Enter(RestsAfter); }
			else if (Steps() % LooksEvery == 0)
			{
				if (Draw() % ShootsOnceIn == 0) { Enter(ShootsAtHer); }
				else { ChoosesWay(); }
			}
		}
		return Row(Moves);
	}

	void FClassicWizardEye::ChoosesWay()
	{
		constexpr int32 BeyondOnceIn = 5, Nearest = 200, Farther = 200, Heights = 150;
		constexpr float OverGround = 200.0f;
		const bool bBeyond = Draw() % BeyondOnceIn == 0;
		const float Off = static_cast<float>(Draw() % Farther + Nearest), Way = SideOf(HerX());
		const float X = HerX() + (bBeyond ? Way * Off : -(Way * Off));
		Goal = {X - Place[0], Ground - OverGround - static_cast<float>(Draw() % Heights) - Place[1]};
	}

	bool FClassicWizardEye::Stay()
	{
		bool bOver = false;
		if (BeatBegins())
		{
			constexpr int32 LooksOnceIn = 5;
			if (Animation() == Hovering && Draw() % LooksOnceIn == 0) { Play((Draw() & 1) == 0 ? LooksDown : LooksUp); }
			else { Play(Hovering); }
		}
		else { bOver = AnimationOver(); }
		MoveBy(EyeMoves);
		return bOver;
	}

	bool FClassicWizardEye::Fly()
	{
		enum : uint8 { Coasts, IsPushed };
		constexpr int32 EachFor = 20;
		Play(std::fabs(Goal[0]) <= std::fabs(Goal[1]) ? GoingUp : GoingAcross);
		if (Beat() == Coasts && EachFor <= BeatSteps()) { EnterBeat(IsPushed); }
		if (Beat() == IsPushed)
		{
			constexpr float NoLength = 1.1920929e-07f;
			const float Long = std::sqrt(Goal[0] * Goal[0] + Goal[1] * Goal[1]);
			Goal = Long < NoLength ? FPoint{} : FPoint{1.0f / Long * Goal[0], 1.0f / Long * Goal[1]};
			Push(Goal[0] * EyeMoves.Gain * Side, EyeMoves.Most);
			Lift(Goal[1] * EyeMoves.Lifts, EyeMoves.MostLift);
			if (EachFor <= BeatSteps()) { EnterBeat(Coasts); }
		}
		const bool bNowhere = std::sqrt(Goal[0] * Goal[0] + Goal[1] * Goal[1]) == 0.0f;
		MoveBy(EyeMoves);
		return bNowhere;
	}

	bool FClassicWizardEye::Shoot()
	{
		constexpr int32 LetsGoAt = 7;
		constexpr FPoint Pupil{45.0f, 10.0f};
		bool bOver = false;
		if (BeatBegins()) { Restart(Shooting); }
		else { bOver = AnimationOver(); }
		if (KeyBegins(LetsGoAt)) { PutBeside(World.Add(std::make_unique<FClassicSkulldyThing>(World, Flags, FClassicSkulldyThing::EyeShot)), *this, Pupil); }
		MoveBy(EyeMoves);
		return bOver;
	}

	bool FClassicWizardEye::Die()
	{
		static constexpr int16 Falls[]{Struck1, Falling, Falling, OnGround};
		const bool bOver = Blown(Falls);
		if (0 < Beat() && Beat() < std::size(Falls)) { Press(FallsNow); }
		if (bOver) { LeaveAtOnce(Variant == 0 ? 1 : 0, Variant == 0 ? 1 : 0); }
		MoveBy(EyeMoves);
		return bOver;
	}

	// Its mending.

	FClassicSkulldyMends::FClassicSkulldyMends(
		FClassicWorld& World, const FClassicSkulldy& InBy, FClassicCharacter& InWhom, int32 InAfter, float InWithin, float InShare)
		: FClassicActor(World), By(InBy), IsThere(InBy.Presence()), Whom(InWhom), After(InAfter), Within(InWithin), Share(InShare)
	{
		bBody = false;
		bNoShadow = true;
	}

	void FClassicSkulldyMends::Act()
	{
		bGone = IsThere.expired() || By.bGone || Whom.bGone;
		if (bGone || (After != 0 && --After != 0)) { return; }
		if (By.OffTo(Whom) <= Within) { Whom.Mend(TruncateToInt32(static_cast<float>(Whom.MostLife()) * Share)); }
		bGone = true;
	}

	// The skulldy.

	void FClassicSkulldy::Reflect()
	{
		Stance.bPassesThrough = bGrips = true;
		if (IsStrong()) { Stance.bNeverHalts = Stance.bUnmarked = true; }
		++Clock;
	}

	int32 FClassicSkulldy::CountOf(ECalled Which) const
	{
		return static_cast<int32>(std::ranges::count_if(World.Listed(), [Which](const auto& Actor)
		{
			const FClassicCharacter* const Fights = Actor->bGone ? nullptr : Actor->AsCharacter();
			const FClassicFoe* const Foe = Fights == nullptr ? nullptr : Fights->AsFoe();
			return Foe != nullptr && Foe->CalledAs == Which;
		}));
	}

	uint8 FClassicSkulldy::HighestDue() const
	{
		for (std::size_t Plan = Plans; GetsReady < Plan; --Plan)
		{
			if (Due[Plan - 1] <= Clock) { return static_cast<uint8>(Plan); }
		}
		return GetsReady;
	}

	uint8 FClassicSkulldy::ChooseAsStrong()
	{
		if (!bReady) { return GetsReady; }
		if (Last == SendsSwords) { return WarpsNear; }
		++Chosen;
		if (LastBlow != SendsSwords) { return SendsSwords; }
		if (BlowBefore != SendsSwords) { return HighestDue(); }
		const auto Left = [this](std::size_t Plan) { return std::max(Due[Plan - 1] - Clock, 0); };
		uint8 Next = LetsCloudsGo;
		int32 Least = Left(MendsOthers);
		for (uint8 Plan = MendsOthers; LetsCloudsGo <= Plan; --Plan)
		{
			if (Least <= Left(Plan)) { continue; }
			Next = Plan;
			Least = Left(Plan);
		}
		return Next;
	}

	void FClassicSkulldy::Choose()
	{
		Due[Last - 1u] = AgainAfter()[Last - 1u] + Clock;
		Last = IsStrong() ? ChooseAsStrong() : HighestDue();
		if (Last != WarpsNear)
		{
			BlowBefore = LastBlow;
			LastBlow = Last;
		}
		SetState(Last);
	}

	int32 FClassicSkulldy::RestsFor()
	{
		constexpr int32 AfterWarp = 10, Longest = 30, Less = 10, LessWhenWeak = 15;
		constexpr float Half = 0.5f;
		if (Last == WarpsNear) { return AfterWarp; }
		if (Half <= ShareOfLife()) { return Longest - static_cast<int32>(Pick({3, 2, 1})) * Less; }
		return Longest - static_cast<int32>(Pick({1, 2, 3})) * LessWhenWeak;
	}

	void FClassicSkulldy::Struck(FClassicCharacter* By)
	{
		if (By != nullptr && BlowTaken() != nullptr)
		{
			const FClassicFoe* const Foe = By->AsFoe();
			if (Foe != nullptr && Foe->Kind() == ClassicFoeKinds::SkulldyThing)
			{
				LoseLife(By, NoState);
				SetState(IsDead() ? Dies : WarpsStruck);
			}
			else if (Stance.bStandsThrough) { LoseLife(By, Dies); }
			else
			{
				if (!IsStrong()) { LoseLife(By, NoState); }
				SetState(Form == Weakest ? WarpsStruck : WarpsHurt);
				if (IsDead()) { SetState(Dies); }
			}
		}
		if (State() < Dies || WarpsHurt < State()) { return; }
		for (const auto& Actor : World.Listed())
		{
			FClassicSkulldyThing* const Thing = FClassicSkulldyThing::AsThunder(*Actor);
			if (Thing != nullptr && Thing->Owner == this) { Thing->HasNoMore(); }
		}
	}

	bool FClassicSkulldy::Carry(uint8 Number)
	{
		switch (Number)
		{
			case GetsReady: return GetReady();
			case WarpsNear: return Cast(Warps);
			case SendsSwords: return SendSwords();
			case LetsCloudsGo: return Cast(Shoots);
			case CallsFoes: return Cast(Calls);
			case CallsThunder: return Cast(Thunder);
			case CallsSphere: return Cast(SendsSphere);
			case MendsOthers: return Cast(Mends);
			case Comes: return Come();
			case StaysThere:
			{
				bool bOver = false;
				if (BeatBegins()) { Play(bReady ? StandingReady : StandingFree); }
				else { bOver = AnimationOver(); }
				MoveBy(SkulldyMoves);
				return bOver;
			}
			case Turns:
			{
				const bool bOver = TurnsAbout(TurningRound);
				if (bOver && BeatSteps() != 0) { bReady = true; }
				MoveBy(SkulldyMoves);
				return bOver;
			}
			case ChangesHold:
				if (BeatBegins())
				{
					Restart(TakesStaff);
					return false;
				}
				if (!AnimationOver()) { return false; }
				bReady = !bReady;
				return true;
			case Dies: return Die();
			case WarpsStruck:
			case WarpsElse:
			case WarpsHurt:
			case Warps: return Warp(Number);
			case Shoots: return Shoot();
			case Swords: return Conjure();
			case Calls: return CallFoes();
			case Thunder: return CallThunder();
			case Mends: return MendThem();
			case SendsSphere: return CallSphere();
			default: return false;
		}
	}

	// Its plans.

	bool FClassicSkulldy::GetReady()
	{
		enum : uint8 { Looks, Waits, TakesIt, TurnsToHerNow, RestsThen };
		static constexpr uint8 Moves[]{0, StaysThere, ChangesHold, Turns, StaysThere};
		if (Part() == Looks) { Enter(bReady ? TurnsToHerNow : Waits); }
		if (Part() == Waits)
		{
			constexpr float Least = 10.0f, Most = 80.0f;
			if (Begins()) { Until = TruncateToInt32(Between(Least, Most)); }
			if (Until <= Steps()) { Enter(TakesIt); }
		}
		TurnsToHer(TurnsToHerNow);
		if (Part() == RestsThen && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicSkulldy::TurnsAtHer()
	{
		if (Begins() && Her() != nullptr) { Press(WayTo(HerX())); }
		return Carry(Turns);
	}

	bool FClassicSkulldy::RestsAfter() { return HasRested() || Carry(StaysThere); }

	bool FClassicSkulldy::Cast(uint8 Move)
	{
		enum : uint8 { LooksAtHer, Casts, RestsThen };
		if (Part() == LooksAtHer && TurnsAtHer()) { GoesOnFree(); }
		if (Part() == Casts)
		{
			// Where it warps to it settles as long as it is away.
			if (Move == Warps ? Beat() == IsAway : Begins()) { HoldsFor(Move); }
			if (Carry(Move)) { GoesOnFree(); }
		}
		return Part() == RestsThen && RestsAfter();
	}

	bool FClassicSkulldy::SendSwords()
	{
		enum : uint8 { LooksAtHer, Casts, RestsThen };
		if (Part() == LooksAtHer && TurnsAtHer()) { GoesOnFree(); }
		if (Part() == Casts)
		{
			if (Begins()) { HoldsForSwords(); }
			if (Beat() == HoldsRow && AreSwords() && AreSwordsReady()) { HoldsToSendSwords(); }
			if (Carry(Swords)) { GoesOnFree(); }
		}
		return Part() == RestsThen && RestsAfter();
	}

	void FClassicSkulldy::HoldsFor(uint8 Move)
	{
		Hold(0);
		switch (Move)
		{
			case Shoots:
				if (HasHerIn(ShotsZone)) { Hold(AnyWay); }
				break;
			case Calls: return HoldsForCalls();
			case Thunder:
			{
				const FZone::EWhere Where = WhereIn(ThunderZone);
				if (Where != FZone::Far && Where != FZone::Near) { Hold(GoesDown); }
				break;
			}
			case Warps: return HoldsForWarp();
			default: break;
		}
	}

	void FClassicSkulldy::HoldsForCalls()
	{
		/** How much rather it calls flinges and burnings, eyes, and ghouls and oozes, by where she is. */
		static constexpr std::array<std::array<float, 3>, FZone::HowMany> Rather{
			{{1.0f, 5.0f, 3.0f}, {1.0f, 5.0f, 3.0f}, {2.0f, 3.0f, 1.8f}, {3.0f, 2.0f, 1.5f}, {3.0f, 1.0f, 2.0f}, {3.0f, 1.0f, 2.0f}, {3.0f, 1.0f, 2.0f}}};
		const std::array<float, 3>& By = Rather[WhereIn(CallsZone)];
		const int32 OfFlinges = RoomFor(FlingesCalled), OfBurnings = RoomFor(BurningsCalled), OfGhouls = RoomFor(GhoulsCalled), OfOozes = RoomFor(OozesCalled);
		const auto Much = [&By](std::size_t Which, int32 Room) { return TruncateToInt32(By[Which] * static_cast<float>(Room)); };
		switch (Pick({Much(0, OfFlinges + OfBurnings), Much(1, RoomFor(EyesCalled)), Much(2, OfGhouls + OfOozes)}))
		{
			case 0:
				if (Pick({OfFlinges, OfBurnings}) == 1) { Hold(GoesUp); }
				break;
			case 1: Hold(GoesDown); break;
			default: Hold(Pick({OfGhouls, OfOozes}) == 1 ? static_cast<uint32>(StrikesElse) : static_cast<uint32>(AnyWay)); break;
		}
	}

	void FClassicSkulldy::HoldsForWarp()
	{
		if (Her() == nullptr) { return; }
		const bool bRight = 0.0f < Her()->Side;
		const uint32 Before = bRight ? GoesRight : GoesLeft, Behind = bRight ? GoesLeft : GoesRight;
		const std::array<uint32, 4> Spots{Before | GoesDown, Behind | GoesDown, Before | GoesUp, Behind | GoesUp};
		Hold(Spots[IsStrong() ? Chosen % Spots.size() : Pick({1, 1, 1, 1})]);
	}

	void FClassicSkulldy::HoldsForSwords()
	{
		static constexpr uint32 Ways[]{GoesUp, GoesDown, AnyWay, 0};
		std::size_t Way = 0;
		switch (WhereIn(SwordsZone))
		{
			case FZone::Beyond: Way = Pick({0, 0, 3, 2}); break;
			case FZone::Farthest: Way = Pick({0, 1, 2, 2}); break;
			case FZone::Far: Way = Pick({1, 1, 1, 1}); break;
			case FZone::Near: Way = Pick({1, 1, 0, 2}); break;
			case FZone::Nearest: Way = Pick({1, 2, 0, 3}); break;
			case FZone::TooNear: Way = Pick({0, 3, 0, 2}); break;
			default: break;
		}
		Hold(Ways[Way]);
	}

	void FClassicSkulldy::HoldsToSendSwords()
	{
		static constexpr uint32 Ways[]{0, GoesDown, AnyWay};
		std::size_t Way = 0;
		if (Presses(Strikes)) { Way = Pick({3, 0, 4}); }
		else if (Presses(GoesUp)) { Way = Pick({0, 3, 1}); }
		else if (Presses(GoesDown)) { Way = Pick({3, 0, 1}); }
		else { Way = Presses(AnyWay) ? Pick({1, 4, 2}) : Pick({3, 0, 1}); }
		Hold(Strikes | Ways[Way]);
	}

	// Its moves.

	bool FClassicSkulldy::Come()
	{
		enum : uint8 { Rises, IsWhole };
		Stance.bNeverAils = true;
		if (Beat() == Rises)
		{
			if (BeatBegins())
			{
				if (Her() != nullptr) { Face(SideOf(HerX())); }
				Restart(Appearing);
				bReady = false;
			}
			if (AnimationOver()) { EnterBeat(IsWhole); }
		}
		if (Beat() != IsWhole) { return false; }
		if (BeatBegins()) { Restart(AppearsWhole); }
		return AnimationOver();
	}

	bool FClassicSkulldy::Die()
	{
		enum : uint8 { FliesOff, FallsOver, Hits, Lies };
		bGrips = false;
		Stance.bNeverAils = true;
		Press(FallsNow | SlowsDownNow);
		if (Beat() == FliesOff)
		{
			if (BeatBegins())
			{
				FaceStriker();
				ThrowByBlow(1.0f, 1.0f, false, true);
				Restart(Thrown);
			}
			else if (AnimationOver()) { EnterBeat(FallsOver); }
		}
		if (Beat() == FallsOver)
		{
			if (BeatBegins()) { Restart(FallsBack); }
			if (Presses(IsDown)) { EnterBeat(Hits); }
		}
		if (Beat() == Hits)
		{
			if (BeatBegins()) { Restart(HitsGround); }
			else if (AnimationOver()) { EnterBeat(Lies); }
		}
		if (Beat() == Lies)
		{
			constexpr int32 LiesFor = 60;
			if (BeatBegins()) { Restart(LiesThere); }
			else if (LiesFor <= BeatSteps())
			{
				if (Form == Common) { Leave(4, 3); }
				else if (Form == Weakest) { Leave(1, 1); }
				else { Leave(0, 0); }
			}
		}
		MoveBy(SkulldyMoves);
		return false;
	}

	void FClassicSkulldy::FindSpot()
	{
		constexpr float NearOff = 600.0f, FarOff = 1000.0f;
		if (Her() == nullptr) { return; }
		float Off = 0.0f;
		if (Presses(GoesUp | GoesDown | AnyWay)) { Off = (Presses(GoesUp) ? FarOff : NearOff) * (Presses(GoesLeft) ? -1.0f : 1.0f); }
		else
		{
			constexpr std::array<float, 4> Offs{NearOff, -NearOff, FarOff, -FarOff};
			Off = Her()->Side * Offs[Pick({1, 1, 1, 1})];
		}
		Place[0] = HerX() + Off;
		Place[1] = World.Floors.At(World.Within(Place[0])).value_or(0.0f);
		Face(SideOf(HerX()));
	}

	bool FClassicSkulldy::Warp(uint8 How)
	{
		bGrips = false;
		Stance.bNeverAils = true;
		Press(FallsNow | SlowsDownNow);
		MoveBy(SkulldyMoves);
		if (How == WarpsStruck)
		{
			if (Beat() < GoesOff)
			{
				Stance.bNeverHalts = Stance.bUnmarked = false;
				Stance.bStandsThrough = true;
			}
		}
		else if (How != Warps) { Stance.bUnhurt = true; }
		if (Beat() == IsCaught)
		{
			if (BeatBegins())
			{
				if (How == WarpsHurt) { EnterBeat(GoesOff); }
				else { Restart(How == Warps ? WarpsOff : IsStruck); }
			}
			else if (AnimationOver()) { EnterBeat(How == WarpsStruck ? WaitsStruck : How == WarpsElse ? EndsStruck : GoesOff); }
		}
		if (Beat() == WaitsStruck)
		{
			constexpr int32 WaitsFor = 30;
			if (WaitsFor < BeatSteps()) { EnterBeat(EndsStruck); }
		}
		if (Beat() == EndsStruck)
		{
			if (BeatBegins()) { Restart(StruckOver); }
			else if (AnimationOver()) { EnterBeat(GoesOff); }
		}
		if (Beat() == GoesOff)
		{
			if (BeatBegins()) { Restart(WarpsAway); }
			else if (AnimationOver()) { EnterBeat(IsAway); }
		}
		if (Beat() == IsAway)
		{
			constexpr int32 AwayFor = 60;
			if (BeatBegins()) { bHidden = true; }
			if (AwayFor <= BeatSteps()) { EnterBeat(ComesBack); }
		}
		if (Beat() == ComesBack)
		{
			if (BeatBegins())
			{
				FindSpot();
				bHidden = false;
				Restart(WarpsIn);
				return false;
			}
			if (AnimationOver()) { EnterBeat(EndsWarp); }
		}
		if (Beat() != EndsWarp) { return false; }
		if (BeatBegins())
		{
			Restart(WarpEnds);
			return false;
		}
		if (!AnimationOver()) { return false; }
		bReady = true;
		return true;
	}

	bool FClassicSkulldy::Shoot()
	{
		enum : uint8 { Looks, InFan, Aimed };
		if (Beat() == Looks) { EnterBeat(Presses(AnyWay) ? Aimed : InFan); }
		return Beat() == InFan ? ShootsFan() : ShootsAimed();
	}

	int32 FClassicSkulldy::CastOfClouds()
	{
		constexpr int32 IsOver = 10;
		static constexpr std::array<int32, 8> Keys{0x09, 0x15, 0x16, 0x1B, 0x27, 0x28, 0x2E, 0x3A};
		const bool bNew = BeatBegins();
		if (bNew) { Restart(CastsClouds); }
		if (AnimationOver()) { return IsOver; }
		int32 At = bNew ? 0 : 1;
		for (std::size_t Index = 0; Index < Keys.size(); ++Index) { if (KeyBegins(Keys[Index])) { At = static_cast<int32>(Index) + 2; } }
		return At;
	}

	void FClassicSkulldy::LetsCloudGo(float Angle)
	{
		FClassicActor& Cloud = World.Add(MakeClassicCloud(World, Flags));
		PutBeside(Cloud, *this, CloudsFrom);
		const float Across = Cosf(Angle) * Side, Down = Sinf(Angle);
		const float Much = static_cast<float>(Might().CloudsFast) / std::sqrt(Across * Across + Down * Down);
		Cloud.Speed = {Across * Much, Down * Much};
	}

	bool FClassicSkulldy::ShootsFan()
	{
		constexpr int32 RowsEvery = 8;
		static constexpr std::array<float, 5> Angles{0.0f, 0.34906584f, 0.7853982f, 0.13962634f, 0.5235988f};
		switch (CastOfClouds())
		{
			case 4: case 7: case 10: return true;
			case 2: case 5: case 8: VolleyFrom = BeatSteps(); break;
			case 1: break;
			default: VolleyFrom = -1; break;
		}
		if (VolleyFrom < 0) { return false; }
		const int32 Gone = BeatSteps() - VolleyFrom;
		if (Gone % RowsEvery != 0 || Might().CloudRows <= Gone / RowsEvery) { return false; }
		const float Angle = Angles[static_cast<std::size_t>(Gone / RowsEvery)];
		LetsCloudGo(-Angle);
		if (Gone != 0) { LetsCloudGo(Angle); }
		return false;
	}

	bool FClassicSkulldy::ShootsAimed()
	{
		constexpr float Close = 600.0f, Steepest = 1.0471976f, Apart = 0.06981317f, Slower = -0.05f;
		/** Of the way she stands high, over and under the middle of her, where those from afar go. */
		static constexpr std::array<float, 5> Heights{0.0f, 0.9f, -0.9f, 1.5f, -1.5f};
		switch (CastOfClouds())
		{
			case 2: case 5: case 8: break;
			case 4: return Form == Weakest;
			case 7: return !IsStrong();
			case 10: return true;
			default: return false;
		}
		if (Her() == nullptr) { return false; }
		const FPoint At = Her()->Middle();
		const float Feet = Her()->Place[1];
		const FPoint Way{At[0] - (Side * CloudsFrom[0] + Place[0]), At[1] - (CloudsFrom[1] + Place[1])};
		const float Off = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
		const float Aim = std::min(Steepest, std::max(-Steepest, Atan2f(Way[1], Side * Way[0])));
		for (int32 Index = 0; Index < Might().Clouds; ++Index)
		{
			FClassicActor& Cloud = World.Add(MakeClassicCloud(World, Flags));
			PutBeside(Cloud, *this, CloudsFrom);
			const int32 Pair = (Index + 1) / 2;
			FPoint Goes{};
			if (Off <= Close)
			{
				const float Angle = Index == 0 ? Aim : static_cast<float>((Index % 2 == 0 ? -1 : 1) * Pair) * Apart + Aim;
				Goes = {Cosf(Angle) * Side, Sinf(Angle)};
			}
			else { Goes = {At[0] - Cloud.Place[0], Heights[static_cast<std::size_t>(Index)] * (At[1] - Feet) + At[1] - Cloud.Place[1]}; }
			const float Much = (static_cast<float>(Pair) * Slower + 1.0f) * static_cast<float>(Might().CloudsFast) / std::sqrt(Goes[0] * Goes[0] + Goes[1] * Goes[1]);
			Cloud.Speed = {Much * Goes[0], Much * Goes[1]};
		}
		return false;
	}

	bool FClassicSkulldy::Conjure()
	{
		constexpr int32 LetsGoAt = 9, IsDone = 0x15;
		if (Beat() == ClearsRow)
		{
			Blades = {};
			EnterBeat(CastsFirst);
		}
		if (Beat() == CastsFirst)
		{
			if (BeatBegins()) { Restart(CastsSwords); }
			if (!AnimationOver() && KeyBegins(LetsGoAt) && !KeyBegins(IsDone))
			{
				if (!IsStrong() && Presses(GoesUp)) { EnterBeat(RowAbove); }
				else if (Presses(GoesDown)) { EnterBeat(RowBeside); }
				else { EnterBeat(!IsStrong() && Presses(AnyWay) ? RowAboutHer : RowInArc); }
				if (Her() != nullptr) { Goal = Her()->Place; }
			}
		}
		if (RowAbove <= Beat() && Beat() <= RowInArc)
		{
			ConjureOne();
			if (AnimationOver()) { EnterBeat(HoldsRow); }
		}
		if (Beat() == HoldsRow)
		{
			if (BeatBegins()) { Restart(StandingReady); }
			if (!AreSwords()) { return true; }
			if (AreSwordsReady() && Presses(Strikes)) { EnterBeat(CastsAgain); }
		}
		if (Beat() == CastsAgain)
		{
			if (BeatBegins()) { Restart(CastsSwords); }
			if (AnimationOver())
			{
				EnterBeat(HoldsRow);
				Again();
			}
			else if (KeyBegins(LetsGoAt) && !KeyBegins(IsDone)) { SendRow(); }
		}
		return false;
	}

	void FClassicSkulldy::ConjureOne()
	{
		constexpr int32 Every = 15;
		/** Where the swords of each row come, across from the middle of it and over the ground. */
		static constexpr std::array<std::array<FPoint, 4>, 4> Rows{{
			{{{100.0f, -275.0f}, {300.0f, -275.0f}, {200.0f, -300.0f}, {400.0f, -300.0f}}},
			{{{-120.0f, -80.0f}, {75.0f, -250.0f}, {-75.0f, -250.0f}, {120.0f, -80.0f}}},
			{{{-180.0f, -250.0f}, {180.0f, -250.0f}, {250.0f, -150.0f}, {-250.0f, -150.0f}}},
			{{{140.0f, -75.0f}, {80.0f, -225.0f}, {160.0f, -150.0f}, {100.0f, -300.0f}}},
		}};
		if (BeatSteps() % Every != 0 || Might().Swords <= BeatSteps() / Every || static_cast<int32>(Blades.size()) <= BeatSteps() / Every) { return; }
		std::size_t Number = BeatSteps() / Every;
		while (Number < Blades.size() && Blades[Number].Is()) { ++Number; }
		if (Number == Blades.size()) { return; }
		const FPoint& Off = Rows[Beat() - RowAbove][Number];
		FClassicSkulldyThing& Made = Make(FClassicSkulldyThing::Sword);
		const float X = Off[0] * Side + (Beat() == RowAboutHer ? Goal[0] : Place[0]);
		Made.Place = {X, World.Floors.At(World.Within(X)).value_or(0.0f) + Off[1]};
		Made.Owner = this;
		Made.IsSwordOf(static_cast<int32>(Number), IsStrong());
		Blades[Number] = {&Made, Made.Presence()};
	}

	void FClassicSkulldy::SendRow()
	{
		using ESword = FClassicSkulldyThing::ESwordBeat;
		const ESword How = Presses(GoesUp) ? ESword::Drops : Presses(GoesDown) ? ESword::FallsDown : Presses(AnyWay) ? ESword::WaitsToTurn : ESword::WaitsToFly;
		for (const FHeldSword& Each : Blades) { if (Each.Is()) { Each.Sword->Goes(How); } }
	}

	bool FClassicSkulldy::CallFoes()
	{
		constexpr int32 CallsAt = 5, IsDone = 10;
		if (Beat() != 0) { return false; }
		if (BeatBegins()) { Restart(CastsHigh); }
		if (AnimationOver()) { return true; }
		if (!KeyBegins(CallsAt) || KeyBegins(IsDone)) { return false; }
		const ECalled What = Presses(StrikesElse) ? OozesCalled : Presses(GoesUp) ? BurningsCalled : Presses(GoesDown) ? EyesCalled
			: Presses(AnyWay) ? GhoulsCalled : FlingesCalled;
		if (((What == FlingesCalled || What == BurningsCalled) && Form == Weakest) || (What == GhoulsCalled && Form != StrongWithGhouls)) { return false; }
		int32 AtATime = 0;
		switch (What)
		{
			case FlingesCalled: AtATime = Might().Flinges; break;
			case BurningsCalled: AtATime = Might().Burnings; break;
			case EyesCalled: AtATime = Might().Eyes; break;
			case GhoulsCalled: AtATime = Might().Ghouls; break;
			default: AtATime = Might().Oozes; break;
		}
		const int32 HowMany = std::min(AtATime, RoomFor(What));
		for (int32 Index = 0; Index < HowMany; ++Index)
		{
			static constexpr std::array<uint16, 3> EachGhoul{ClassicFoeKinds::GhoulBird, ClassicFoeKinds::GhoulFish, ClassicFoeKinds::GhoulDog};
			constexpr int32 Apart = 100, OozesFrom = 100, OozesApart = 50;
			uint16 Kind = ClassicFoeKinds::Flinge;
			switch (What)
			{
				case BurningsCalled: Kind = ClassicFoeKinds::Burning; break;
				case EyesCalled: Kind = ClassicFoeKinds::WizardEye; break;
				case GhoulsCalled: Kind = EachGhoul[GhoulsSent++ % EachGhoul.size()]; break;
				case OozesCalled: Kind = ClassicFoeKinds::Ooze; break;
				default: break;
			}
			// As something called they leave no phozons; the ghouls are like any.
			std::unique_ptr<FClassicFoe> Made = MakeClassicFoe(World, Flags, Kind, What == GhoulsCalled ? 0 : 1);
			Made->ChooseFirst();
			Made->CalledAs = What;
			FClassicActor& One = World.Add(std::move(Made));
			PutBeside(One, *this, {static_cast<float>(What == OozesCalled ? OozesFrom + Index * OozesApart : Index * Apart) + CalledFrom[0], CalledFrom[1]});
			if (What == OozesCalled) { One.Place[1] = World.Floors.At(World.Within(One.Place[0])).value_or(0.0f); }
		}
		return false;
	}

	bool FClassicSkulldy::CallThunder()
	{
		constexpr int32 CallsAt = 5, IsDone = 10, Later = 20;
		static constexpr std::array<float, 5> BehindHer{300.0f, -150.0f, 150.0f, -300.0f, 0.0f};
		if (Beat() != 0) { return false; }
		if (BeatBegins()) { Restart(CastsHigh); }
		if (AnimationOver()) { return true; }
		if (!KeyBegins(CallsAt) || KeyBegins(IsDone) || CountOf(ThundersCalled) != 0 || Her() == nullptr) { return false; }
		const bool bAbout = Presses(GoesDown);
		for (std::size_t Index = 0; Index < BehindHer.size(); ++Index)
		{
			FClassicSkulldyThing& Made = Make(bAbout ? FClassicSkulldyThing::ThunderAbout : FClassicSkulldyThing::ThunderWhereTold, ThundersCalled);
			if (!bAbout)
			{
				Made.Face(Side);
				Made.Place = {HerX() - Her()->Side * BehindHer[Index], Her()->Place[1]};
			}
			Made.ComesAfter(static_cast<int32>(Index) * Later);
			Made.Owner = this;
		}
		return false;
	}

	bool FClassicSkulldy::CallSphere()
	{
		constexpr int32 CallsAt = 9, IsDone = 0x15;
		constexpr float Reach = 1000.0f;
		if (Beat() != 0) { return false; }
		if (BeatBegins()) { Restart(CastsSphere); }
		if (AnimationOver()) { return true; }
		if (!KeyBegins(CallsAt) || KeyBegins(IsDone) || CountOf(SpheresCalled) != 0) { return false; }
		const FPoint Way = Her() == nullptr ? FPoint{} : FPoint{(HerX() - Place[0]) * Side, Her()->Place[1] - Place[1]};
		if (std::fabs(Way[0]) < Reach) { PutBeside(Make(FClassicSkulldyThing::Sphere, SpheresCalled), *this, Way); }
		return false;
	}

	bool FClassicSkulldy::MendThem()
	{
		constexpr int32 MendsAt = 5, IsDone = 10, ShinesOn = 0x78, FirstLight = 0x0C;
		constexpr uint8 OverAll = 7;
		static constexpr std::array<float, 2> Within{150.0f, 350.0f};
		const int32 ItsLight = FirstLight + Might().MendsWide;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				Restart(CastsForOthers);
				FClassicEffect Light = World.EffectOf(ItsLight);
				Light.Of = this;
				Light.Place = Place;
				Light.bMirrored = Side < 0.0f;
				Light.Drawings = ShinesOn;
				Light.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + OverAll);
				World.Effects.push_back(std::move(Light));
			}
			else if (AnimationOver()) { EnterBeat(1); }
		}
		if (Beat() != 0)
		{
			if (BeatBegins()) { Restart(CastsForOthers); }
			if (AnimationOver())
			{
				bOver = Might().MendsMore <= Beat() || Reached == 0;
				if (!bOver)
				{
					EnterBeat(static_cast<uint8>(Beat() + 1));
					Again();
				}
			}
			else if (KeyBegins(MendsAt) && !KeyBegins(IsDone))
			{
				constexpr float Longest = 45.0f, Hundredth = 0.01f;
				const float Reach = Within[Might().MendsWide];
				std::vector<FClassicCharacter*> Those;
				for (const auto& Actor : World.Listed())
				{
					FClassicCharacter* const Fights = Actor->bGone ? nullptr : Actor->AsCharacter();
					if (Fights == nullptr || Fights == this || Fights->WhoseSide() != EClassicTeam::Foe || Fights->IsDead() || Reach < OffTo(*Fights)) { continue; }
					Those.push_back(Fights);
				}
				for (FClassicCharacter* const Each : Those)
				{
					const int32 After = TruncateToInt32(static_cast<float>(Each->Life()) / static_cast<float>(Each->MostLife()) * Longest);
					World.AddTo(*Each, std::make_unique<FClassicSkulldyMends>(World, *this, *Each, After, Reach, static_cast<float>(Might().MendsBy) * Hundredth));
				}
				Reached = static_cast<int32>(Those.size());
			}
		}
		for (std::size_t Index = World.Effects.size(); 0 < Index; --Index)
		{
			FClassicEffect& Each = World.Effects[Index - 1];
			if (Each.Of != this || Each.Picture.Sprite.Animation != ItsLight) { continue; }
			Each.Drawings = ShinesOn;
			break;
		}
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicSkulldy(FClassicWorld& World, const FClassicFlags& Flags, uint16 Kind)
	{
		return std::make_unique<FClassicSkulldy>(World, Flags, Kind);
	}

	std::unique_ptr<FClassicFoe> MakeClassicWizardEye(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicWizardEye>(World, Flags, Variant);
	}
}

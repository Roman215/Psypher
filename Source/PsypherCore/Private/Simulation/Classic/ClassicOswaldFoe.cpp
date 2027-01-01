#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <utility>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/**
	 * Oswald as a foe, the shadow knight: he runs up to her and strikes a row of four blows, leaps over her and dives, crouches and
	 * strikes from there, wards off what Mercedes shoots, eats to mend himself, and as his life goes calls up his rage, in which he is
	 * quicker and has other drawings.
	 */
	class FClassicOswaldFoe final : public FClassicFoe
	{
	public:
		FClassicOswaldFoe(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicFoe(InWorld, InFlags, OswaldFoes[0])
		{
			constexpr uint8 LayerOverGround = 4;
			constexpr int32 SteadyLong = 120, TrailInterval = 3;
			constexpr FClassicArtFiles MemoryArt{"ONMEMORY.MBS", "ONMEMORY.FTX"};
			Press(FallsDown | SlowsDown);
			Play(Standing);
			SetLayer(LayerOverGround);
			SetState(TouchesDown);
			SteadyTime = SteadyLong;
			Aura.Use(World.FindArt(ArtOfThings));
			Aura.Set(AuraShows);
			Glow.Use(World.FindArt(MemoryArt));
			Trail.emplace();
			Trail->Colour = {255, 0, 0};
			Trail->Interval = TrailInterval;
			Trail->Opacity = 255;
		}

		std::span<FClassicPicture* const> Under() override { return Beneath; }
		std::span<FClassicPicture* const> Over() override { return InFront; }

	private:
		static constexpr FClassicArtFiles ArtOfThings{"OSWALD_ENEMY.MBS", "OSWALD_ENEMY.FTX"};

		enum EPlan : uint8 { WaitsForHer, FightsHer, CallsUpRage = 3, MendsHimself, TouchesDown };
		enum EMove : uint8 { StaysThere = 6, Turns, GoesThere, LeapsUp, StrikesOut, Rages, Eats = 0x0D, Staggers, IsThrown, NoMove = 0 };
		enum EPart : uint8
		{
			Decides, LooksAtHer, ChoosesHow, RunsUp, ChoosesAgain, StrikesNear, HasStruckNear, StrikesRunning, HasStruckRunning, LeapsAtHer, StrikesAloft,
			LandsAgain, IsBack, Crouches, LooksFromLow, WaitsLow, StrikesFromLow, StaysLow, IsDoneLow, GoesPast, IsPast, RestsAtLast,
		};
		/** The beats of his blows. */
		enum EBlowBeat : uint8
		{
			ByHowHeIs, First, Second, Third, Fourth, Swings, SwingLands, EndsRow, FirstAgain, LowBegins, StrikesLow, LowEnds, AirFirst, AirSecond, AirThird,
			ReadiesDive, Dives, DiveLands, LandsOnFeet, StrikesUp,
		};
		enum EBlow : std::size_t { InRow, LastOfRow, Upward, FromLow, ThirdAloft, OfDive, InRowWild, UpwardWild, FromLowWild, AloftWild };
		enum EShows : int16
		{
			Standing = 0x02, TurningRound, TurnsToStand, TurnsToRun, SetsOff, Walking, Running, Stopping, CrouchBegins, Crouching, CrouchingOn, CrouchEnds, TurningLow,
			Springs, GoesUp, RisesOn, ComesDown, Landing, SpringsAgain = 0x15, GoesUpAgain, RisesOnAgain, ShowsFirst, ShowsSecond, ShowsThird, ShowsFourth,
			SwingsDown, SwingEnds, RowEnds = 0x20, ShowsAirFirst, ShowsAirSecond, ShowsAirThird, DiveBegins, Diving, DiveEnds, ShowsUpward = 0x29, GoesLow, ShowsLow,
			ShowsLowEnd, Reeling, FliesBack, FallsBack, LandsBack, LiesThere, LiesOn, GetsUp, TakesOut, HoldsIt = 0x37, Bites = 0x39, Chews, HasEaten,
			Gathers = 0x46, BreaksOut, AuraShows = 0x49, RageGoes = 0x4B, IsHimselfAgain,
			// Those of his rage.
			WildStanding, WildTurns, WildCrouches, WildCrouching, WildTurnsLow, WildCrouchEnds, WildReels, WildFliesBack, WildFallsBack, WildSetsOff, WildTurnsToRun,
			WildWalks, WildRuns, WildStops, WildSprings, WildGoesUp, WildRisesOn, WildComesDown, WildLands, WildSpringsAgain, WildGoesUpAgain, WildRisesOnAgain,
			WildFirst, WildSecond, WildThird, WildFourth, WildAirThird, WildAirFirst, WildAirSecond, WildDives, WildGoesLow, WildLow, WildUpward, WildGathers,
			WardInRage = 0x70, WardShows, GlowBegins = 0xD3, GlowBursts = 0xD9,
		};
		static constexpr FSpots CloseAhead{{0.0f, -100.0f, 150.0f, 0.0f}}, Ahead{{50.0f, -100.0f, 300.0f, 0.0f}}, FarAhead{{100.0f, -200.0f, 500.0f, 0.0f}},
			AboveAhead{{-50.0f, -200.0f, 200.0f, -50.0f}}, InReach{{-25.0f, -200.0f, 400.0f, 50.0f}}, HighAhead{{0.0f, -500.0f, 1500.0f, -150.0f}},
			BelowAhead{{-50.0f, -170.0f, 300.0f, 0.0f}, 500.0f, 400.0f}, RightThere{{-100.0f, -50.0f, 100.0f, 50.0f}};
		/** The shares of his life at which he mends himself, and at which his rage comes: the least first, each one once. */
		static constexpr std::array<float, 3> MendsAt{0.2f, 0.5f, 0.8f};
		static constexpr std::array<float, 6> RagesAt{0.15f, 0.3f, 0.45f, 0.6f, 0.75f, 0.9f};
		static constexpr int32 LongUnstruck = 600, RagesAnewAfter = 1800, WardsAnewAfter = 300;

		void Do() override
		{
			if (Ward == nullptr) { Ward = static_cast<FClassicWard*>(&World.AddTo(*this, std::make_unique<FClassicWard>(World, Flags, ArtOfThings))); }
			FClassicFoe::Do();
		}
		void Reflect() override;
		void Choose() override;
		int32 RestsFor() override;
		bool Carry(uint8 Number) override;
		void Struck(FClassicCharacter* By) override;
		int32 Shown(int32 Index) const override;
		void ShowUnder(bool bHeld) override;
		void ShowOver(bool bHeld) override
		{
			Trail->Follow(bTrails, MarkedPoint(), Layer);
			if (bGlows) { ShowAlone(Glow, GlowAt, Side < 0.0f, bHeld); }
		}

		const FClassicFoeMotion& Motion() const { return bWild ? OswaldRages : OswaldMoves; }
		void PushedBy(const FClassicFoeMotion& By) { Push(By.Gain, By.Most); }
		void LiftedBy(const FClassicFoeMotion& By) { Lift(By.Lifts, By.MostLift); }
		bool PressesAhead() const { return (Presses() & AnyWay) == WayAhead(); }
		bool ShowsOneOf(std::initializer_list<int16> Which) const { return std::ranges::find(Which, Animation()) != Which.end(); }
		bool ShowsOneFrom(int16 From, int16 To) const { return From <= Animation() && Animation() <= To; }
		bool IsLow() const
		{
			return ShowsOneOf({Crouching, CrouchingOn, TurningLow, GoesLow, ShowsLow, ShowsLowEnd, WildCrouching, WildTurnsLow, WildGoesLow, WildLow});
		}
		bool IsInFirstLeap() const { return ShowsOneFrom(Springs, ComesDown) || ShowsOneFrom(WildSprings, WildComesDown); }
		bool IsInSecondLeap() const { return ShowsOneFrom(SpringsAgain, RisesOnAgain) || ShowsOneFrom(WildSpringsAgain, WildRisesOnAgain); }
		void LetsWardGo() { Ward->SetState(FClassicWard::IsAway); }
		/** Whatever he does besides is over with a blow that throws him off. */
		void LosesHold()
		{
			bGlows = false;
			LetsWardGo();
		}
		void Glows(int32 With)
		{
			Glow.Set(With);
			bGlows = true;
		}

		/** As a blow begins: whom he has met can be met again. */
		bool BeginsBlow()
		{
			if (!BeatBegins()) { return false; }
			ForgetMet();
			return true;
		}

		/** The plans. */
		bool WaitForHer();
		bool FightHer();
		void RunUpToHer(float Off);
		void StrikeNearHer();
		void LeapAtHer(float Off);
		bool WaitLow();
		bool CallUpRage();
		bool MendHimself();

		/** The moves. */
		bool Stay();
		bool TurnRound();
		bool GoOnFoot();
		void RunsFromSameFoot();
		bool LeapUp();
		bool StrikeOut();
		void ChooseBlow();
		bool StrikeInRow();
		/** With the way ahead held he lunges along as he strikes. */
		void LungeAlong();
		bool StrikeLow();
		bool StrikeInAir(const FClassicFoeMotion*& By);
		bool StrikeUpward();
		void StrikeWithIts();
		bool RageOn();
		/** Into his rage, or out of it. */
		void TurnsOver();
		bool Eat();
		bool Stagger();
		bool FlyOff();

		FClassicWard* Ward = nullptr;
		FClassicPicture Aura, Glow;
		std::array<FClassicPicture*, 1> Beneath{&Aura}, InFront{&Glow};
		FPoint GlowAt{};
		bool bGlows = false, bTrails = false, bAsksAura = false;
		/** For how many steps his aura has been asked for, less those since. */
		int32 AuraSteps = 0;

		bool bWild = false, bLunges = false;
		int32 RageLeft = 0, UntilRage = 0, SinceStruck = LongUnstruck, UntilWard = WardsAnewAfter;
		/** How many of the shares of his life are still ahead of him, and one. */
		int32 MendsLeft = static_cast<int32>(MendsAt.size()) + 1, RagesLeft = static_cast<int32>(RagesAt.size()) + 1;
		int32 Shots = 0;
		int32 Later = 0;
		float LeapsFrom = 0.0f;
	};

	void FClassicOswaldFoe::Reflect()
	{
		Shots = ShotsAbout();
		for (int32* const Each : {&RageLeft, &SinceStruck, &UntilRage, &UntilWard}) { *Each = std::max(*Each - 1, 0); }
		const auto Falls = [this](int32& Left, std::span<const float> Shares)
		{
			for (int32 Which = 0; Which + 1 < Left; ++Which)
			{
				if (ShareOfLife() <= Shares[static_cast<std::size_t>(Which)]) { Left = Which + 1; }
			}
		};
		Falls(MendsLeft, MendsAt);
		Falls(RagesLeft, RagesAt);
		bTrails = bWild;
	}

	void FClassicOswaldFoe::Choose()
	{
		constexpr int32 OutOf = 10, WaitsUnder = 5, WaitsWildUnder = 2;
		if (bWild) { return SetState(RageLeft == 0 ? CallsUpRage : Draw() % OutOf < WaitsWildUnder ? WaitsForHer : FightsHer); }
		constexpr float EatsBeyond = 800.0f;
		const auto IsAt = [this](int32 Left, std::span<const float> Shares)
		{
			return 1 <= Left && Left <= static_cast<int32>(Shares.size()) && ShareOfLife() <= Shares[static_cast<std::size_t>(Left - 1)];
		};
		uint8 Plan = Draw() % OutOf < WaitsUnder ? WaitsForHer : FightsHer;
		if ((IsAt(RagesLeft, RagesAt) || SinceStruck == 0) && UntilRage == 0) { Plan = CallsUpRage; }
		if (IsAt(MendsLeft, MendsAt) && EatsBeyond < OffHer()) { Plan = MendsHimself; }
		SetState(Plan);
	}

	int32 FClassicOswaldFoe::RestsFor()
	{
		constexpr int32 HardlyAtAll = 5;
		const int32 Drawn = Draw(), Rests = bWild ? Drawn % 6 * 5 + 10 : Drawn % 30 + 30;
		return UntilWard == 0 && 0 < Shots ? HardlyAtAll : Rests;
	}

	void FClassicOswaldFoe::Struck(FClassicCharacter* By)
	{
		constexpr int32 RageLoses = 30;
		SinceStruck = LongUnstruck;
		if (Landed()) { Hurt(By, Staggers, IsThrown); }
		else { LoseLife(By, IsThrown); }
		if (bWild) { RageLeft = std::max(RageLeft - RageLoses, 0); }
	}

	int32 FClassicOswaldFoe::Shown(int32 Index) const
	{
		struct FOther { int16 Of, Is; };
		static constexpr FOther InRage[]{{Standing, WildStanding}, {TurningRound, WildTurns}, {SetsOff, WildSetsOff}, {Walking, WildWalks}, {Running, WildRuns},
			{Stopping, WildStops}, {CrouchBegins, WildCrouches}, {Crouching, WildCrouching}, {CrouchEnds, WildCrouchEnds}, {TurningLow, WildTurnsLow},
			{Springs, WildSprings}, {GoesUp, WildGoesUp}, {RisesOn, WildRisesOn}, {ComesDown, WildComesDown}, {Landing, WildLands},
			{SpringsAgain, WildSpringsAgain}, {GoesUpAgain, WildGoesUpAgain}, {RisesOnAgain, WildRisesOnAgain}, {ShowsFirst, WildFirst}, {ShowsSecond, WildSecond},
			{ShowsThird, WildThird}, {ShowsFourth, WildFourth}, {ShowsAirFirst, WildAirFirst}, {ShowsAirSecond, WildAirSecond}, {ShowsAirThird, WildAirThird},
			{DiveBegins, WildDives}, {ShowsUpward, WildUpward}, {GoesLow, WildGoesLow}, {ShowsLow, WildLow}, {Reeling, WildReels}, {FliesBack, WildFliesBack},
			{FallsBack, WildFallsBack}, {Gathers, WildGathers}};
		if (!bWild) { return Index; }
		const FOther* const Found = std::ranges::find(InRage, Index, [](const FOther& Each) { return static_cast<int32>(Each.Of); });
		return Found == std::end(InRage) ? Index : Found->Is;
	}

	void FClassicOswaldFoe::ShowUnder(bool bHeld)
	{
		constexpr int32 MostSteps = 90;
		AuraSteps = std::exchange(bAsksAura, false) ? std::min(AuraSteps + 1, MostSteps) : std::max(AuraSteps - 1, 0);
		if (AuraSteps == 0) { return; }
		ShowWith(Aura, {}, bHeld, true);
		// The game reckons how bright it is by these steps, and then gives it his own tint after all.
		uint8& Seen = Aura.Sprite.Colours[0].A;
		if (World.Mends.bAuraGrows) { Seen = static_cast<uint8>(Seen * AuraSteps / MostSteps); }
	}

	bool FClassicOswaldFoe::Carry(uint8 Number)
	{
		switch (Number)
		{
			case WaitsForHer: return WaitForHer();
			case FightsHer: return FightHer();
			case CallsUpRage: return CallUpRage();
			case MendsHimself: return MendHimself();
			case TouchesDown:
				if (!Landed()) { SetState(LeapsUp); }
				return true;
			case StaysThere: return Stay();
			case Turns: return TurnRound();
			case GoesThere: return GoOnFoot();
			case LeapsUp: return LeapUp();
			case StrikesOut: return StrikeOut();
			case Rages: return RageOn();
			case Eats: return Eat();
			case Staggers: return Stagger();
			case IsThrown: return FlyOff();
			default: return false;
		}
	}

	bool FClassicOswaldFoe::WaitForHer()
	{
		enum : uint8 { LooksAt, Waits, IsDone, Wards };
		static constexpr uint8 Moves[]{Turns, StaysThere, NoMove, StrikesOut};
		TurnsToHer(LooksAt);
		if (Part() == Waits)
		{
			if (HasRested()) { Next(); }
			if (Shots != 0 && UntilWard == 0) { Enter(static_cast<uint8>(Part() + 2)); }
		}
		if (Part() == IsDone) { return true; }
		if (Part() == Wards) { Press(EPress::GoesUp); }
		return Row(Moves);
	}

	bool FClassicOswaldFoe::CallUpRage()
	{
		enum : uint8 { LooksAt, IsRaging, LooksAgain, Waits };
		static constexpr uint8 Moves[]{Turns, Rages, Turns, StaysThere};
		constexpr float HoldsAtMost = 30.0f;
		TurnsToHer(LooksAt);
		if (Part() == IsRaging)
		{
			if (Begins()) { Until = TruncateToInt32(ShareOfLife() * HoldsAtMost); }
			if (!bWild && (Beat() == 0 || (Beat() == 1 && BeatSteps() <= Until))) { Press(Strikes); }
		}
		TurnsToHer(LooksAgain);
		if (Part() == Waits && HasRested()) { Next(); }
		return Row(Moves);
	}

	bool FClassicOswaldFoe::MendHimself()
	{
		enum : uint8 { LooksAt, StandsBack, IsEating, Waits };
		static constexpr uint8 Moves[]{Turns, StaysThere, Eats, StaysThere};
		constexpr int32 StandsFor = 60, HoldsFor = 120;
		constexpr uint8 HoldsOn = 4;
		TurnsToHer(LooksAt);
		if (Part() == StandsBack)
		{
			if (Begins()) { Until = StandsFor; }
			if (Until <= Steps()) { Enter(IsEating); }
		}
		if (Part() == IsEating)
		{
			if (Begins()) { Until = HoldsFor; }
			if (Beat() < HoldsOn || (Beat() == HoldsOn && BeatSteps() < Until)) { Press(Strikes); }
		}
		if (Part() == Waits && HasRested()) { Next(); }
		return Row(Moves);
	}

	bool FClassicOswaldFoe::FightHer()
	{
		static constexpr uint8 Moves[]{NoMove, Turns, NoMove, GoesThere, NoMove, StrikesOut, NoMove, StrikesOut, NoMove, LeapsUp, StrikesOut, LeapsUp, NoMove,
			StaysThere, Turns, StaysThere, StrikesOut, StaysThere, NoMove, GoesThere, NoMove, StaysThere};
		if (Her() == nullptr) { return true; }
		const float Off = OffHer();
		if (Part() == Decides) { Enter(Pick({1, HasHerIn(RightThere) ? 5 : 0}) == 0 ? LooksAtHer : GoesPast); }
		TurnsToHer(LooksAtHer);
		if (Part() == ChoosesHow && Begins())
		{
			const int32 Reached = HasHerIn(InReach) ? 1 : 0, Above = HasHerIn(AboveAhead) ? 4 : 0, Close = HasHerIn(CloseAhead) ? 4 : 0;
			switch (Pick({Reached, Above, Close, 2}))
			{
				case 0: Enter(Crouches); break;
				case 1:
					Hold(EPress::GoesUp);
					Enter(StrikesNear);
					break;
				case 2: Enter(Pick({3, 1}) == 0 ? StrikesNear : StrikesRunning); break;
				default: Enter(RunsUp); break;
			}
		}
		if (Part() == RunsUp) { RunUpToHer(Off); }
		if (Part() == ChoosesAgain)
		{
			const int32 Reached = HasHerIn(InReach) ? 1 : 0, Above = HasHerIn(AboveAhead) ? 4 : 0;
			const std::size_t How = Pick({Reached, Above, 3});
			if (How == 1) { Hold(EPress::GoesUp); }
			Enter(How == 0 ? Crouches : How == 1 ? StrikesNear : RestsAtLast);
		}
		if (Part() == StrikesNear) { StrikeNearHer(); }
		if (Part() == HasStruckNear) { Enter(RestsAtLast); }
		if (Part() == StrikesRunning)
		{
			if (Begins())
			{
				LetGoOf(AnyWay);
				Until = Draw() % 7 * 10 + 30;
			}
			if (!Presses(EPress::GoesUp | GoesDown) && Steps() <= Until)
			{
				Press(Strikes);
				Hold(WayAhead());
			}
		}
		if (Part() == HasStruckRunning) { Enter(RestsAtLast); }
		if (Part() == LeapsAtHer) { LeapAtHer(Off); }
		if (Part() == StrikesAloft && Begins() && Presses(IsDown)) { Enter(LandsAgain); }
		if (Part() == LandsAgain && Begins() && Presses(IsDown)) { Enter(IsBack); }
		if (Part() == IsBack) { Enter(RestsAtLast); }
		if (Part() == Crouches)
		{
			if (Begins()) { Later = Draw() % 11 * 18 + 60; }
			Press(GoesDown);
			if (IsLow()) { Enter(LooksFromLow); }
		}
		TurnsToHer(LooksFromLow);
		if (Part() == WaitsLow && !WaitLow()) { return false; }
		if (Part() == StrikesFromLow)
		{
			constexpr int32 StrikesFor = 30;
			if (Begins()) { Until = StrikesFor; }
			Press(Steps() <= Until ? GoesDown | Strikes : uint32{GoesDown});
		}
		if (Part() == StaysLow)
		{
			constexpr int32 StaysFor = 60;
			if (Begins()) { Until = StaysFor; }
			if (Steps() <= Until) { Press(GoesDown); }
		}
		if (Part() == IsDoneLow) { Enter(RestsAtLast); }
		if (Part() == GoesPast)
		{
			if (Begins())
			{
				Hold(WayAhead());
				Until = Draw() % 20 + 10;
			}
			if (Presses(AnyWay) && Until <= Steps() && !HasHerIn(RightThere)) { LetGoOf(AnyWay); }
		}
		if (Part() == IsPast) { return true; }
		if (Part() == RestsAtLast && HasRested()) { Next(); }
		return Row(Moves);
	}

	void FClassicOswaldFoe::RunUpToHer(float Off)
	{
		if (Begins())
		{
			LeapsFrom = static_cast<float>(Draw() % 6 * 300 + 200);
			Hold(WayAhead());
			Until = Draw() % 25 * 10 + 60;
		}
		if (SideOf(HerX()) * Side <= 0.0f || Until <= Steps()) { LetGoOf(AnyWay); }
		if (Presses(AnyWay))
		{
			if (HasHerIn(Ahead)) { Enter(StrikesNear); }
			else if (HasHerIn(AboveAhead))
			{
				Hold(EPress::GoesUp);
				Enter(StrikesNear);
			}
		}
		if (0.0f <= Her()->Speed[0] * Side && Off < LeapsFrom && HasHerIn(HighAhead)) { Enter(LeapsAtHer); }
	}

	void FClassicOswaldFoe::StrikeNearHer()
	{
		constexpr uint8 LastInRow = 4;
		if (Begins()) { LetGoOf(AnyWay); }
		if (Presses(EPress::GoesUp | GoesDown)) { return; }
		if (Beat() < LastInRow && HasHerIn(CloseAhead)) { Press(Strikes); }
		else if (HasHerIn(Beat() < LastInRow ? Ahead : FarAhead))
		{
			Press(Strikes);
			Hold(WayAhead());
		}
	}

	void FClassicOswaldFoe::LeapAtHer(float Off)
	{
		constexpr float OverHer = 20.0f;
		if (Begins())
		{
			Until = Draw() % 5 * 10 + 25;
			Later = Draw() % 5 * 10 + 25;
			if (Off < OverHer) { LetGoOf(AnyWay); }
		}
		if (Beat() == 0) { return; }
		if (Steps() < Until || Speed[1] <= 0.0f)
		{
			if (!HasHerIn(BelowAhead))
			{
				if (IsInFirstLeap() && Later <= Steps()) { Press(Runs); }
				return;
			}
		}
		else { Press(Strikes); }
		Next();
	}

	bool FClassicOswaldFoe::WaitLow()
	{
		constexpr int32 WaitsFor = 30;
		if (Begins()) { Until = WaitsFor; }
		if (!HasHerIn(InReach))
		{
			if (Steps() < Until)
			{
				Press(GoesDown);
				return true;
			}
			if (Steps() < Later)
			{
				Later -= Steps();
				Enter(LooksFromLow);
				return false;
			}
			if (Pick({1, 1}) == 1)
			{
				Enter(StaysLow);
				return true;
			}
		}
		Enter(StrikesFromLow);
		return true;
	}

	bool FClassicOswaldFoe::Stay()
	{
		enum : uint8 { Stands, GoesDownNow, StaysDown, Rises };
		bool bOver = false;
		if (Beat() == Stands)
		{
			if (IsLow()) { EnterBeat(StaysDown); }
			else if (Presses(GoesDown)) { EnterBeat(GoesDownNow); }
			else if (BeatBegins()) { Play(Standing); }
			else { bOver = AnimationOver(); }
		}
		if (Beat() == GoesDownNow)
		{
			if (BeatBegins()) { Play(CrouchBegins); }
			if (AnimationOver()) { EnterBeat(StaysDown); }
		}
		if (Beat() == StaysDown)
		{
			Play(Crouching);
			if (!Presses(GoesDown)) { EnterBeat(Rises); }
		}
		if (Beat() == Rises)
		{
			if (BeatBegins()) { Play(CrouchEnds); }
			bOver = AnimationOver();
		}
		MoveBy(Motion());
		return bOver;
	}

	bool FClassicOswaldFoe::TurnRound()
	{
		enum : uint8 { IsTurning, ComesOutOfIt };
		bool bOver = false;
		if (IsLow()) { bOver = Beat() == IsTurning && TurnsAbout(TurningLow); }
		else
		{
			if (Beat() == IsTurning && TurnsAbout(TurningRound)) { EnterBeat(ComesOutOfIt); }
			if (Beat() == ComesOutOfIt)
			{
				if (bWild) { bOver = true; }
				else if (!BeatBegins()) { bOver = AnimationOver(); }
				else if (Animation() != TurningRound) { bOver = true; }
				else { Restart(PressesAhead() ? TurnsToRun : TurnsToStand); }
			}
		}
		MoveBy(Motion());
		return bOver;
	}

	void FClassicOswaldFoe::RunsFromSameFoot()
	{
		constexpr std::size_t OfFeet = 1;
		constexpr uint16 AtAnEnd = SpriteTrackFlags::Turned | SpriteTrackFlags::Stopped | SpriteTrackFlags::Held;
		FSprite& Sprite = Picture.Sprite;
		const int32 KeyNow = TrackKey(OfFeet);
		// The game takes what is left of the key in thousandths of a step for steps: he is as far into it as that comes to.
		const int32 Left = OfFeet < Sprite.Tracks.size() ? Sprite.Tracks[OfFeet].Remaining : 0;
		Play(Running);
		const std::size_t Tracks = std::min(Sprite.Tracks.size(), std::size_t{bWild ? 8u : 3u});
		for (std::size_t Track = 0; Track < Tracks; ++Track)
		{
			while ((Sprite.Tracks[Track].Flags & AtAnEnd) == 0 && TrackKey(Track) != KeyNow) { Sprite.Step(nullptr); }
		}
		for (int32 Step = 0; Step < Left; ++Step) { Sprite.Step(nullptr); }
	}

	bool FClassicOswaldFoe::GoOnFoot()
	{
		enum : uint8 { Begun, IsWalking, IsRunning, Stops };
		constexpr int32 WalksFor = 90, RunsOnceIn = 8;
		constexpr float WildFrom = 14.0f;
		bool bOver = false;
		if (Beat() == Begun)
		{
			constexpr int32 LastKey = 6;
			constexpr std::size_t OfFeet = 1;
			if (BeatBegins())
			{
				if (!Presses(AnyWay)) { return true; }
				if (ShowsOneOf({TurnsToRun, WildTurnsToRun})) { EnterBeat(IsWalking); }
				else { Restart(SetsOff); }
			}
			else if (AnimationOver() || (Animation() == Shown(SetsOff) && KeyBegins(LastKey, OfFeet))) { EnterBeat(IsWalking); }
			else { PushedBy(Motion()); }
		}
		if (Beat() == IsWalking)
		{
			if (BeatBegins() && Animation() != Shown(Walking)) { Restart(Walking, bWild ? WildFrom : 0.0f); }
			if (!PressesAhead()) { EnterBeat(Stops); }
			else if (BeatSteps() <= WalksFor || Draw() % RunsOnceIn != 0) { PushedBy(Motion()); }
			else { EnterBeat(IsRunning); }
		}
		if (Beat() == IsRunning)
		{
			if (BeatBegins()) { RunsFromSameFoot(); }
			if (PressesAhead()) { PushedBy(Motion()); }
			else { EnterBeat(Stops); }
		}
		if (Beat() == Stops)
		{
			if (BeatBegins()) { Play(Stopping); }
			bOver = AnimationOver();
		}
		MoveBy(Motion());
		return bOver;
	}

	bool FClassicOswaldFoe::LeapUp()
	{
		enum : uint8 { Readies, Rises, Falls, Lands };
		bool bOver = false;
		if ((Beat() == Rises || Beat() == Falls) && IsInFirstLeap() && Presses(Runs)) { EnterBeat(Readies); }
		if (Beat() == Readies)
		{
			const bool bNow = BeatBegins();
			if (bNow && !Presses(Runs) && !Landed()) { EnterBeat(Falls); }
			else
			{
				if (bNow && IsInFirstLeap()) { Restart(SpringsAgain); }
				else if (bNow && !IsLow() && !IsInSecondLeap()) { Restart(Springs); }
				if (AnimationOver()) { EnterBeat(Rises); }
			}
		}
		if (Beat() == Rises)
		{
			if (BeatBegins())
			{
				SetDown(0.0f);
				if (const bool bFirst = IsInFirstLeap(); bFirst || IsInSecondLeap())
				{
					Restart(bFirst ? GoesUp : GoesUpAgain);
					LiftedBy(Motion());
				}
			}
			else if (0.0f <= Speed[1]) { EnterBeat(Falls); }
		}
		if (Beat() == Falls)
		{
			if (BeatBegins())
			{
				if (IsInFirstLeap()) { Restart(RisesOn); }
				else if (IsInSecondLeap()) { Restart(RisesOnAgain); }
			}
			if (Presses(IsDown)) { EnterBeat(Lands); }
			else if (AnimationOver()) { Play(ComesDown); }
		}
		if (Beat() == Lands)
		{
			if (BeatBegins()) { Restart(Landing); }
			bOver = AnimationOver();
		}
		if (Beat() < Lands) { GoBy(Motion()); }
		MoveBy(Motion());
		return bOver;
	}

	void FClassicOswaldFoe::ChooseBlow()
	{
		if (IsInFirstLeap()) { EnterBeat(Presses(Strikes) ? AirThird : AirFirst); }
		else if (IsLow()) { EnterBeat(LowBegins); }
		else if (IsInSecondLeap()) { EnterBeat(Presses(Strikes) ? ReadiesDive : AirFirst); }
		else { EnterBeat(Presses(EPress::GoesUp) ? StrikesUp : First); }
	}

	bool FClassicOswaldFoe::StrikeOut()
	{
		if (Beat() == ByHowHeIs) { ChooseBlow(); }
		bool bOver = StrikeInRow();
		LungeAlong();
		bOver = StrikeLow() || bOver;
		const FClassicFoeMotion* By = nullptr;
		bOver = StrikeInAir(By) || bOver;
		if (Beat() == StrikesUp) { bOver = StrikeUpward(); }
		MoveBy(By != nullptr ? *By : Motion());
		StrikeWithIts();
		return bOver;
	}

	bool FClassicOswaldFoe::StrikeInRow()
	{
		constexpr int32 LeapsAt = 4;
		constexpr float LeapsBy = -10.0f;
		const auto Shows = [this](int32 Index)
		{
			bLunges = false;
			ForgetMet();
			Restart(Index);
		};
		// On to the next blow while he strikes, or to the end of the row.
		const auto GoesOn = [this](int32 Index, uint8 To)
		{
			if (AnimationOver()) { EnterBeat(EndsRow); }
			else if (Animation() == Shown(Index) && Presses(Strikes)) { EnterBeat(To); }
		};
		const auto MayBegin = [this] { return AnimationOver() && BeatBegins(); };
		bool bOver = false;
		if (Beat() == First)
		{
			if (BeatBegins()) { Shows(ShowsFirst); }
			GoesOn(ShowsFirst, Second);
		}
		if (Beat() == Second)
		{
			if (MayBegin()) { Shows(ShowsSecond); }
			GoesOn(ShowsSecond, Third);
		}
		if (Beat() == Third)
		{
			if (MayBegin()) { Shows(ShowsThird); }
			else { GoesOn(ShowsThird, Fourth); }
		}
		if (Beat() == Fourth)
		{
			if (MayBegin()) { Shows(ShowsFourth); }
			else if (AnimationOver())
			{
				if (bWild) { bOver = true; }
				else { EnterBeat(Swings); }
			}
			else if (Animation() == ShowsFourth && KeyBegins(LeapsAt)) { Lift(LeapsBy); }
			else if (Animation() == WildFourth && bWild && Presses(Strikes)) { EnterBeat(FirstAgain); }
		}
		if (Beat() == Swings)
		{
			if (BeginsBlow()) { Restart(SwingsDown); }
			else if (AnimationOver()) { EnterBeat(SwingLands); }
		}
		if (Beat() == SwingLands)
		{
			if (BeginsBlow()) { Restart(SwingEnds); }
			else { bOver = AnimationOver(); }
		}
		if (Beat() == EndsRow)
		{
			if (!bWild && BeatBegins()) { Restart(RowEnds); }
			bOver = bWild || AnimationOver();
		}
		if (Beat() == FirstAgain)
		{
			if (MayBegin())
			{
				Restart(ShowsFirst);
				ForgetMet();
			}
			GoesOn(ShowsFirst, Second);
		}
		return bOver;
	}

	void FClassicOswaldFoe::LungeAlong()
	{
		/** The keys of a blow he lunges in, from the one he begins to with. */
		struct FLunge { int16 Shows; int32 From, To; };
		static constexpr FLunge Lunges[]{{ShowsFirst, 5, 6}, {ShowsSecond, 2, 4}, {ShowsThird, 3, 5}, {ShowsThird, 2, 3}, {ShowsFourth, 2, 3},
			{WildFirst, 3, 3}, {WildSecond, 3, 3}, {WildThird, 2, 2}, {WildFourth, 3, 5}};
		const bool bInRow = (First <= Beat() && Beat() <= SwingLands) || Beat() == FirstAgain;
		if (!bInRow || (!PressesAhead() && !bLunges)) { return; }
		const int32 KeyNow = TrackKey();
		for (const FLunge& Each : Lunges)
		{
			if (Each.Shows != Animation()) { continue; }
			if (KeyBegins(Each.From))
			{
				bLunges = true;
				LetGoOf(AnyWay);
			}
			if (bLunges && Each.From <= KeyNow && KeyNow <= Each.To) { PushedBy(Each.Shows < WildFirst ? OswaldLunges : OswaldLungesInRage); }
		}
	}

	bool FClassicOswaldFoe::StrikeLow()
	{
		bool bOver = false;
		if (Beat() == LowBegins)
		{
			if (BeginsBlow()) { Restart(GoesLow); }
			else if (AnimationOver()) { EnterBeat(StrikesLow); }
		}
		if (Beat() == StrikesLow)
		{
			constexpr float Slides = 15.0f, SlidesMost = 20.0f, SlidesMore = 5.0f, Within = 30.0f;
			if (Animation() != Shown(ShowsLow)) { Restart(ShowsLow); }
			if (!Presses(Strikes) && BeatBegins())
			{
				const float HeldFor = static_cast<float>(BeatSteps());
				ForgetMet();
				Restart(ShowsLow);
				Push(HeldFor <= Within ? HeldFor * SlidesMore / Within + Slides : SlidesMost);
			}
			else if (AnimationOver()) { EnterBeat(LowEnds); }
		}
		if (Beat() == LowEnds)
		{
			if (bWild) { bOver = true; }
			else if (!BeatBegins()) { bOver = AnimationOver(); }
			else if (!Presses(GoesDown)) { bOver = true; }
			else
			{
				ForgetMet();
				Restart(ShowsLowEnd);
			}
		}
		return bOver;
	}

	bool FClassicOswaldFoe::StrikeInAir(const FClassicFoeMotion*& By)
	{
		bool bOver = false;
		if (Beat() == AirFirst)
		{
			if (BeginsBlow()) { Restart(ShowsAirFirst); }
			else if (AnimationOver()) { EnterBeat(AirSecond); }
		}
		if (Beat() == AirSecond)
		{
			if (BeginsBlow()) { Restart(ShowsAirSecond); }
			else { bOver = AnimationOver(); }
		}
		if (Beat() == AirThird)
		{
			constexpr int32 HangsAt = 3, HangsTo = 5;
			if (BeginsBlow()) { Restart(ShowsAirThird); }
			else { bOver = AnimationOver(); }
			if (!bWild)
			{
				if (KeyBegins(HangsAt)) { SetDown(0.0f); }
				if (HangsAt <= TrackKey() && TrackKey() <= HangsTo) { By = &OswaldStrikesAloft; }
			}
		}
		if (Beat() == ReadiesDive)
		{
			if (BeginsBlow()) { Play(DiveBegins); }
			else if (AnimationOver())
			{
				if (bWild) { bOver = true; }
				else { EnterBeat(Dives); }
			}
			if (Beat() == ReadiesDive && !bWild)
			{
				Press(Aloft);
				By = &OswaldDives;
			}
		}
		if (Beat() == Dives)
		{
			if (BeginsBlow()) { Play(Diving); }
			else if (Landed()) { EnterBeat(DiveLands); }
			if (Beat() == Dives && !bWild) { By = &OswaldDives; }
		}
		if (By != nullptr && Beat() != ReadiesDive)
		{
			Press(Aloft);
			PushedBy(*By);
			LiftedBy(*By);
		}
		if (Beat() == DiveLands)
		{
			if (BeginsBlow()) { Play(DiveEnds); }
			else { bOver = AnimationOver(); }
		}
		if (AirFirst <= Beat() && Beat() <= (bWild ? ReadiesDive : AirThird) && Landed())
		{
			EnterBeat(LandsOnFeet);
			bOver = false;
		}
		if (Beat() == LandsOnFeet)
		{
			if (BeatBegins()) { Restart(Landing); }
			else { bOver = AnimationOver(); }
		}
		return bOver;
	}

	bool FClassicOswaldFoe::StrikeUpward()
	{
		const bool bNow = BeginsBlow(), bOver = !bNow && AnimationOver();
		if (bNow)
		{
			Restart(ShowsUpward);
			Ward->SetAnimation(bWild ? WardInRage : WardShows);
			Ward->HeldAt(Place, Side);
			UntilWard = WardsAnewAfter;
		}
		else if (bOver) { LetsWardGo(); }
		StandsSteady(!bOver);
		return bOver;
	}

	void FClassicOswaldFoe::StrikeWithIts()
	{
		switch (Beat())
		{
			case First:
			case Second:
			case Third:
			case Fourth:
			case FirstAgain:
			case AirFirst:
			case AirSecond: return StrikeWith(OswaldFoeBlows[bWild ? InRowWild : InRow]);
			case Swings:
			case SwingLands: return StrikeWith(OswaldFoeBlows[LastOfRow]);
			case LowBegins:
			case StrikesLow:
			case LowEnds: return StrikeWith(OswaldFoeBlows[bWild ? FromLowWild : FromLow]);
			case AirThird: return StrikeWith(OswaldFoeBlows[bWild ? AloftWild : ThirdAloft]);
			case ReadiesDive:
			case Dives:
			case DiveLands: return StrikeWith(OswaldFoeBlows[bWild ? AloftWild : OfDive]);
			case StrikesUp: return StrikeWith(OswaldFoeBlows[bWild ? UpwardWild : Upward]);
			default: return;
		}
	}

	void FClassicOswaldFoe::TurnsOver()
	{
		bWild = !bWild;
		if (!bWild)
		{
			UntilRage = RagesAnewAfter;
			SinceStruck = LongUnstruck;
		}
		else if (1 <= RagesLeft && RagesLeft <= static_cast<int32>(RagesAt.size()) && ShareOfLife() <= RagesAt[static_cast<std::size_t>(RagesLeft - 1)])
		{
			--RagesLeft;
		}
	}

	bool FClassicOswaldFoe::RageOn()
	{
		enum : uint8 { GathersIt, HoldsIt, LetsItOut, ItGoes, IsOver };
		constexpr int32 LastsUnstruck = 600, Lasts = 1500, ReelsFor = 300;
		StrikeWith(OswaldFoeBlows[InRow]);
		bool bOver = false, bTurns = false;
		if (Beat() == GathersIt)
		{
			if (BeatBegins())
			{
				Play(Gathers);
				if (!bWild) { RageLeft = SinceStruck == 0 ? LastsUnstruck : Lasts; }
			}
			if (AnimationOver()) { EnterBeat(bWild ? ItGoes : HoldsIt); }
			if (!bWild) { bAsksAura = true; }
		}
		if (Beat() == HoldsIt && !Presses(Strikes)) { EnterBeat(LetsItOut); }
		if (Beat() == LetsItOut)
		{
			if (BeatBegins()) { Play(BreaksOut); }
			else if (AnimationOver()) { bOver = bTurns = bTrails = true; }
		}
		if (Beat() == ItGoes)
		{
			if (BeatBegins())
			{
				Restart(RageGoes);
				bTurns = true;
			}
			if (ReelsFor <= BeatSteps()) { EnterBeat(IsOver); }
		}
		if (Beat() == IsOver)
		{
			if (BeatBegins()) { Restart(IsHimselfAgain); }
			bOver = AnimationOver();
		}
		if (!bOver && Beat() < ItGoes) { bGuards = Stance.bGuardGiven = true; }
		if (bTurns) { TurnsOver(); }
		MoveBy(Motion());
		return bOver;
	}

	bool FClassicOswaldFoe::Eat()
	{
		static constexpr std::array<int16, 4> Shows{TakesOut, HoldsIt, Bites, Chews};
		constexpr uint8 ChewsOn = 4, IsDone = 5;
		constexpr int32 GlowsAt = 3, BurstsAt = 4, MendsHimAt = 1;
		constexpr std::size_t Hand = 3;
		constexpr float Mends = 0.1f;
		bool bOver = false;
		for (uint8 Each = 0; Each < Shows.size(); ++Each)
		{
			if (Beat() != Each) { continue; }
			if (BeatBegins()) { Play(Shows[Each]); }
			if (AnimationOver()) { EnterBeat(static_cast<uint8>(Each + 1)); }
		}
		if (Beat() == ChewsOn && !Presses(Strikes)) { EnterBeat(IsDone); }
		if (Beat() == IsDone)
		{
			if (BeatBegins()) { Play(HasEaten); }
			bOver = AnimationOver();
		}
		if (Animation() == TakesOut && KeyBegins(GlowsAt)) { Glows(GlowBegins); }
		if (Animation() == Bites && KeyBegins(BurstsAt)) { Glows(GlowBursts); }
		if (Animation() == HasEaten && KeyBegins(MendsHimAt))
		{
			bGlows = false;
			Mend(TruncateToInt32(static_cast<float>(MostLife()) * Mends), false);
			--MendsLeft;
		}
		GlowAt = MarkedPoint(Hand).value_or(Place);
		MoveBy(Motion());
		return bOver;
	}

	bool FClassicOswaldFoe::Stagger()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				FaceStriker();
				ThrowByBlow(0.7f, 0.15f, true, true, {0.3f, 0.05f});
				Play(Reeling);
				LosesHold();
			}
			else { bOver = AnimationOver(); }
		}
		MoveBy(OswaldMoves);
		return bOver;
	}

	bool FClassicOswaldFoe::FlyOff()
	{
		enum : uint8 { Begun, Flies, Falls, ReboundsNow, Lies, LiesStill, Rises };
		static constexpr int16 Falling[]{FliesBack, FallsBack, FallsBack, LandsBack};
		constexpr int32 LiesFor = 60;
		bool bOver = false;
		if (Beat() == Begun && BeatBegins())
		{
			if (!Presses(IsDown)) { EnterBeat(Flies); }
			LosesHold();
			if (bWild)
			{
				UntilRage = RagesAnewAfter;
				bWild = false;
			}
		}
		if (Beat() == Flies && BeatBegins()) { ThrowByBlow(0.7f, 0.5f, false, true, {0.2f, 0.2f}); }
		if (Beat() < ReboundsNow)
		{
			Blown(Falling);
			if (Beat() == Flies || Beat() == Falls) { Press(KeepsFlying); }
		}
		if (Beat() == ReboundsNow)
		{
			if (BeatBegins())
			{
				ThrowByBlow(0.7f, 0.3f, false, true, {0.2f, 0.2f});
				Play(LandsBack);
			}
			else if (Presses(IsDown)) { EnterBeat(Lies); }
		}
		if (Beat() == Lies)
		{
			if (BeatBegins()) { Restart(LiesThere); }
			else if (AnimationOver()) { EnterBeat(LiesStill); }
		}
		if (Beat() == LiesStill)
		{
			if (BeatBegins()) { Restart(LiesOn); }
			if (LiesFor <= BeatSteps()) { EnterBeat(Rises); }
		}
		if (Beat() == Rises)
		{
			if (IsDead()) { SetState(StaysDead); }
			else if (BeatBegins()) { Restart(GetsUp); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(OswaldMoves);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicOswaldFoe(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicOswaldFoe>(World, Flags); }
}

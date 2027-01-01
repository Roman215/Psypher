#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicSwing.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <span>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		using FPoint = std::array<float, 2>;

		constexpr float QuarterTurn = 1.5707964f, Degree = 0.017453292f;
		constexpr FClassicArtFiles VelvetArt{"VELBET_ENEMY.MBS", "VELBET_ENEMY.FTX"}, HooksArt{"AREA15_SIKAKE.MBP", "AREA15_SIKAKE.FTP"};
		constexpr FClassicArtFiles MemoryArt{"ONMEMORY.MBS", "ONMEMORY.FTX"}, EffectArt{"EFFECT.MBS", "EFFECT.FTX"};
		constexpr FClassicIconFiles VelvetIcon{{"VELBET_ENEMY_ICON.MBS", "VELBET_ENEMY_ICON.FTX"}, 0}, MemoryIcon{{"ONMEMORY_ICON.MBS", "ONMEMORY_ICON.FTX"}, 0},
			EffectIcon{{"EFFECT_ICON.MBS", "EFFECT_ICON.FTX"}, 0};

		/** What each of her blows is for: the first of those a strike has several of. */
		enum class EBlow : uint8 { First = 0, Second, Third, Thrust = 5, Sweep, Aloft = 8, AloftAgain, AloftLast, Upward, Crouched, Chain = 14, Fire };
		const FClassicSkill& BlowOf(EBlow Which, int32 More = 0) { return VelvetBlows[static_cast<std::size_t>(Which) + static_cast<std::size_t>(More)]; }

		/** What rises where a chain goes out of the view or the ground, and where a bomb bursts. */
		enum ESmoke : int32 { AboveView, AtGround };
	}

	class FClassicVelvetBomb;
	class FClassicVelvetChain;

	namespace
	{
		/** How a row of chains goes: aimed at whom she is after, the one straighter than the other; or to the left or the right by a table. */
		enum class EWay : uint8 { Aimed, AimedStraighter, ToTheRight, ToTheLeft };
		/** From where to where a chain goes: the ground and above the view are its ends. */
		using FLine = std::array<FPoint, 2>;
		constexpr float AtBottom = 102.0f, AtTop = -450.0f;
		constexpr int32 MostChains = 5;
	}

	/**
	 * Velvet as a foe, the second chapter's last: on the ground she strikes, leaps at her or away and throws bombs; for a while
	 * she hangs from one of four hooks up there, and lets chains go through the view. Struck enough she comes down.
	 */
	class FClassicVelvetFoe final : public FClassicFoe
	{
	public:
		FClassicVelvetFoe(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicFoe(InWorld, InFlags, VelvetFoes[0])
		{
			constexpr uint8 LayerOverGround = 4;
			constexpr int32 StandsThroughLong = 600;
			SetLayer(LayerOverGround);
			Press(FallsDown | SlowsDown);
			bLeavesArea = true;
			SteadyTime = StandsThroughLong;
			Swing.Picture.Use(World.FindArt(VelvetArt));
		}

		std::span<FClassicPicture* const> Over() override { return Swings; }

		/** The chains that are out, and whether they go on. */
		int32 ChainsOut = 0;
		bool bChainsGo = false;
		/** Smoke may rise above the view there again: once in a while in each stretch of the area. */
		bool SmokesAgain(float X);
		/** The next one of a row, from where the line of the one before ends (none: the first, from right before her). */
		void SendChain(EWay Way, FClassicVelvetChain* Last = nullptr);

	private:
		enum EPlan : uint8 { ComesUp, LeapsAtHer, GetsAway, ThrowsBomb, GoesToHook };
		enum EMove : uint8 { StandsBy = 5, TurnsRound, RunsUp, LeapsAbout, LashesOut, ThrowsOne = 12, Staggers, IsThrown, Rises };
		enum EPosture : uint8 { IsUp, Crouches, LooksUp, GoesUpward, Falls, Hovers };
		enum class EWhere : uint8 { OnGround, Hangs, HasChainsOut, ComesDown };
		static constexpr FZone CloseBy{-50.0f, -270.0f, 200.0f, 50.0f}, Before{-50.0f, -200.0f, 375.0f, 50.0f}, About{-80.0f, -200.0f, 300.0f, 50.0f},
			Overhead{-100.0f, -450.0f, 150.0f, 50.0f};
		static constexpr std::array<FPoint, 4> Hooks{{{600.0f, -200.0f}, {2100.0f, -200.0f}, {3600.0f, -200.0f}, {5100.0f, -200.0f}}};
		/** The steps until she goes up again, until she comes down, and until she has another bomb. */
		static constexpr int32 GoesUpAfter = 900, ComesDownAfter = 1500, NextBombAfter = 180;
		static constexpr int32 MostBombs = 3, RestsLittle = 5;

		void Do() override;
		void Move() override
		{
			FClassicFoe::Move();
			Swing.Carry(*this);
		}
		void Prepare(bool bHeld) override
		{
			FClassicFoe::Prepare(bHeld);
			if (Swing.bOn) { ShowAlone(Swing.Ready(), Swing.Hook, Side < 0.0f, bHeld); }
		}
		void Reflect() override;
		bool Carry(uint8 Number) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override;
		void ShowsFrozen() override { Play(0xE); }

		bool ComeUp();
		bool LeapAtHer();
		bool GetAway();
		bool ThrowBomb();
		bool GoToHook();

		bool Stand();
		bool TurnRound();
		bool Run();
		bool LeapAbout();
		bool LashOut();
		bool ThrowOne();
		bool Stagger();
		bool FliesOff();
		bool Rise();

		bool IsHerIn(const FZone& Zone) const { return Her() != nullptr && Zone.Holds(Place, Side, Her()->Place); }
		/** How far ahead of her the other is, not the shorter way round. */
		float HerAhead() const { return (HerX() - Place[0]) * Side; }
		/** Enough of her life is gone since she went up. */
		bool HasLostEnough() const { return ShareAtFirst <= 0.0f || ShareOfLife() <= ShareAtFirst - 0.15f; }
		bool RestsAtLast(uint8 InPart);
		/** A beat of a move: an animation from its start, over with it. */
		bool Shows(int32 Animation)
		{
			if (!BeatBegins()) { return AnimationOver(); }
			Restart(Animation);
			return false;
		}
		/** Down from the air: crouched when she is to be. */
		bool Lands(uint8 Standing, uint8 Crouching);
		void FacePressed()
		{
			if (Presses(GoesLeft)) { Face(-1.0f); }
			if (Presses(GoesRight)) { Face(1.0f); }
		}
		void Spring(const FClassicFoeMotion& By) { Lift(By.Lifts, By.MostLift); }
		void StrikeAsShown();
		void LetChainsGo();
		FClassicVelvetBomb& TakeBomb(int32 Which);
		void Throw(FClassicVelvetBomb& Bomb);

		FClassicSwing Swing;
		std::array<FClassicPicture*, 1> Swings{&Swing.Picture};
		bool bHasHooks = false;
		EWhere Where = EWhere::OnGround;
		std::size_t Hook = 0;
		float ShareAtFirst = 0.0f;
		int32 Clock = 0;
		int32 GoesUpAt = 0, ComesDownAt = 0, NextBombAt = 0;
		int32 Bombs = MostBombs, NextBomb = 0;
		FClassicVelvetBomb* InHand = nullptr;
		std::array<int32, 60> SmokesAt{};
	};

	/** A bomb: held, or flying until it comes down; then its fire, of three kinds, two of which spread. */
	class FClassicVelvetBomb final : public FClassicFoe
	{
	public:
		enum EKind : uint8 { Spreads, Lasts, SpreadsHigh };

		FClassicVelvetBomb(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicVelvetFoe& Whose, uint8 Which) : FClassicFoe(InWorld, InFlags, ItsKind), Whose(Whose)
		{
			constexpr uint8 LayerOfBombs = 5;
			bLeavesArea = bHidesLife = true;
			SetLayer(LayerOfBombs);
			SetState(Which);
		}

		bool IsStruckAway() const { return Part() == IsStruck; }
		void PutAt(const FPoint& At, float Towards)
		{
			Face(Towards);
			Place = At;
		}
		void Goes(const FPoint& Speeds)
		{
			Speed = Speeds;
			Enter(Flies);
		}

	private:
		enum EPart : uint8 { IsHeld, Flies, Smokes, Burns, IsStruck };
		static constexpr FClassicFoeKind ItsKind{0, {}, MemoryArt};

		bool Carry(uint8) override { return false; }
		void Do() override;
		void Struck(FClassicCharacter* By) override
		{
			if (By == nullptr || Smokes <= Part()) { return; }
			Face(-SideOf(By->Place[0]));
			Enter(IsStruck);
		}
		void Burn();
		void SpreadOn(int32 Most, int32 After, float Off);
		void ShowsFrom(const FClassicArtFiles& Art, const FClassicIconFiles& Icon, int32 Animation)
		{
			UseArt(World.FindArt(Art));
			SetIcon(Icon);
			Restart(Animation);
		}

		FClassicVelvetFoe& Whose;
		int32 Number = 0;
		bool bSpreads = true;
	};

	void FClassicVelvetBomb::Do()
	{
		constexpr std::array<int16, 3> Flying{0x1B9, 0x186, 0x1D0};
		constexpr float Gravity = 0.3f, MostFall = 32.0f, Spins = 15.0f * Degree;
		constexpr int32 SmokesFor = 25, Shattering = 0x241;
		constexpr uint8 LayerOfSmoke = 5, LayerOfShards = 3;
		Stance.bPassesThrough = true;
		if (Part() <= Flies)
		{
			if (Begins()) { ShowsFrom(MemoryArt, MemoryIcon, Flying[State()]); }
			if (Part() == Flies && (Steps() & 1) == 0) { Tilt += Spins; }
			if (Fall(Gravity, MostFall))
			{
				Rest();
				Tilt = 0.0f;
				Enter(Smokes);
			}
			Picture.Sprite.ShowTrack(0, false);
		}
		if (Part() == Smokes)
		{
			if (Begins())
			{
				FClassicEffect& Smoke = World.Effects.emplace_back();
				Smoke.Of = this;
				Smoke.Picture.Use(World.FindArt(HooksArt));
				Smoke.Picture.Set(AtGround);
				Smoke.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + LayerOfSmoke);
				Smoke.Place = {Place[0], Place[1] + 25.0f};
				Smoke.bMirrored = Side < 0.0f;
				bHidden = true;
			}
			if (SmokesFor <= Steps())
			{
				bHidden = false;
				Enter(Burns);
			}
		}
		if (Part() == Burns) { Burn(); }
		if (Part() == IsStruck)
		{
			if (Begins())
			{
				ShowsFrom(MemoryArt, MemoryIcon, Shattering);
				SetLayer(LayerOfShards);
				Rest();
				Tilt = 0.0f;
			}
			if (AnimationOver()) { bGone = true; }
		}
		if (Flies < Part()) { Stance.bUnhurt = true; }
	}

	void FClassicVelvetBomb::Burn()
	{
		constexpr std::array<int16, 3> Burning{0x03, 0x4A, 0x55};
		constexpr uint8 LayerOfFire = 7;
		if (Begins())
		{
			ShowsFrom(EffectArt, EffectIcon, Burning[State()]);
			SetLayer(LayerOfFire);
			if (State() == SpreadsHigh) { Scale = {1.5f, static_cast<float>(Number) * -0.1f + 1.8f}; }
		}
		StrikeWith(BlowOf(EBlow::Fire, State()));
		if (State() == Lasts)
		{
			constexpr int32 BurnsFor = 0x77;
			constexpr float Fades = 1.0f / 120.0f;
			if (Steps() <= BurnsFor) { return; }
			Stance.bHarmless = true;
			if (FadeAway(Fades)) { bGone = true; }
			return;
		}
		if (AnimationOver()) { bGone = true; }
		if (State() == Spreads) { SpreadOn(3, 0x14, 120.0f); }
		else { SpreadOn(4, 8, 80.0f); }
	}

	void FClassicVelvetBomb::SpreadOn(int32 Most, int32 After, float Off)
	{
		if (Most < Number || !bSpreads || Steps() < After) { return; }
		auto Next = std::make_unique<FClassicVelvetBomb>(World, Flags, Whose, State());
		Next->Number = Number + 1;
		Next->Enter(Burns);
		Next->PutAt({Side * Off + Place[0], Place[1]}, Side);
		World.AddTo(Whose, std::move(Next));
		bSpreads = false;
	}

	/** A chain of hers: it goes through the view from one end to the other along a line, and the next one from where it ended. */
	class FClassicVelvetChain final : public FClassicFoe
	{
	public:
		FClassicVelvetChain(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicVelvetFoe& InShe, const FLine& InLine, EWay InWay,
			FClassicVelvetChain* InLast, int32 InWaits)
			: FClassicFoe(InWorld, InFlags, ItsKind), She(InShe), Line(InLine), Way(InWay), Waits(InWaits), Last(InLast)
		{
			constexpr uint8 LayerOfChains = 5;
			SetIcon(VelvetIcon);
			SetLayer(LayerOfChains);
			bHidesLife = true;
			if (Last != nullptr)
			{
				Number = Last->Number + 1;
				Last->Next = this;
			}
			++She.ChainsOut;
		}

		const FLine& Goes() const { return Line; }
		int32 WhichOfRow() const { return Number; }

	private:
		enum EPart : uint8 { WaitsToGo, Smokes, GoesOut, HasGone, Stays, SmokesAgain, GoesBack, IsBack, IsOver };
		static constexpr FClassicFoeKind ItsKind{0, {}, VelvetArt};

		bool Carry(uint8) override { return false; }
		void Do() override;
		bool GoesUpward() const { return Line[1][1] - Line[0][1] <= 0.0f; }
		/** Along its line, so fast; true once it is past its end. */
		bool GoesAlong(float Fast, bool bBack);
		void Smoke(ESmoke Which);
		void SmokeAtStart() { Smoke(GoesUpward() ? AtGround : AboveView); }

		FClassicVelvetFoe& She;
		FLine Line;
		EWay Way;
		/** How long it waits before it goes, and which of its row it is. */
		int32 Waits = 0, Number = 0;
		FClassicVelvetChain* Last = nullptr;
		FClassicVelvetChain* Next = nullptr;
	};

	bool FClassicVelvetChain::GoesAlong(float Fast, bool bBack)
	{
		constexpr int32 Hastens = 0x1E;
		constexpr float NoLength = 1.1920929e-07f;
		FPoint To{Line[1][0] - Line[0][0], Line[1][1] - Line[0][1]};
		if (bBack) { To = {-To[0], -To[1]}; }
		const bool bUp = To[1] <= 0.0f;
		if (bUp ? Place[1] <= AtTop : AtBottom <= Place[1]) { return true; }
		if (!bBack && Steps() < Hastens) { Fast = (static_cast<float>(Steps()) * (1.0f / 30.0f) + 0.0f) * Fast; }
		const float Off = std::sqrt(To[0] * To[0] + To[1] * To[1]);
		if (NoLength <= Off)
		{
			const float Share = Fast / Off;
			Place = {To[0] * Share + Place[0], To[1] * Share + Place[1]};
		}
		if (bUp ? AtTop <= Place[1] : Place[1] <= AtBottom) { return false; }
		Smoke(bUp ? AboveView : AtGround);
		return true;
	}

	void FClassicVelvetChain::Smoke(ESmoke Which)
	{
		constexpr uint8 LayerOfSmoke = 7;
		FPoint At = Which == AtGround ? (Line[0][1] <= Line[1][1] ? Line[1] : Line[0]) : (Line[1][1] <= Line[0][1] ? Line[1] : Line[0]);
		if (Which == AtGround) { At[1] += 25.0f; }
		else
		{
			if (!She.SmokesAgain(At[0])) { return; }
			At[1] = Between(0.0f, -50.0f) + At[1];
		}
		if (IsOutOfSight()) { return; }
		FClassicEffect Made;
		Made.Of = this;
		Made.Picture.Use(World.FindArt(HooksArt));
		Made.Picture.Set(Which);
		Made.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + LayerOfSmoke);
		Made.Place = At;
		Made.bMirrored = (Draw() & 1) != 0;
		if (Which == AtGround) { Made.Taller = Between(0.5f, 1.0f); }
		else { Made.Larger = Between(0.8f, 1.0f); }
		World.Effects.push_back(std::move(Made));
	}

	void FClassicVelvetChain::Do()
	{
		constexpr int32 GoingOut = 0xB8, GoingBack = 0xB9, Staying = 0xBA;
		constexpr int32 SmokesFor = 15, StaysFor = 90, SmokesAgainFor = 10, IsOverFor = 180;
		constexpr float GoesFast = 40.0f, GoesBackFast = 60.0f, BackSooner = 1.5f;
		Stance.bPassesThrough = true;
		bGroundless = true;
		if (Part() == WaitsToGo)
		{
			if (Begins())
			{
				bLeavesArea = bNoShadow = bHidden = true;
				Restart(GoingOut);
				Place = Line[0];
				Tilt = Atan2f(Line[1][1] - Line[0][1], Line[1][0] - Line[0][0]);
			}
			if (!She.bChainsGo) { Enter(IsBack); }
			else if (Waits <= Steps())
			{
				SmokeAtStart();
				Enter(Smokes);
			}
		}
		if (Part() == Smokes && SmokesFor <= Steps())
		{
			bHidden = false;
			Enter(GoesOut);
		}
		if (Part() == GoesOut && GoesAlong(GoesFast, false)) { Enter(Number + 1 < MostChains ? HasGone : Stays); }
		if (Part() == HasGone)
		{
			Play(Staying);
			if (!She.bChainsGo) { Enter(SmokesAgain); }
			else
			{
				She.SendChain(Way, this);
				Enter(Stays);
			}
		}
		if (Part() == Stays)
		{
			if (Begins())
			{
				Play(Staying);
				Until = Next != nullptr ? 0 : StaysFor;
			}
			if (Next == nullptr && (!She.bChainsGo || Until <= Steps())) { Enter(SmokesAgain); }
		}
		if (Part() == SmokesAgain)
		{
			// Now where it ended.
			if (Begins()) { Smoke(GoesUpward() ? AboveView : AtGround); }
			if (SmokesAgainFor <= Steps()) { Enter(GoesBack); }
		}
		if (Part() == GoesBack)
		{
			if (Begins()) { Restart(GoingBack); }
			if (GoesAlong(GoesBackFast, true)) { Enter(IsBack); }
		}
		if (Part() == IsBack)
		{
			if (Begins())
			{
				bHidden = true;
				Until = static_cast<int32>(static_cast<float>(Waits) / BackSooner);
			}
			if (Until <= Steps())
			{
				if (Last != nullptr) { Last->Next = Next; }
				if (Next != nullptr) { Next->Last = Last; }
				Last = Next = nullptr;
				--She.ChainsOut;
				Enter(IsOver);
			}
		}
		if (Part() == IsOver && IsOverFor <= Steps()) { bGone = true; }
		if (Part() <= GoesOut) { StrikeWith(BlowOf(EBlow::Chain)); }
		else { Stance.bHarmless = true; }
	}

	bool FClassicVelvetFoe::SmokesAgain(float X)
	{
		constexpr float Stretch = 100.0f;
		constexpr int32 After = 1600;
		int32& At = SmokesAt[static_cast<std::size_t>(World.Within(X) / Stretch) % SmokesAt.size()];
		if (Clock < At) { return false; }
		At = Clock + After;
		return true;
	}

	void FClassicVelvetFoe::SendChain(EWay Way, FClassicVelvetChain* Last)
	{
		constexpr float Long = 500.0f, WaitsShare = 10.0f, RightBefore = 30.0f, Up = 100.0f;
		// A line drawn out from the one end to the other, the way it goes.
		const auto DrawnOut = [this](const FPoint& From, const FPoint& To)
		{
			const float Down = To[1] - From[1], Angle = Atan2f(Down, To[0] - From[0]);
			const float Starts = Down <= 0.0f ? AtBottom : AtTop, Ends = 0.0f < Down ? AtBottom : AtTop;
			const float X = World.Around(Tanf(-(Angle + QuarterTurn)) * (Starts - To[1]) + To[0]);
			return FLine{{{X, Starts}, {X + (Ends - Starts) / Tanf(Angle), Ends}}};
		};
		const FPoint First{Side * RightBefore + Place[0], Place[1]};
		const FLine After = Last != nullptr ? Last->Goes() : DrawnOut(First, {First[0], First[1] - Up});
		const float X = World.Around(After[1][0]);
		FPoint From{X, After[1][1]};
		float Angle = 0.0f;
		if (Way == EWay::ToTheRight || Way == EWay::ToTheLeft)
		{
			constexpr std::array<float, MostChains> Off{100.0f, 120.0f, 150.0f, -80.0f, 10.0f}, Turned{1.5707964f, -2.0943952f, 1.7453293f, -1.0471976f, 1.5707964f};
			const std::size_t Number = Last != nullptr ? static_cast<std::size_t>(Last->WhichOfRow()) + 1 : 0;
			const float To = Way == EWay::ToTheRight ? 1.0f : -1.0f;
			Angle = To * (Turned[Number] - QuarterTurn) + QuarterTurn;
			From[0] = X + To * Off[Number];
		}
		else
		{
			constexpr float Least = 100.0f, Furthest = 150.0f, OverHer = 100.0f, Strays = 0.08726646f;
			const FPoint Hers = World.Played != nullptr ? World.Played->Place : FPoint{};
			const float HerX = World.Around(Hers[0]), Reach = Between(Least, Furthest);
			From[0] = std::max(-Reach, std::min(Reach, HerX - X)) + X;
			const float Aims = Atan2f(Hers[1] - OverHer - From[1], HerX - From[0]), Strayed = Between(-Strays, Strays);
			const float Straight = 0.0f < After[1][1] - After[0][1] ? -QuarterTurn : QuarterTurn, Within = Way == EWay::AimedStraighter ? 0.2617994f : 0.5235988f;
			Angle = std::min(Within + Straight, std::max(Straight - Within, Strayed + Aims));
		}
		int32 Waits = 0;
		if (Last != nullptr)
		{
			const float Aside = World.Around(From[0]) - World.Around(After[1][0]), Down = From[1] - After[1][1];
			Waits = static_cast<int32>(std::sqrt(Down * Down + Aside * Aside) / WaitsShare);
		}
		const FPoint To{Cosf(Angle) * Long + From[0], Sinf(Angle) * Long + From[1]};
		World.AddTo(*this, std::make_unique<FClassicVelvetChain>(World, Flags, *this, DrawnOut(From, To), Way, Last, Waits));
	}

	void FClassicVelvetFoe::Do()
	{
		constexpr uint8 LayerOfHooks = 3;
		if (!std::exchange(bHasHooks, true))
		{
			for (std::size_t Which = 0; Which < Hooks.size(); ++Which)
			{
				FClassicEffect& Made = World.Effects.emplace_back();
				Made.Of = this;
				Made.bEndsAtMark = false;
				Made.Picture.Use(World.FindArt(HooksArt));
				Made.Picture.Set(2);
				Made.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + LayerOfHooks);
				Made.Place = Hooks[Which];
				Made.bMirrored = (Which & 1) != 0;
			}
		}
		FClassicFoe::Do();
	}

	void FClassicVelvetFoe::Reflect()
	{
		if (Where != EWhere::OnGround)
		{
			Press(Aloft);
			Stance.bPassesThrough = true;
		}
		++Clock;
		if (Bombs < MostBombs && NextBombAt <= Clock)
		{
			NextBombAt = Clock + NextBombAfter;
			++Bombs;
		}
		if (Where == EWhere::Hangs && ComesDownAt <= Clock) { Where = EWhere::ComesDown; }
	}

	bool FClassicVelvetFoe::Carry(uint8 Number)
	{
		switch (Number)
		{
			case ComesUp: return ComeUp();
			case LeapsAtHer: return LeapAtHer();
			case GetsAway: return GetAway();
			case ThrowsBomb: return ThrowBomb();
			case GoesToHook: return GoToHook();
			case StandsBy: return Stand();
			case TurnsRound: return TurnRound();
			case RunsUp: return Run();
			case LeapsAbout: return LeapAbout();
			case LashesOut: return LashOut();
			case ThrowsOne: return ThrowOne();
			case Staggers: return Stagger();
			case IsThrown: return FliesOff();
			case Rises: return Rise();
			default: return false;
		}
	}

	void FClassicVelvetFoe::Choose()
	{
		constexpr float LeastToGoUp = 0.2f, MostToGoUp = 0.9f;
		constexpr int32 HalfOften = 600;
		const float Left = ShareOfLife();
		if (Where != EWhere::OnGround || (LeastToGoUp <= Left && Left <= MostToGoUp && GoesUpAt <= Clock)) { return SetState(GoesToHook); }
		const int32 Off = static_cast<int32>(OffHer());
		if (0 < Bombs && Draw() % (Off + HalfOften) < Off) { return SetState(ThrowsBomb); }
		switch (State())
		{
			case ComesUp: return SetState(static_cast<uint8>(Pick({1, 3, 4})));
			case LeapsAtHer: return SetState(static_cast<uint8>(Pick({6, 1, 4})));
			case GetsAway: return SetState(static_cast<uint8>(Pick({6, 3, 1})));
			default: return SetState(static_cast<uint8>(Pick({6, 3, 4})));
		}
	}

	void FClassicVelvetFoe::Struck(FClassicCharacter* By)
	{
		if (Where == EWhere::OnGround) { return Hurt(By, Landed() ? static_cast<int32>(Staggers) : NoState, IsThrown); }
		if (Where != EWhere::Hangs) { Stance.bKeepsLast = true; }
		LoseLife(By, IsThrown);
		if (HasLostEnough())
		{
			if (Where != EWhere::Hangs) { Where = EWhere::ComesDown; }
			else if (!IsDead())
			{
				SetState(IsThrown);
				Where = EWhere::OnGround;
				GoesUpAt = Clock + GoesUpAfter;
			}
		}
		if (IsDead()) { Where = EWhere::OnGround; }
	}

	bool FClassicVelvetFoe::RestsAtLast(uint8 InPart)
	{
		if (Part() != InPart) { return false; }
		if (Begins())
		{
			Hold(0);
			Until = RestsLittle;
		}
		return Until <= Steps();
	}

	bool FClassicVelvetFoe::ComeUp()
	{
		static constexpr uint8 Moves[]{TurnsRound, RunsUp, StandsBy, LashesOut, StandsBy};
		constexpr float Furthest = 1200.0f;
		constexpr int32 RunsFor = 0xB4, LooksEvery = 0x14;
		TurnsToHer(0);
		if (Part() == 1)
		{
			const float Off = HerAhead();
			const bool bCloseBy = IsHerIn(CloseBy), bOver = IsHerIn(Overhead);
			if (Begins() && !bCloseBy && Off < Furthest && 0.0f < Off && !bOver) { Hold(WayAhead()); }
			if (RunsFor < Steps() || Off < 0.0f || ((bCloseBy || bOver) && Steps() % LooksEvery == 0)) { Hold(0); }
		}
		if (Part() == 2 && Begins())
		{
			if (IsHerIn(Overhead) && Pick({1, 3}) == 0) { Hold(GoesUp); }
			else { Enter(3); }
		}
		return RestsAtLast(4) || Row(Moves);
	}

	bool FClassicVelvetFoe::LeapAtHer()
	{
		static constexpr uint8 Moves[]{TurnsRound, StandsBy, LeapsAbout, TurnsRound, RunsUp, StandsBy};
		constexpr float FarOff = 400.0f, AgainPast = 450.0f, HoversPast = 800.0f, Near = 200.0f, Furthest = 600.0f;
		constexpr int32 LeapsFor = 300, RunsFor = 299;
		const float Off = HerAhead();
		TurnsToHer(0);
		if (Part() == 1) { Enter(FarOff < Off ? 2 : 4); }
		if (Part() == 2)
		{
			if (Begins())
			{
				Hold(WayAhead());
				Press(Strikes);
			}
			if (Steps() <= LeapsFor && ((Posture == Falls && HoversPast < Off) || (Posture == GoesUpward && AgainPast < Off))) { Press(Strikes); }
		}
		TurnsToHer(3);
		if (Part() == 4)
		{
			const bool bWithin = Near < Off && Off < Furthest;
			if (Begins()) { Hold(bWithin ? WayAhead() : 0); }
			if (Off < Near || Furthest < Off || RunsFor < Steps()) { Hold(0); }
		}
		return RestsAtLast(5) || Row(Moves);
	}

	bool FClassicVelvetFoe::GetAway()
	{
		static constexpr uint8 Moves[]{StandsBy, LashesOut, LeapsAbout, TurnsRound, StandsBy};
		constexpr float FarOff = 500.0f, HoversWithin = 700.0f;
		constexpr int32 LeapsFor = 0x1E0;
		const float Off = std::fabs(HerX() - Place[0]);
		if (Part() == 0 && Begins())
		{
			// It draws whether she strikes low, and always does.
			if (IsHerIn(About) && 0 <= Draw()) { Hold(GoesDown); }
			else { Enter(2); }
		}
		if (Part() == 2)
		{
			bool bLeaps = true;
			if (Begins())
			{
				bLeaps = Off <= FarOff;
				if (!bLeaps) { Enter(4); }
				else
				{
					constexpr std::array<uint32, 3> Ways{GoesRight, GoesLeft, 0};
					Hold(Ways[Pick({3, 3, 1})]);
					Press(Strikes);
				}
			}
			if (bLeaps && Steps() <= LeapsFor && ((Posture == Falls && Off < HoversWithin) || (Posture == GoesUpward && Off < FarOff)))
			{
				Hold(WayTo(HerX()) == GoesLeft ? GoesRight : GoesLeft);
				Press(Strikes);
			}
		}
		TurnsToHer(3);
		const bool bRested = RestsAtLast(4);
		return (bRested && Posture == IsUp) || Row(Moves);
	}

	bool FClassicVelvetFoe::ThrowBomb()
	{
		static constexpr uint8 Moves[]{TurnsRound, ThrowsOne, StandsBy};
		TurnsToHer(0);
		if (Part() == 1 && Begins() && Bombs < 1) { Enter(2); }
		return (Part() == 2 && HasRested()) || Row(Moves);
	}

	bool FClassicVelvetFoe::GoToHook()
	{
		enum : uint8 { GoesUpThere, TurnsToWhom, Throws, IsAbout, LetsThemGo, StandsAgain, GoesDownThere, RestsThere };
		static constexpr uint8 Moves[]{Rises, TurnsRound, ThrowsOne, StandsBy, LashesOut, StandsBy, Rises, StandsBy};
		constexpr float TooFar = 2200.0f, TooNear = 300.0f, ChainsWithin = 1100.0f;
		const float Off = OffHer();
		if (Part() == GoesUpThere && Begins() && Where != EWhere::OnGround)
		{
			Enter(Where == EWhere::ComesDown ? GoesDownThere : TurnsToWhom);
			Place = Hooks[Hook];
		}
		TurnsToHer(TurnsToWhom);
		if (Part() == Throws && Begins())
		{
			const int32 Far = static_cast<int32>(Off);
			if (TooFar < Off || Off < TooNear || Bombs < 1 || Far <= Draw() % (Far + 300)) { Enter(IsAbout); }
		}
		if (Part() == IsAbout && Begins()) { Enter(Where == EWhere::ComesDown ? GoesDownThere : ChainsWithin < Off ? RestsThere : LetsThemGo); }
		if (Part() == LetsThemGo)
		{
			if (Begins()) { Hold(Strikes); }
			if (Where == EWhere::ComesDown) { LetGoOf(Strikes); }
		}
		if (Part() == StandsAgain && Begins()) { Enter(Where == EWhere::ComesDown ? GoesDownThere : RestsThere); }
		if (Part() == GoesDownThere) { Begins(); }
		return (Part() == RestsThere && HasRested()) || Row(Moves);
	}

	bool FClassicVelvetFoe::Stand()
	{
		enum : uint8 { Looks, IsStanding, GoesLow, IsLow, GetsUp, LooksUpward, IsLookingUp, LooksAhead };
		bool bOver = false;
		if (Beat() == Looks)
		{
			if (Posture == IsUp) { EnterBeat(IsStanding); }
			else if (Posture == Crouches) { EnterBeat(IsLow); }
			else if (Posture == LooksUp) { EnterBeat(IsLookingUp); }
		}
		if (Beat() == IsStanding)
		{
			if (BeatBegins()) { Play(2); }
			else { bOver = AnimationOver(); }
			if (!bOver)
			{
				if (Presses(GoesDown)) { EnterBeat(GoesLow); }
				if (Presses(GoesUp)) { EnterBeat(LooksUpward); }
			}
		}
		if (Beat() == GoesLow)
		{
			if (BeatBegins())
			{
				Posture = Crouches;
				Restart(0x38);
			}
			else { bOver = AnimationOver() || bOver; }
		}
		if (Beat() == IsLow)
		{
			Play(0x3B);
			if (!Presses(GoesDown)) { EnterBeat(GetsUp); }
		}
		if (Beat() == GetsUp)
		{
			if (BeatBegins())
			{
				Posture = IsUp;
				Play(0x39);
			}
			else { bOver = AnimationOver(); }
		}
		if (Beat() == LooksUpward)
		{
			if (BeatBegins())
			{
				Posture = LooksUp;
				Restart(3);
			}
			else { bOver = AnimationOver() || bOver; }
		}
		if (Beat() == IsLookingUp)
		{
			Play(4);
			if (!Presses(GoesUp)) { EnterBeat(LooksAhead); }
		}
		if (Beat() == LooksAhead)
		{
			if (BeatBegins())
			{
				Posture = IsUp;
				Play(5);
			}
			else { bOver = AnimationOver(); }
		}
		MoveBy(VelvetMoves);
		return bOver;
	}

	bool FClassicVelvetFoe::TurnRound()
	{
		constexpr int32 Turning = 6, IsTurned = 7, TurningLow = 0x3D;
		bool bOver = false;
		if (Posture == Crouches) { bOver = TurnsAbout(TurningLow); }
		else if (Posture == IsUp || Posture == LooksUp)
		{
			if (Beat() == 0)
			{
				if (!BeatBegins())
				{
					if (AnimationOver()) { EnterBeat(1); }
				}
				else if (!PressesBack()) { bOver = true; }
				else
				{
					Face(-Side);
					Restart(Turning);
				}
			}
			if (Beat() == 1)
			{
				bOver = Shows(IsTurned);
				if (bOver) { Posture = IsUp; }
			}
		}
		MoveBy(VelvetMoves);
		return bOver;
	}

	bool FClassicVelvetFoe::Run()
	{
		enum : uint8 { Starts, IsRunning, Stops };
		bool bOver = false;
		if (Beat() == Starts)
		{
			if (BeatBegins())
			{
				if (WayAhead() != (Presses() & AnyWay)) { return true; }
				Restart(0x2E);
			}
			else if (AnimationOver()) { EnterBeat(IsRunning); }
			else { Push(VelvetMoves.Gain, VelvetMoves.Most); }
		}
		if (Beat() == IsRunning)
		{
			Play(0x30);
			if (WayAhead() == (Presses() & AnyWay)) { Push(VelvetMoves.Gain, VelvetMoves.Most); }
			else { EnterBeat(Stops); }
		}
		if (Beat() == Stops)
		{
			if (BeatBegins()) { Play(0x32); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(VelvetMoves);
		return bOver;
	}

	bool FClassicVelvetFoe::Lands(uint8 Standing, uint8 Crouching)
	{
		bool bOver = false;
		if (Beat() == Standing)
		{
			if (!BeatBegins()) { bOver = AnimationOver(); }
			else if (Presses(GoesDown)) { EnterBeat(Crouching); }
			else
			{
				Restart(0x15);
				Posture = IsUp;
			}
		}
		if (Beat() == Crouching && Shows(0x16))
		{
			bOver = true;
			Posture = Crouches;
		}
		return bOver;
	}

	bool FClassicVelvetFoe::LeapAbout()
	{
		enum : uint8 { Ducks, GoesAloft, ComesDownAgain, LeapsAgain, FallsOn, SwingsBy, SpringsOff, FallsLast, LandsUp, LandsLow };
		constexpr float LowOver = 300.0f;
		constexpr std::array<int32, 2> LetsFall{7, 8};
		constexpr int32 LetsGo = 9, KeyTrack = 1;
		const float Height = Ground - Place[1];
		const bool bOnceMore = Height < LowOver && Presses(Strikes);
		if (Beat() == Ducks)
		{
			if (BeatBegins())
			{
				if (!Presses(Strikes)) { return true; }
				Restart(0x11);
			}
			else if (AnimationOver()) { EnterBeat(GoesAloft); }
		}
		if (Beat() == GoesAloft)
		{
			if (BeatBegins())
			{
				Restart(0x12);
				Spring(VelvetMoves);
				Posture = GoesUpward;
			}
			if (Speed[1] < 0.0f) { GoBy(VelvetMoves); }
			else { EnterBeat(ComesDownAgain); }
		}
		if (Beat() == ComesDownAgain)
		{
			if (BeatBegins()) { Restart(0x13); }
			if (Landed()) { EnterBeat(LandsUp); }
			else if (bOnceMore) { EnterBeat(LeapsAgain); }
			else { GoBy(VelvetMoves); }
		}
		if (Beat() == LeapsAgain)
		{
			const bool bStarts = BeatBegins();
			if (bStarts)
			{
				FacePressed();
				Restart(0x17);
				Spring(VelvetMoves);
				Posture = Falls;
			}
			if (!bStarts && AnimationOver()) { EnterBeat(FallsOn); }
			else { GoBy(VelvetMoves); }
		}
		if (Beat() == FallsOn)
		{
			if (BeatBegins()) { Restart(0x14); }
			if (Landed()) { EnterBeat(LandsUp); }
			else if (bOnceMore) { EnterBeat(SwingsBy); }
			else { GoBy(VelvetMoves); }
		}
		if (Beat() == SwingsBy)
		{
			if (BeatBegins())
			{
				FacePressed();
				Restart(0x18);
				Posture = Hovers;
				Rest();
				Swing.Begin(*this, 0x19);
			}
			if (KeyBegins(LetsFall[0], KeyTrack) || KeyBegins(LetsFall[1], KeyTrack))
			{
				constexpr FPoint Beside{30.0f, -100.0f};
				FClassicVelvetBomb& Bomb = TakeBomb(Draw() % 3);
				Bomb.PutAt({Side * Beside[0] + Place[0], Beside[1] + Place[1]}, Side);
				Bomb.Goes({Side * 5.0f, -8.0f});
			}
			if (KeyBegins(LetsGo, KeyTrack)) { EnterBeat(SpringsOff); }
			else { Press(Aloft | KeepsGoing | KeepsFlying); }
		}
		if (Beat() == SpringsOff)
		{
			if (BeatBegins())
			{
				Restart(0x1A);
				Push(VelvetSprings.Gain, VelvetSprings.Most);
				Spring(VelvetSprings);
			}
			else if (AnimationOver()) { EnterBeat(FallsLast); }
		}
		if (Beat() == FallsLast)
		{
			if (BeatBegins())
			{
				Posture = Falls;
				Restart(0x14);
			}
			if (Landed()) { EnterBeat(LandsUp); }
			else if (bOnceMore)
			{
				EnterBeat(SwingsBy);
				return false;
			}
		}
		const bool bOver = Lands(LandsUp, LandsLow);
		MoveBy(VelvetMoves);
		return bOver;
	}

	void FClassicVelvetFoe::StrikeAsShown()
	{
		const int32 AtKey = TrackKey(1);
		switch (Animation())
		{
			case 0x1B: return StrikeWith(BlowOf(EBlow::Aloft));
			case 0x1D: return StrikeWith(BlowOf(EBlow::AloftAgain));
			case 0x1F: return StrikeWith(BlowOf(EBlow::AloftLast));
			case 0x20: return StrikeWith(BlowOf(EBlow::First));
			case 0x22: return StrikeWith(BlowOf(EBlow::Second));
			case 0x24: return StrikeWith(BlowOf(EBlow::Third, AtKey < 2 ? 0 : AtKey < 4 ? 1 : 2));
			case 0x26: return StrikeWith(BlowOf(EBlow::Thrust));
			case 0x27: return StrikeWith(BlowOf(EBlow::Sweep, AtKey < 2 ? 0 : 1));
			case 0x28: return StrikeWith(BlowOf(EBlow::Upward));
			case 0x3C: return StrikeWith(BlowOf(EBlow::Crouched, AtKey < 2 ? 0 : 1));
			default: return;
		}
	}

	void FClassicVelvetFoe::LetChainsGo()
	{
		constexpr float Nearby = 100.0f, FarOff = 400.0f, AllOften = 300.0f, NotFar = 150.0f;
		constexpr uint8 LayerOfSmoke = 7;
		constexpr FPoint From{30.0f, -400.0f};
		FClassicEffect& Smoke = World.Effects.emplace_back();
		Smoke.Of = this;
		Smoke.Picture.Use(World.FindArt(HooksArt));
		Smoke.Picture.Set(AboveView);
		Smoke.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + LayerOfSmoke);
		// It draws a side for the smoke, and gives it her own.
		Draw();
		Smoke.bMirrored = Side < 0.0f;
		Smoke.Place = {Side * From[0] + Place[0], From[1] + Place[1]};
		const float Off = OffHer();
		std::array<EWay, 2> Both{EWay::ToTheRight, EWay::ToTheLeft};
		if (FarOff <= Off) { Both = {EWay::Aimed, EWay::AimedStraighter}; }
		else if (Nearby < Off)
		{
			const int32 Seldom = static_cast<int32>(AllOften - (Off - Nearby)), Often = static_cast<int32>(AllOften - static_cast<float>(Seldom));
			// The nearer she still is, the more often one of the two is aimed at her, on the side Velvet looks to.
			if (Pick({Often * 2, Seldom}) == 0) { Both[0.0f < Side ? 1 : 0] = Off - Nearby <= NotFar ? EWay::AimedStraighter : EWay::Aimed; }
		}
		for (const EWay Way : Both) { SendChain(Way); }
		bChainsGo = true;
		if (Where == EWhere::Hangs) { Where = EWhere::HasChainsOut; }
	}

	bool FClassicVelvetFoe::LashOut()
	{
		enum : uint8
		{
			Looks, StrikesFirst, StrikesNext = 3, StrikesThird = 5, StrikesOut, Thrusts, SweepsUp, StrikesAloft, StrikesAloftAgain, StrikesDown, StrikesLast, LandsUp, LandsLow,
			StrikesLow, StrikesUpward, LiftsChains, HoldsChains, LetsGo,
		};
		constexpr int32 ChainsKey = 0xF;
		bool bOver = false;
		if (Beat() == Looks)
		{
			constexpr std::array<uint8, 5> First{StrikesFirst, StrikesLow, StrikesUpward, StrikesAloft, StrikesAloft};
			if (Where != EWhere::OnGround) { EnterBeat(LiftsChains); }
			else if (Posture < First.size()) { EnterBeat(First[Posture]); }
		}
		if (Beat() == StrikesFirst && Shows(0x20)) { EnterBeat(StrikesNext); }
		if (Beat() == StrikesNext && Shows(0x22)) { EnterBeat(StrikesThird); }
		if (Beat() == StrikesThird && Shows(0x24)) { EnterBeat(IsHerIn(CloseBy) ? SweepsUp : IsHerIn(Before) ? Thrusts : StrikesOut); }
		if (Beat() == StrikesOut) { bOver = Shows(0x25); }
		if (Beat() == Thrusts) { bOver = Shows(0x26); }
		if (Beat() == SweepsUp) { bOver = Shows(0x27); }
		if (Beat() == StrikesAloft && Shows(0x1B)) { EnterBeat(StrikesAloftAgain); }
		if (Beat() == StrikesAloftAgain && Shows(0x1D)) { EnterBeat(Posture == Falls ? StrikesDown : StrikesLast); }
		if (Beat() == StrikesDown && BeatBegins()) { Restart(0x1F); }
		if (Beat() == StrikesLast && BeatBegins()) { Restart(0x1E); }
		if (StrikesAloft <= Beat() && Beat() <= StrikesLast && Landed()) { EnterBeat(LandsUp); }
		if (Beat() == LandsUp || Beat() == LandsLow) { bOver = Lands(LandsUp, LandsLow); }
		if (Beat() == StrikesLow) { bOver = Shows(0x3C); }
		if (Beat() == StrikesUpward)
		{
			bOver = Shows(0x28);
			if (bOver) { Posture = IsUp; }
		}
		if (Beat() == LiftsChains)
		{
			if (BeatBegins()) { Restart(0x50); }
			else if (KeyBegins(ChainsKey))
			{
				EnterBeat(HoldsChains);
				LetChainsGo();
			}
		}
		if (Beat() == HoldsChains)
		{
			if (!Presses(Strikes)) { bChainsGo = false; }
			if (ChainsOut == 0) { EnterBeat(LetsGo); }
		}
		if (Beat() == LetsGo)
		{
			if (BeatBegins())
			{
				if (Where == EWhere::HasChainsOut) { Where = EWhere::Hangs; }
				Restart(0x51);
			}
			else { bOver = AnimationOver(); }
		}
		StrikeAsShown();
		MoveBy(VelvetMoves);
		return bOver;
	}

	FClassicVelvetBomb& FClassicVelvetFoe::TakeBomb(int32 Which)
	{
		Bombs = std::max(Bombs - 1, 0);
		NextBombAt = Clock + NextBombAfter;
		return static_cast<FClassicVelvetBomb&>(World.AddTo(*this, std::make_unique<FClassicVelvetBomb>(World, Flags, *this, static_cast<uint8>(Which))));
	}

	bool FClassicVelvetFoe::ThrowOne()
	{
		enum : uint8 { TakesOne, Holds, ThrowsFar, LetsFall };
		constexpr std::array<uint8, 6> Kinds{FClassicVelvetBomb::Spreads, FClassicVelvetBomb::Spreads, FClassicVelvetBomb::Lasts, FClassicVelvetBomb::Lasts,
			FClassicVelvetBomb::SpreadsHigh, FClassicVelvetBomb::SpreadsHigh};
		constexpr float FarOff = 300.0f, Slowly = 3.0f;
		constexpr int32 ThrowsKey = 6, LetsFallKey = 1;
		const bool bStarts = Beat() == TakesOne && BeatBegins();
		if (bStarts || (InHand != nullptr && InHand->IsStruckAway())) { InHand = nullptr; }
		bool bOver = false;
		if (Beat() == TakesOne)
		{
			if (bStarts) { Play(0x3E); }
			if (AnimationOver())
			{
				EnterBeat(Holds);
				InHand = &TakeBomb(Kinds[static_cast<std::size_t>(NextBomb)]);
				NextBomb = (NextBomb + 1) % static_cast<int32>(Kinds.size());
			}
		}
		if (Beat() == Holds)
		{
			if (BeatBegins()) { Play(0x40); }
			if (AnimationOver())
			{
				if (Her() != nullptr) { Face(SideOf(HerX())); }
				EnterBeat(FarOff <= OffHer() ? ThrowsFar : LetsFall);
			}
		}
		if (Beat() == ThrowsFar)
		{
			if (BeatBegins()) { Play(0x46); }
			if (InHand != nullptr && KeyBegins(ThrowsKey)) { Throw(*std::exchange(InHand, nullptr)); }
			bOver = AnimationOver();
		}
		if (Beat() == LetsFall)
		{
			if (BeatBegins()) { Play(0x44); }
			if (InHand != nullptr && KeyBegins(LetsFallKey))
			{
				const float Angle = Side * -0.5235988f + QuarterTurn;
				std::exchange(InHand, nullptr)->Goes({Cosf(Angle) * Slowly, Sinf(Angle) * Slowly});
			}
			bOver = AnimationOver();
		}
		if (InHand != nullptr) { InHand->PutAt(MarkedPoint().value_or(Place), Side); }
		if (bOver && InHand != nullptr) { std::exchange(InHand, nullptr)->bGone = true; }
		MoveBy(VelvetMoves);
		return bOver;
	}

	void FClassicVelvetFoe::Throw(FClassicVelvetBomb& Bomb)
	{
		constexpr float Gravity = 0.3f;
		constexpr int32 AheadOfHer = 0x14;
		FPoint Way = Her() != nullptr ? FPoint{HerX() - Bomb.Place[0], Her()->Ground - Bomb.Place[1]} : FPoint{};
		const auto AngleFor = [&]
		{
			const float Far = std::sqrt(Way[1] * Way[1] + Way[0] * Way[0]);
			const float Turned = Where == EWhere::OnGround ? (Far < 1200.0f ? -2.6179938f : -2.3561945f) : Far < 600.0f ? -1.3089969f : Far < 1200.0f ? -1.5707964f : -2.0943952f;
			return Side * Turned + QuarterTurn;
		};
		float Angle = AngleFor();
		// It draws whether it is thrown to where she will be, and always is.
		const int32 Steps = LobSteps(Angle, Gravity, Way) + (0 <= Draw() ? AheadOfHer : 0);
		if (Steps != 0 && Her() != nullptr)
		{
			const float For = static_cast<float>(Steps);
			Way = {For * Her()->Speed[0] + HerX() - Bomb.Place[0], For * Her()->Speed[1] + Her()->Ground - Bomb.Place[1]};
			Angle = AngleFor();
			Draw();
		}
		const float Fast = LobSpeed(Angle, Gravity, Way);
		Bomb.Goes({Cosf(Angle) * Fast, Sinf(Angle) * Fast});
	}

	bool FClassicVelvetFoe::Stagger()
	{
		bool bOver = false;
		if (BeatBegins())
		{
			FaceStriker();
			ThrowByBlow(0.7f, 0.15f, true, true, {0.3f, 0.05f});
			Play(8);
		}
		else if (AnimationOver())
		{
			bOver = true;
			Posture = IsUp;
		}
		MoveBy(VelvetMoves);
		return bOver;
	}

	bool FClassicVelvetFoe::FliesOff()
	{
		enum : uint8 { Flies, FallsOn, HitsGround = 3, Settles, Lies, IsOver };
		constexpr int32 LiesFor = 0x3C;
		bool bOver = false;
		if (Beat() == Flies)
		{
			const bool bStarts = BeatBegins();
			if (bStarts)
			{
				FaceStriker();
				Restart(9);
				ThrowByBlow(0.7f, 0.5f, false, true, {0.2f, 0.2f});
			}
			if (bStarts ? !Presses(IsDown) : AnimationOver()) { EnterBeat(FallsOn); }
		}
		if (Beat() == FallsOn)
		{
			if (BeatBegins()) { Restart(0xA); }
			if (Presses(IsDown)) { EnterBeat(HitsGround); }
		}
		if (Beat() == HitsGround)
		{
			if (BeatBegins()) { Play(0xB); }
			else if (AnimationOver()) { EnterBeat(Settles); }
		}
		if (Beat() == Settles && Shows(0xC)) { EnterBeat(Lies); }
		if (Beat() == Lies)
		{
			if (BeatBegins()) { Posture = IsUp; }
			if (LiesFor <= BeatSteps()) { EnterBeat(IsOver); }
		}
		if (Beat() == IsOver)
		{
			if (IsDead()) { SetState(StaysDead); }
			else { bOver = Shows(0xD); }
		}
		MoveBy(VelvetIsThrown);
		return bOver;
	}

	bool FClassicVelvetFoe::Rise()
	{
		enum : uint8 { Ducks, GoesAloft, LeapsAgain, IsAway, ComesBack, IsBack };
		constexpr float LeapsHigh = 20.0f, OutOfView = -500.0f;
		constexpr int32 AwayFor = 0x3C;
		Stance.bUnhurt = true;
		bool bOver = false;
		if (Beat() == Ducks && Shows(0x11)) { EnterBeat(GoesAloft); }
		if (Beat() == GoesAloft)
		{
			if (BeatBegins())
			{
				Restart(0x12);
				Spring(VelvetMoves);
			}
			if (0.0f <= Speed[1]) { EnterBeat(LeapsAgain); }
		}
		if (Beat() == LeapsAgain)
		{
			if (BeatBegins())
			{
				Restart(0x17);
				Lift(-LeapsHigh, LeapsHigh);
			}
			else if (Place[1] < OutOfView) { EnterBeat(IsAway); }
		}
		if (Beat() == IsAway)
		{
			if (BeatBegins()) { bHidden = true; }
			if (AwayFor <= BeatSteps() && (Where == EWhere::OnGround || ChainsOut == 0)) { EnterBeat(ComesBack); }
		}
		if (Beat() == ComesBack)
		{
			ShareAtFirst = ShareOfLife();
			const FPoint Hers = Her() != nullptr ? Her()->Place : Place;
			std::size_t Furthest = 0;
			float Most = 0.0f;
			for (std::size_t Which = 0; Which < Hooks.size(); ++Which)
			{
				const float Across = Hers[0] - Hooks[Which][0], Down = Hers[1] - Hooks[Which][1], Off = std::sqrt(Across * Across + Down * Down);
				if (Off <= Most) { continue; }
				Most = Off;
				Furthest = Which;
			}
			Hook = Furthest;
			if (Where != EWhere::OnGround) { Place = {World.Around(Hooks[Hook][0]), World.Floors.At(World.Within(Hooks[Hook][0])).value_or(0.0f)}; }
			else
			{
				const std::size_t Which = Pick({3, 1, 3});
				Hook = (Furthest + Hooks.size() - 1 + Which) % Hooks.size();
				Place = Hooks[Hook];
			}
			Rest();
			bHidden = false;
			EnterBeat(IsBack);
		}
		if (Beat() == IsBack)
		{
			Play(2);
			if (Where == EWhere::OnGround)
			{
				Where = EWhere::Hangs;
				ComesDownAt = Clock + ComesDownAfter;
			}
			else
			{
				Where = EWhere::OnGround;
				GoesUpAt = Clock + GoesUpAfter;
			}
			bOver = true;
		}
		Release(Aloft);
		MoveBy(VelvetMoves);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicVelvetFoe(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicVelvetFoe>(World, Flags);
	}
}

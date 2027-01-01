#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWaves.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <span>
#include <utility>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		/** What he strikes with, in the order it is written down. */
		enum EOrdyneBlow : uint8 { OfLeap, OfBlowBehind, OfFirst, OfSecond, OfThird, OfBlowBelow, OfSlowRay, OfFastRay, OfBall };
		constexpr float Radian = 0.017453292f, QuarterTurn = 1.5707964f;
		constexpr FCameraShakeWave Quake{0.0f, 8.0f, 8.0f, 0.9f, 0x3C}, Tread{0.0f, 4.0f, 4.0f, 0.7f, 8};

		/** Which way something is off, from straight up. */
		float WayOf(const FClassicActor::FPoint& Off)
		{
			constexpr float Least = 1.1920929e-07f;
			const float Far = std::sqrt(Off[0] * Off[0] + Off[1] * Off[1]);
			const float Share = Least <= Far ? 1.0f / Far : 0.0f;
			return Atan2f(Share * Off[0], -(Share * Off[1]));
		}

		/** Turned to where something flies, its head before. */
		float TiltOfFlight(const FClassicActor::FPoint& Speed, float Side) { return WayOf(Speed) + Side * -QuarterTurn; }
	}

	class FClassicOrdyne;

	/** What King Odin has about him: his aura, the ball he swings on a chain, the rays he sends. Each is one of these at a time. */
	class FClassicOrdynePart final : public FClassicFoe
	{
	public:
		enum EIs : uint8 { Away, OfAura, SlowRay, FastRay, OfMouth, LooseBall, LooksOfBall, EndOfChain, OfLight, StruckBall, LeftBall };

		FClassicOrdynePart(FClassicWorld& World, const FClassicFlags& Flags, EIs Is) : FClassicFoe(World, Flags, ItsKind)
		{
			Fade = 0.0f;
			Becomes(Is);
		}

		void Becomes(EIs Which);
		/** It goes on in a part of what it is. */
		void GoesOnWith(uint8 Number) { Enter(Number); }
		void IsOf(FClassicCharacter* Whose) { Owner = Whose; }
		/** Beside another, and looking the same way. */
		void PutBeside(const FClassicActor& Whom, const FPoint& Off)
		{
			Side = Whom.Side;
			Place = {Whom.Side * Off[0] + Whom.Place[0], Whom.Place[1] + Off[1]};
		}
		void FliesOff(float Ahead) { Push(Ahead); }
		void Shows(int32 Animation, float Time = 0.0f) { ChangeAnimation(Animation, Time); }
		int32 Key() const { return TrackKey(); }

	private:
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::OrdynePart, {100, 100, 10, 60, 13, 0}, {"ORDYNE.MBP", "ORDYNE.FTP"}};
		enum EPart : uint8 { Begun, IsOn, IsOver, HasMetOne = 4, LiesThere };
		enum EShows : int16
		{
			ShowsSlowRay = 0x17, ShowsFastRay = 0x18, ShowsMouth = 0x19, ShowsAura = 0x22, ShowsBall = 0x27, BallFastest = 0x28, BallFast = 0x29,
			BallSlow = 0x2A, BallHardly = 0x2B, ShowsLight = 0x2C, ShowsEnd = 0x2D, BallLies = 0x2E,
		};

		void Choose() override {}
		bool Carry(uint8 Number) override;
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter& Whom) override;

		/** It fades by so much; over only in the step after it has quite gone. */
		bool Fades(float By)
		{
			const bool bOver = Fade - By < 0.0f;
			FadeAway(By);
			return bOver;
		}
		/** Whose it is: his, or another of these (neither: null). */
		FClassicOrdyne* His() const;
		FClassicOrdynePart* OfPart() const;
		void BeAura();
		void BeRay(const FClassicSkill& Blow);
		void FlyLoose();
		/** The loose ball comes down; true as long as it goes on from there. */
		void ComesDown(float Before);
		void ComesToRest();
		void SpinsOn();
		void LiesWhereItShows();
		void BeLooksOfBall();
		void BeEndOfChain();
		void BeLight();
	};

	/** What sends his rays: with each there is a flash where it comes from. */
	class FClassicOrdyneRays final : public FClassicGenerator
	{
	public:
		FClassicOrdyneRays(FClassicWorld& World, const FClassicFlags& Flags, FClassicOrdyne& Of, const FClassicSending& Sending)
			: FClassicGenerator(World, Flags, Sending), His(Of) {}

	private:
		bool SendsLot() override;
		void HasSent(FClassicFoe& One) override;
		/** The fast ones go nearer to where she is, by chance, from every third on. */
		void TurnsToHer();

		FClassicOrdyne& His;
		/** The one of the lot it has turned for. */
		int32 TurnedFor = -1;
	};

	/** King Odin: he strikes from near, sends rays from afar, draws in what phozons there are, and swings a ball on a chain. */
	class FClassicOrdyne final : public FClassicFoe
	{
	public:
		FClassicOrdyne(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Ordynes[0])
		{
			constexpr uint8 LayerOverGround = 3;
			SetLayer(LayerOverGround);
			Press(FallsDown | SlowsDown | SlowsAloft);
		}

		/** What he has about him, from his first step on. */
		struct FHas
		{
			FClassicOrdynePart *Aura = nullptr, *Ball = nullptr, *LooksOfBall = nullptr, *EndOfChain = nullptr, *Light = nullptr;
			FClassicOrdyneRays* Rays = nullptr;
		};
		FHas Has;

		/** Where his rays come from, there is one just now. */
		void FlashesFor(const FClassicActor& Ray);
		/** Before and over him, in rounds. */
		FPoint PhozonsGoTo() const override;
		void TakePhozon(const FPoint&) override
		{
			constexpr int32 Mends = 30;
			Mend(Mends, false);
		}

	private:
		enum EPlan : uint8 { DrawsPhozonsIn, FightsNear, SendsRays, SwingsBall };
		enum EMove : uint8
		{
			Nothing = 0, Stands = 4, Rests, Turns, Walks, Slides, Jumps, Reels, FallsDead, DrawsIn, TakesBall, Strains, LeapsUp, StrikesBehind, StrikesAhead,
			StrikesBelow, LetsRaysGo, ThrowsBall,
		};
		enum EShows : int16
		{
			Standing, TurningRound, Walking, HaltsSecond, HaltsFirst, SlidingAhead, HaltsAhead, SlidingBack, HaltsBack, JumpBegins, JumpFalls, JumpLands,
			Reeling, Dying, Straining, Leaping, LeapStrikes, StrikingBehind, StrikingAhead, StrikingBelow, StrainsForRays, RaysBegin, RaysEnd,
			StandsWithBall = 0x1A, TurnsWithBall, Drawing, DrawingEnds, SwingBegins, SwingEnds, BallComesOut, BallGoesBack, ThrowsItAway = 0x24,
			GivesUpStrain, GivesUpRays, IsFrozen = 0x2F,
		};
		/** The plans with the ball in his hand are others. */
		enum EHeld : uint8 { WithoutBall, WithBall };
		static constexpr FPoint Mouth{218.5f, -231.0f};
		static constexpr uint8 AuraFades = 2;

		void Do() override;
		void Reflect() override { Stance.bHeavy = true; }
		void Choose() override
		{
			const bool bBall = bBallOut || (Has.Ball != nullptr && Has.Ball->State() != FClassicOrdynePart::Away);
			NextPlan(bBall ? WithBall : WithoutBall);
		}
		void Struck(FClassicCharacter* By) override
		{
			Hurt(By, NoState, Reels);
			if (IsDead()) { SetState(FallsDead); }
		}
		void ShowsFrozen() override { Play(IsFrozen); }
		bool Carry(uint8 Number) override;

		bool DrawPhozonsIn();
		bool FightNear();
		bool SendRays();
		bool SwingBall();
		/** What he strikes with, by where the middle of her is. */
		uint32 BlowAt(const FPoint& HerMiddle, float Off);
		/** The next part of a plan, with nothing pressed anew. */
		void GoesTo(uint8 Number)
		{
			Enter(Number);
			Release(~static_cast<uint32>(Lasting));
		}
		/** Phozons are left to be drawn in, or he has only begun to. */
		bool StillDraws() const;
		FPoint MiddleOfHer() const { return Her() != nullptr ? Her()->Middle() : FPoint{}; }
		/** The moves. */
		bool Rest(bool bSometimesLess);
		bool Walk();
		bool Slide();
		bool Jump();
		bool Reel();
		void FallDead();
		bool DrawIn();
		bool TakeBall();
		bool Strain();
		bool LeapUp();
		bool StrikeBehind();
		bool StrikeAhead();
		bool StrikeBelow();
		bool LetRaysGo();
		bool ThrowBall();

		/** He strains, before a blow or his rays. */
		void StrainsWith(int16 Animation);
		void SendsLot(uint32 Way);
		/** A blow is over with its animation, and his aura fades. */
		bool BlowIsOver();
		void TremblesOn();
		void TremblesNoMore();
		void AuraGoes()
		{
			if (Has.Aura != nullptr) { Has.Aura->GoesOnWith(AuraFades); }
		}
		void AuraComes()
		{
			if (Has.Aura != nullptr) { Has.Aura->Becomes(FClassicOrdynePart::OfAura); }
		}
		void LightsUp()
		{
			ShakeView(Quake);
			Has.Light->Becomes(FClassicOrdynePart::OfLight);
		}
		void SwingsEnd()
		{
			Has.EndOfChain->IsOf(this);
			Has.EndOfChain->Becomes(FClassicOrdynePart::EndOfChain);
		}
		/** The ball flies on its own from a place beside him; he has lost it. */
		void LetsBallGo(const FPoint& Off, FClassicOrdynePart::EIs As);
		void DropsBall(FClassicOrdynePart::EIs As);

		bool bBallOut = false;
		/** The view trembles until it is told to stop. */
		bool bTrembles = false;
		int32 RaysNow = 15;
	};

	FClassicOrdyne* FClassicOrdynePart::His() const
	{
		const FClassicFoe* const Whose = Owner != nullptr ? Owner->AsFoe() : nullptr;
		return Whose != nullptr && Whose->Kind() == ClassicFoeKinds::Ordyne ? static_cast<FClassicOrdyne*>(Owner) : nullptr;
	}

	FClassicOrdynePart* FClassicOrdynePart::OfPart() const
	{
		const FClassicFoe* const Whose = Owner != nullptr ? Owner->AsFoe() : nullptr;
		return Whose != nullptr && Whose->Kind() == ClassicFoeKinds::OrdynePart ? static_cast<FClassicOrdynePart*>(Owner) : nullptr;
	}

	void FClassicOrdynePart::Becomes(EIs Which)
	{
		constexpr uint8 UsualLayer = 5, OverGround = 4, OverAll = 6, Behind = 2, OfHisMouth = 3;
		SetState(Which);
		GoOverTo(EClassicTeam::Foe);
		const bool bFliesOn = Which == StruckBall || Which == LeftBall;
		if (const FClassicOrdynePart* const Of = OfPart()) { Place = Of->Place; }
		else if (const FClassicOrdyne* const Whose = His(); Whose != nullptr && !bFliesOn) { PutBeside(*Whose, {}); }
		Rest();
		SetLayer(UsualLayer);
		bHidden = false;
		bNoShadow = true;
		switch (Which)
		{
			case OfAura:
				SetLayer(Behind);
				Restart(ShowsAura);
				break;
			case SlowRay:
			case FastRay:
				Restart(Which == SlowRay ? ShowsSlowRay : ShowsFastRay);
				Fade = 1.0f;
				break;
			case OfMouth:
				SetLayer(OfHisMouth);
				Restart(ShowsMouth);
				Fade = 1.0f;
				break;
			case LooseBall:
				Restart(ShowsBall);
				SetLayer(OverGround);
				Fade = 1.0f;
				bNoShadow = false;
				break;
			case LooksOfBall:
				Restart(BallFast);
				SetLayer(OverGround);
				Fade = 1.0f;
				Tilt = 0.0f;
				break;
			case EndOfChain:
				Restart(ShowsEnd);
				SetLayer(OverAll);
				Fade = 1.0f;
				break;
			case OfLight:
				Restart(ShowsLight);
				SetLayer(OverGround);
				break;
			case StruckBall:
			case LeftBall:
			{
				constexpr int32 Speeds = 3;
				Fade = 1.0f;
				SetLayer(OverGround);
				bNoShadow = false;
				Push(-1.0f - static_cast<float>(Draw() % Speeds));
				break;
			}
			default:
				bHidden = true;
				Stance.bUntouched = Stance.bHarmless = true;
				break;
		}
	}

	bool FClassicOrdynePart::Carry(uint8 Number)
	{
		switch (Number)
		{
			case OfAura: BeAura(); break;
			case SlowRay: BeRay(OrdyneBlows[OfSlowRay]); break;
			case FastRay: BeRay(OrdyneBlows[OfFastRay]); break;
			case OfMouth:
				if (AnimationOver()) { LeaveAtOnce(0, 0); }
				break;
			case LooseBall:
			case StruckBall:
			case LeftBall: FlyLoose(); break;
			case LooksOfBall: BeLooksOfBall(); break;
			case EndOfChain: BeEndOfChain(); break;
			case OfLight: BeLight(); break;
			default:
				bHidden = true;
				Stance.bUntouched = Stance.bHarmless = true;
				break;
		}
		return false;
	}

	void FClassicOrdynePart::BeAura()
	{
		constexpr float Each = 0.016666668f;
		if (const FClassicOrdyne* const Whose = His()) { PutBeside(*Whose, {}); }
		if (Part() == IsOver)
		{
			if (Fades(Each)) { Becomes(Away); }
			return;
		}
		if (Part() == Begun) { Enter(IsOn); }
		if (Part() == IsOn) { Fade = std::min(1.0f, Fade + Each); }
	}

	void FClassicOrdynePart::BeRay(const FClassicSkill& Blow)
	{
		constexpr uint16 Lasts = 0xB3;
		constexpr float Each = 0.05f;
		bNear = Stance.bHeavy = true;
		if (Part() == Begun)
		{
			Enter(IsOn);
			Tilt = TiltOfFlight(Speed, Side);
		}
		if (Part() == IsOn && (Lasts < Steps() || Landed())) { Enter(IsOver); }
		if (Part() == IsOver)
		{
			Stance.bUntouched = bGroundless = true;
			if (Fades(Each)) { LeaveAtOnce(0, 0); }
		}
		StrikeWith(Blow);
	}

	void FClassicOrdynePart::SpinsOn()
	{
		constexpr float TurnsBy = 3.0f;
		const FClassicOrdyne* const Whose = His();
		if (Whose == nullptr || !Whose->Has.LooksOfBall->IsAtStartOfKey()) { return; }
		FClassicOrdynePart& Looks = *Whose->Has.LooksOfBall;
		Looks.Tilt = Speed[0] * TurnsBy * Radian + Looks.Tilt;
		Whose->Has.EndOfChain->Tilt = Looks.Tilt;
	}

	void FClassicOrdynePart::ComesDown(float Before)
	{
		constexpr float OverGround = 90.0f, UpAgain = -15.0f, MostAcross = 8.0f, Ahead = 4.5f, Hardly = 1.0f, Half = 0.5f;
		constexpr float FastFrom = 3.0f, FastestFrom = 6.0f;
		constexpr int32 SoundOfIt = 0x221;
		FClassicOrdyne* const Whose = His();
		Speed[1] = 0.0f;
		Place[1] = Ground - OverGround;
		Sounds(SoundOfIt);
		if (State() == LeftBall)
		{
			const float Fast = std::fabs(Before);
			Slow(Half);
			Lift(Fast * -Half);
			if (Whose == nullptr || Fast <= Hardly) { return ComesToRest(); }
		}
		else
		{
			Lift(UpAgain);
			if (MostAcross < std::fabs(Speed[0])) { SetAcross(MostAcross); }
			const float Was = Side;
			if (Her() != nullptr) { Face(SideOf(HerX())); }
			if (Was * Side < 0.0f) { Tilt = -Tilt; }
			Push(Ahead, MostAcross);
			if (Whose == nullptr) { return; }
		}
		ShakeView(Tread);
		Whose->Has.Light->Becomes(OfLight);
		FClassicOrdynePart& Looks = *Whose->Has.LooksOfBall;
		if (State() == LeftBall) { return Looks.Shows(std::fabs(Speed[1]) <= FastFrom ? BallHardly : BallSlow); }
		// It goes on where it was, though the faster ones have shorter keys.
		const float KeyNow = static_cast<float>(TrackKey() + 1), Fast = std::fabs(Speed[0]);
		if (Fast < FastFrom) { Looks.Shows(BallSlow, KeyNow * 5.0f); }
		else if (Fast < FastestFrom) { Looks.Shows(BallFast, KeyNow * 4.0f); }
		else { Looks.Shows(BallFastest, KeyNow * 3.0f); }
	}

	void FClassicOrdynePart::ComesToRest()
	{
		constexpr int32 GoesEvery = 3;
		constexpr float Goes = -10.0f;
		FClassicOrdyne* const Whose = His();
		if (Whose == nullptr) { return; }
		Tilt = 0.0f;
		const FClassicOrdyne::FHas& All = Whose->Has;
		All.LooksOfBall->Shows(BallLies);
		if (All.LooksOfBall->Key() != 0) { return; }
		if (All.LooksOfBall->LeftOfKey() % GoesEvery == 0) { Place[0] = Side * Goes + Place[0]; }
		Enter(LiesThere);
		All.LooksOfBall->IsOf(Whose);
		All.LooksOfBall->Enter(LiesThere);
		All.EndOfChain->IsOf(Whose);
		All.EndOfChain->Enter(IsOver);
		All.Light->IsOf(Whose);
		All.Light->Enter(LiesThere);
	}

	void FClassicOrdynePart::LiesWhereItShows()
	{
		const FClassicOrdyne* const Whose = His();
		if (Whose == nullptr) { return; }
		const FClassicOrdynePart& Looks = *Whose->Has.LooksOfBall;
		Face(Looks.Side);
		Tilt = 0.0f;
		if (const std::optional<FPoint> At = Looks.MarkedPoint()) { Place = *At; }
	}

	void FClassicOrdynePart::FlyLoose()
	{
		constexpr float OverGround = -90.0f, UpAndAway = -600.0f, Falls = 0.3f, MostFall = 15.0f;
		constexpr int32 Second = 60;
		const FClassicOrdyne* const Whose = His();
		bNear = Stance.bHeavy = true;
		if (Part() == Begun)
		{
			Enter(IsOn);
			if (Whose != nullptr)
			{
				Whose->Has.LooksOfBall->Shows(State() == LeftBall ? BallHardly : BallSlow);
				if (State() == LeftBall) { Whose->Has.EndOfChain->Enter(HasMetOne); }
			}
		}
		if (Part() == IsOn)
		{
			const int32 Lasts = State() == LooseBall ? 10 * Second : State() == StruckBall ? 3 * Second : 0;
			if (!Begins())
			{
				if (Lasts == 0 || Steps() < Lasts || 0.0f < Speed[1])
				{
					const float Before = Speed[1];
					if (Fall(Falls, MostFall) || OverGround < Place[1] + Speed[1] - Ground) { ComesDown(Before); }
				}
				else if (Place[1] - Ground <= UpAndAway)
				{
					Enter(IsOver);
					if (Whose != nullptr)
					{
						for (FClassicOrdynePart* const Each : {Whose->Has.LooksOfBall, Whose->Has.EndOfChain, Whose->Has.Light}) { Each->Enter(IsOver); }
					}
				}
			}
			SpinsOn();
		}
		if (Part() == IsOver) { Becomes(Away); }
		if (Part() == LiesThere) { LiesWhereItShows(); }
	}

	void FClassicOrdynePart::BeLooksOfBall()
	{
		Stance.bHeavy = bGroundless = true;
		if (Part() == Begun) { Enter(IsOn); }
		if (Part() == IsOn)
		{
			const FClassicOrdynePart* const Of = OfPart();
			if (Of != nullptr && Of->Part() < IsOver) { Place = Of->Place; }
			else { Enter(IsOver); }
		}
		if (Part() == IsOver) { Becomes(Away); }
		if (Part() == LiesThere)
		{
			Tilt = 0.0f;
			Shows(BallLies);
		}
	}

	void FClassicOrdynePart::BeEndOfChain()
	{
		Stance.bHeavy = bGroundless = true;
		if (Part() == Begun) { Enter(IsOn); }
		bool bStrikes = true;
		if (Part() == IsOn || Part() == HasMetOne)
		{
			if (const FClassicOrdyne* const Whose = His())
			{
				const std::optional<FPoint> At = Whose->MarkedPoint();
				Place = At.value_or(Whose->Place);
				bStrikes = At.has_value();
				if (!bStrikes) { Stance.bUntouched = true; }
			}
			else if (const FClassicOrdynePart* const Of = OfPart()) { Place = Of->Place; }
			else { Enter(IsOver); }
			if (Part() == HasMetOne) { Stance.bUntouched = true; }
		}
		if (Part() == IsOver) { Becomes(Away); }
		if (bStrikes) { StrikeWith(OrdyneBlows[OfBall]); }
	}

	void FClassicOrdynePart::BeLight()
	{
		constexpr float Slowly = 0.008333334f, Slowest = 0.0055555557f, Each = 0.016666668f;
		Stance.bHeavy = bGroundless = true;
		if (Part() == Begun)
		{
			Fade = 1.0f;
			Enter(IsOn);
		}
		if (Part() == IsOn)
		{
			if (const FClassicOrdynePart* const Of = OfPart()) { Place = Of->Place; }
			if (Fades(Slowly)) { Enter(IsOver); }
		}
		if (Part() == LiesThere)
		{
			LiesWhereItShows();
			FadeAway(Slowest);
		}
		else if (Part() == IsOver) { FadeAway(Each); }
	}

	void FClassicOrdynePart::Struck(FClassicCharacter* By)
	{
		if (State() == SlowRay || State() == FastRay) { return LeaveAtOnce(0, 0); }
		if (By == nullptr) { return; }
		if (State() == LooseBall) { return Push(-SideOf(By->Place[0])); }
		if (State() != EndOfChain || By->WhoseSide() != EClassicTeam::Player) { return; }
		if (His() != nullptr) { return Enter(HasMetOne); }
		FClassicOrdynePart* const Ball = OfPart();
		const FClassicSkill* const With = BlowTaken();
		if (Ball == nullptr || With == nullptr) { return; }
		constexpr int16 Strong = 20;
		constexpr float Weakly = 0.3f, HalfUp = 0.5f;
		if (With->Rate < Strong)
		{
			Ball->Speed[0] = Ball->SideOf(By->LastPlace[0]) * With->Throw[0] * Weakly + Ball->Speed[0];
			return;
		}
		Ball->Becomes(StruckBall);
		GoOverTo(By->WhoseSide());
		Ball->Face(SideOfStriker(*Ball));
		Ball->Rest();
		Ball->Speed[0] = Ball->SideOf(By->LastPlace[0]) * With->Throw[0] + Ball->Speed[0];
		Ball->Speed[1] = With->Throw[1] * HalfUp + Ball->Speed[1];
	}

	void FClassicOrdynePart::HasMet(FClassicCharacter& Whom)
	{
		if (State() == SlowRay || State() == FastRay) { return LeaveAtOnce(0, 0); }
		if (State() == EndOfChain && His() != nullptr && Whom.AsPlayer() != nullptr) { Enter(HasMetOne); }
	}

	bool FClassicOrdyneRays::SendsLot()
	{
		constexpr int32 SoundOfRays = 0x21F;
		TurnsToHer();
		His.Sounds(SoundOfRays);
		return FClassicGenerator::SendsLot();
	}

	void FClassicOrdyneRays::TurnsToHer()
	{
		constexpr int32 Every = 3, Least = 5, Range = 10;
		constexpr float InDegrees = 57.29578f;
		if (Sending.Variants[0] != FClassicOrdynePart::FastRay || SentOfLot() % Every != 0 || TurnedFor == SentOfLot()) { return; }
		const FPoint To = World.Played != nullptr ? World.Played->Middle() : FPoint{};
		const float HerWay = std::fabs(WayOf({To[0] - Place[0], To[1] - Place[1]})) * InDegrees;
		const float By = static_cast<float>(static_cast<int32>(World.Random.Next()) % Range + Least);
		float& Way = Sending.Shapes[0].Numbers[1];
		Way = Way < HerWay ? Way + By : Way - By;
		TurnedFor = SentOfLot();
	}

	void FClassicOrdyneRays::HasSent(FClassicFoe& One)
	{
		His.FlashesFor(One);
		TurnedFor = -1;
	}

	void FClassicOrdyne::FlashesFor(const FClassicActor& Ray)
	{
		auto Made = std::make_unique<FClassicOrdynePart>(World, Flags, FClassicOrdynePart::Away);
		Made->IsOf(this);
		Made->Becomes(FClassicOrdynePart::OfMouth);
		Made->PutBeside(*this, Mouth);
		Made->Tilt = TiltOfFlight(Ray.Speed, Ray.Side);
		World.AddTo(*this, std::move(Made));
	}

	FClassicFoe::FPoint FClassicOrdyne::PhozonsGoTo() const
	{
		constexpr float WholeTurn = 360.0f, FirstIn = 62.0f, SecondIn = 43.0f, Swings = 60.0f, Ahead = 193.0f, Up = -378.0f;
		const float Gone = static_cast<float>(BeatSteps()) * WholeTurn;
		return {Side * (Sinf(Gone / FirstIn * Radian) * Swings + Ahead) + Place[0], Cosf(Gone / SecondIn * Radian) * Swings + Up + Place[1]};
	}

	void FClassicOrdyne::Do()
	{
		if (Has.Aura == nullptr)
		{
			const auto Make = [this](FClassicActor& Under, FClassicCharacter* Whose)
			{
				auto Made = std::make_unique<FClassicOrdynePart>(World, Flags, FClassicOrdynePart::Away);
				Made->IsOf(Whose);
				return static_cast<FClassicOrdynePart*>(&World.AddTo(Under, std::move(Made)));
			};
			constexpr int32 MostRays = 30;
			Has.Aura = Make(*this, this);
			Has.Ball = Make(*this, this);
			Has.LooksOfBall = Make(*Has.Ball, Has.Ball);
			Has.EndOfChain = Make(*this, nullptr);
			Has.Light = Make(*Has.EndOfChain, Has.EndOfChain);
			FClassicSending Sending;
			Sending.Kind = ClassicFoeKinds::OrdynePart;
			Sending.All = -1;
			Sending.Lot = Sending.AtOnce = MostRays;
			Sending.bOnlyWhenTold = true;
			Has.Rays = static_cast<FClassicOrdyneRays*>(&World.AddTo(*this, std::make_unique<FClassicOrdyneRays>(World, Flags, *this, Sending)));
		}
		FClassicFoe::Do();
	}

	bool FClassicOrdyne::Carry(uint8 Number)
	{
		switch (Number)
		{
			case DrawsPhozonsIn: return DrawPhozonsIn();
			case FightsNear: return FightNear();
			case SendsRays: return SendRays();
			case SwingsBall: return SwingBall();
			case Stands: return Rest(false);
			case Rests: return Rest(true);
			case Turns:
			{
				const bool bOver = TurnsAbout(bBallOut ? TurnsWithBall : TurningRound);
				MoveBy(OrdyneMoves);
				return bOver;
			}
			case Walks: return Walk();
			case Slides: return Slide();
			case Jumps: return Jump();
			case Reels: return Reel();
			case FallsDead: FallDead(); return false;
			case DrawsIn: return DrawIn();
			case TakesBall: return TakeBall();
			case Strains: return Strain();
			case LeapsUp: return LeapUp();
			case StrikesBehind: return StrikeBehind();
			case StrikesAhead: return StrikeAhead();
			case StrikesBelow: return StrikeBelow();
			case LetsRaysGo: return LetRaysGo();
			case ThrowsBall: return ThrowBall();
			default: return false;
		}
	}

	bool FClassicOrdyne::StillDraws() const
	{
		constexpr uint16 Least = 0x5A, Most = 300;
		return Steps() < Most && (0 < World.CountMotes() || Steps() < Least);
	}

	bool FClassicOrdyne::DrawPhozonsIn()
	{
		enum : uint8 { TurnsFirst, TakesItOut, Draws, PutsItAway, RestsThen };
		static constexpr uint8 Moves[]{Turns, TakesBall, DrawsIn, TakesBall, Rests};
		TurnsToHer(TurnsFirst);
		if (Part() == TakesItOut && Begins() && bBallOut) { Enter(Draws); }
		if (Part() == Draws && StillDraws()) { Press(Strikes); }
		if (Part() == PutsItAway && Begins() && !bBallOut) { Enter(RestsThen); }
		return Row(Moves);
	}

	bool FClassicOrdyne::SwingBall()
	{
		enum : uint8 { TurnsFirst, TakesItOut, TurnsAgain, Draws, TurnsToSwing, Swings, TurnsLast, PutsItAway, RestsThen };
		static constexpr uint8 Moves[]{Turns, TakesBall, Turns, DrawsIn, Turns, ThrowsBall, Turns, TakesBall, Rests};
		constexpr float InReach = 1000.0f;
		constexpr int32 ThrowsOnceIn = 4;
		TurnsToHer(TurnsFirst);
		if (Part() == TakesItOut && Begins() && bBallOut) { Enter(TurnsAgain); }
		TurnsToHer(TurnsAgain);
		if (Part() == Draws && StillDraws()) { Press(Strikes); }
		TurnsToHer(TurnsToSwing);
		if (Part() == Swings && Begins() && (Draw() % ThrowsOnceIn == 0 || !IsWithin(InReach, 0.0f))) { Hold(WayAhead()); }
		TurnsToHer(TurnsLast);
		if (Part() == PutsItAway && Begins() && !bBallOut) { Enter(RestsThen); }
		return Row(Moves);
	}

	uint32 FClassicOrdyne::BlowAt(const FPoint& HerMiddle, float Off)
	{
		constexpr float LevelWithin = 150.0f;
		/** By how far off she is: how likely each of up, back, ahead and down is. */
		struct FOdds { float Within; std::array<int32, 4> UpTo; };
		static constexpr FOdds Level[]{{100.0f, {0, 6, 9, 0xD}}, {200.0f, {1, 6, 9, 0xD}}, {300.0f, {2, 6, 9, 0x11}}, {400.0f, {3, 5, 8, 0x10}},
			{500.0f, {7, 8, 0xB, 0xE}}, {600.0f, {6, 7, 0xB, 0xD}}, {700.0f, {4, 4, 0xC, 0xD}}, {Boundless, {2, 2, 10, 10}}};
		static constexpr FOdds Else[]{{150.0f, {0, 5, 7, 9}}, {300.0f, {1, 3, 6, 0xB}}, {450.0f, {5, 7, 0xB, 0xC}}, {Boundless, {2, 3, 8, 8}}};
		const std::span<const FOdds> Rows = std::fabs(Place[1] - HerMiddle[1]) < LevelWithin ? std::span<const FOdds>(Level) : Else;
		const auto& [First, Second, Third, Fourth] = std::ranges::find_if(Rows.first(Rows.size() - 1), [Off](const FOdds& Each) { return Off < Each.Within; })->UpTo;
		const uint32 InTurn[]{GoesUp, WayBack(), WayAhead(), GoesDown};
		return InTurn[Pick({First, Second - First, Third - Second, Fourth - Third})];
	}

	bool FClassicOrdyne::FightNear()
	{
		enum : uint8 { Decides, JumpsFirst, TurnsFirst, ChoosesHow, SlidesThere, WalksThere, TurnsAgain, StrainsFirst, StrikesHer, TurnsLast, RestsLast };
		constexpr int32 Lots = 16, Even = 8, SlidesFor = 0xB3, WalksFor = 299, OnceIn = 3;
		constexpr float FarOff = 1000.0f, Far = 700.0f, NotNear = 400.0f, RightByHer = 50.0f, OfLife = 60.0f;
		const float Off = OffHer();
		const FPoint HerMiddle = MiddleOfHer();
		if (Part() == Decides)
		{
			const int32 Lot = Draw() % Lots;
			GoesTo(FarOff <= Off || (Far <= Off ? Lot < Even : NotNear <= Off && Lot < 3) ? JumpsFirst : TurnsFirst);
		}
		if (Part() == JumpsFirst)
		{
			if (Begins())
			{
				const int32 Lot = Draw() % Lots;
				Hold(Lot < 7 ? GoesLeft : Lot < 14 ? GoesRight : 0);
			}
			if (Carry(Jumps))
			{
				Hold(0);
				GoesTo(TurnsFirst);
			}
		}
		TurnsToHer(TurnsFirst);
		if (Part() == TurnsFirst && Carry(Turns)) { GoesTo(ChoosesHow); }
		if (Part() == ChoosesHow) { GoesTo(Draw() % Lots < Even ? SlidesThere : WalksThere); }
		if (Part() == SlidesThere)
		{
			if (Begins())
			{
				const int32 How = Draw(), Which = Draw();
				Goal[0] = HerMiddle[0] + static_cast<float>((Which & 1) * 2 - 1) * (static_cast<float>(How % 300) + 200.0f);
				Hold(WayTo(Goal[0]));
			}
			if (SideOf(Goal[0]) * (Presses(GoesLeft) ? -1.0f : 1.0f) < 0.0f || SlidesFor < Steps()) { Hold(0); }
			if (Carry(Slides))
			{
				Hold(0);
				GoesTo(TurnsAgain);
			}
		}
		if (Part() == WalksThere)
		{
			if (Begins())
			{
				Hold(WayAhead());
				Goal[0] = static_cast<float>(Draw() % 300) + 100.0f;
			}
			if (Off < Goal[0] || WalksFor < Steps()) { Hold(0); }
			if (Carry(Walks)) { GoesTo(TurnsAgain); }
		}
		TurnsToHer(TurnsAgain);
		if (Part() == TurnsAgain && Carry(Turns)) { GoesTo(StrainsFirst); }
		if (Part() == StrainsFirst)
		{
			if (Steps() < TruncateToInt32(ShareOfLife() * OfLife) + 30)
			{
				Press(Strikes);
				Carry(Strains);
			}
			else { GoesTo(StrikesHer); }
		}
		if (Part() == StrikesHer)
		{
			if (Begins())
			{
				EnterBeat(1);
				if (Off < RightByHer || 0.0f < SideOf(HerMiddle[0]) * Side) { Hold(BlowAt(HerMiddle, Off)); }
			}
			if (Carry(Strains))
			{
				const bool bTurns = Draw() % OnceIn == 0 && !Holds();
				Hold(0);
				GoesTo(bTurns ? TurnsLast : RestsLast);
			}
		}
		TurnsToHer(TurnsLast);
		if (Part() == TurnsLast) { return Carry(Turns); }
		return Part() == RestsLast && ((Begins() && Draw() % OnceIn == 0) || Carry(Rests));
	}

	bool FClassicOrdyne::SendRays()
	{
		enum : uint8 { TurnsFirst, WalksThere, TurnsAgain, StrainsFirst, SendsThem, TurnsLast, RestsLast };
		constexpr int32 WalksFor = 299, StrainsFor = 0x5A, OnceIn = 3;
		constexpr float Level = 150.0f, NotNear = 300.0f;
		const float Off = OffHer();
		const FPoint HerMiddle = MiddleOfHer();
		TurnsToHer(TurnsFirst);
		if (Part() == TurnsFirst && Carry(Turns)) { GoesTo(WalksThere); }
		if (Part() == WalksThere)
		{
			if (Begins())
			{
				Hold(WayAhead());
				Goal[0] = static_cast<float>(Draw() % 400) + 400.0f;
			}
			if (Off < Goal[0] || WalksFor < Steps()) { Hold(0); }
			if (Carry(Walks)) { GoesTo(TurnsAgain); }
		}
		TurnsToHer(TurnsAgain);
		if (Part() == TurnsAgain && Carry(Turns)) { GoesTo(StrainsFirst); }
		if (Part() == StrainsFirst)
		{
			if (Steps() < StrainsFor)
			{
				Press(Strikes);
				Carry(LetsRaysGo);
			}
			else { GoesTo(SendsThem); }
		}
		if (Part() == SendsThem)
		{
			if (Begins())
			{
				EnterBeat(1);
				RaysNow = 0;
				if (0.0f < SideOf(HerMiddle[0]) * Side)
				{
					const bool bLevel = std::fabs(Place[1] - HerMiddle[1]) < Level;
					const std::size_t Which = NotNear <= Off ? Pick({4, 2, 6, 3}) : bLevel ? Pick({3, 2, 2, 3}) : Pick({1, 2, 5, 3});
					const float Lost = 1.0f - ShareOfLife();
					const uint32 InTurn[]{GoesUp, WayAhead(), GoesDown, WayBack()};
					Hold(InTurn[Which]);
					RaysNow = TruncateToInt32(Which == 1 ? Lost * 3.0f * 4.0f + 5.0f : Which == 3 ? Lost * 4.0f * 5.0f + 5.0f : Lost * 6.0f + Lost * 6.0f + 6.0f);
				}
			}
			if (Carry(LetsRaysGo))
			{
				const bool bTurns = Draw() % OnceIn == 0 && !Holds();
				Hold(0);
				GoesTo(bTurns ? TurnsLast : RestsLast);
			}
		}
		TurnsToHer(TurnsLast);
		if (Part() == TurnsLast) { return Carry(Turns); }
		return Part() == RestsLast && ((Begins() && Draw() % OnceIn == 0) || Carry(Rests));
	}

	bool FClassicOrdyne::Rest(bool bSometimesLess)
	{
		constexpr float OfLife = 7.0f;
		bool bOver = false;
		if (BeatBegins()) { Play(bBallOut ? StandsWithBall : Standing); }
		else { bOver = AnimationOver(); }
		if (bSometimesLess && IsAtStartOfKey()) { bOver = Draw() % TruncateToInt32(ShareOfLife() * OfLife + 1.0f) == 0 || bOver; }
		MoveBy(OrdyneMoves);
		return bOver;
	}

	bool FClassicOrdyne::Walk()
	{
		enum : uint8 { Goes, Halts, TurnsBack };
		constexpr int32 FirstStep = 5, SecondStep = 0x0B, FirstHalt = 4, SecondHalt = 10;
		bGrips = true;
		bool bOver = false;
		if (Beat() == Goes)
		{
			if (BeatBegins())
			{
				if (!Presses(AnyWay)) { return true; }
				Restart(Walking);
			}
			if (KeyBegins(FirstStep) || KeyBegins(SecondStep)) { ShakeView(Tread); }
			const bool bHalts = !Presses(AnyWay) || PressesBack();
			if (bHalts && (KeyBegins(FirstHalt) || KeyBegins(SecondHalt)))
			{
				Play(KeyBegins(FirstHalt) ? HaltsFirst : HaltsSecond);
				EnterBeat(Halts);
				ShakeView(Tread);
			}
			else { Stride(OrdyneSteps); }
		}
		if (Beat() == Halts && AnimationOver())
		{
			if (PressesBack()) { EnterBeat(TurnsBack); }
			else { bOver = true; }
		}
		if (Beat() == TurnsBack)
		{
			if (BeatBegins()) { TurnsTo(-Side, TurningRound); }
			bOver = AnimationOver();
		}
		MoveBy(OrdyneMoves);
		return bOver;
	}

	bool FClassicOrdyne::Slide()
	{
		enum : uint8 { Begun, Ahead, Back, Halts };
		constexpr int32 GoesFrom = 3;
		if (Beat() == Begun)
		{
			if (!Presses(AnyWay)) { return true; }
			EnterBeat((Presses() & AnyWay) == WayAhead() ? Ahead : Back);
		}
		const auto Along = [this](uint8 In, uint32 Way, int16 Going, int16 Halting)
		{
			if (Beat() != In) { return; }
			if (BeatBegins()) { Restart(Going); }
			if ((Presses() & AnyWay) != Way)
			{
				Restart(Halting);
				EnterBeat(Halts);
			}
			else if (GoesFrom < TrackKey()) { GoBy(OrdyneMoves); }
		};
		Along(Ahead, WayAhead(), SlidingAhead, HaltsAhead);
		Along(Back, WayBack(), SlidingBack, HaltsBack);
		const bool bOver = Beat() == Halts && AnimationOver();
		MoveBy(OrdyneMoves);
		return bOver;
	}

	bool FClassicOrdyne::Jump()
	{
		enum : uint8 { Crouches, IsAloft, Falls, Lands };
		static constexpr int16 InTurn[]{JumpBegins, JumpBegins, JumpFalls, JumpLands};
		constexpr int32 JumpsAt = 4, StaysFor = 0x3D, LandsAt = 1, Beside = 300, About = 601;
		constexpr std::size_t OfLanding = 1;
		const bool bOver = Blown(InTurn);
		if (Beat() == Crouches && KeyBegins(JumpsAt))
		{
			ShakeView(Quake);
			Lift(OrdyneJumps.Lifts, OrdyneJumps.MostLift);
			EnterBeat(IsAloft);
		}
		if (Beat() == IsAloft && BeatSteps() < StaysFor) { Press(Aloft); }
		if (Beat() == Falls && BeatBegins())
		{
			const uint32 Pressed = Presses() & (AnyWay | GoesDown);
			float Off = 0.0f;
			if (Pressed != GoesDown)
			{
				Off = Pressed == GoesRight ? static_cast<float>(Beside) : Pressed == GoesLeft ? -static_cast<float>(Beside) : 0.0f;
				Off += static_cast<float>(Draw() % About - Beside);
			}
			if (Her() != nullptr)
			{
				Place[0] = Off + Her()->Place[0];
				Face(SideOf(HerX()));
			}
		}
		if (Beat() == Lands && KeyBegins(LandsAt, OfLanding)) { ShakeView(Quake); }
		MoveBy(OrdyneJumps);
		return bOver;
	}

	bool FClassicOrdyne::Reel()
	{
		constexpr float Throws = 0.3f;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				DropsBall(FClassicOrdynePart::StruckBall);
				FaceStriker();
				ThrowByBlow(Throws, Throws, true, true, {Throws, Throws});
				Restart(Reeling);
			}
			else { bOver = AnimationOver(); }
		}
		MoveBy(OrdyneMoves);
		return bOver;
	}

	void FClassicOrdyne::FallDead()
	{
		constexpr float Throws = 0.3f;
		Stance.bUntouched = true;
		if (Beat() == 0 && BeatBegins())
		{
			DropsBall(FClassicOrdynePart::LeftBall);
			FaceStriker();
			ThrowByBlow(Throws, Throws, false, true, {Throws, Throws});
			Restart(Dying);
			SetState(StaysDead);
		}
		MoveBy(OrdyneMoves);
	}

	void FClassicOrdyne::TremblesOn()
	{
		// Without an end it is never seen: only what lasts for so many steps is.
		ShakeView({0.0f, 1.5f, 2.0f, 1.0f, -1});
		bTrembles = true;
	}

	void FClassicOrdyne::TremblesNoMore()
	{
		if (std::exchange(bTrembles, false)) { SteadyView(); }
	}

	bool FClassicOrdyne::DrawIn()
	{
		enum : uint8 { Opens, Draws, Shuts };
		constexpr int32 OpenAt = 5;
		constexpr std::size_t OfHand = 2;
		bool bOver = false;
		bDrawsPhozons = false;
		if (Beat() == Opens)
		{
			if (BeatBegins()) { Restart(Drawing); }
			else if (OpenAt < TrackKey(OfHand))
			{
				EnterBeat(Draws);
				TremblesOn();
			}
		}
		if (Beat() == Draws)
		{
			bDrawsPhozons = true;
			if (!Presses(Strikes)) { EnterBeat(Shuts); }
		}
		if (Beat() == Shuts)
		{
			if (BeatBegins())
			{
				Restart(DrawingEnds);
				TremblesNoMore();
			}
			else { bOver = AnimationOver(); }
		}
		MoveBy(OrdyneMoves);
		StandsSteady(!bOver);
		if (!bOver) { bGuards = true; }
		return bOver;
	}

	bool FClassicOrdyne::TakeBall()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Restart(bBallOut ? BallGoesBack : BallComesOut); }
			bOver = AnimationOver();
			if (bBallOut)
			{
				if (KeyBegins(2, 2))
				{
					ShakeView(Quake);
					AuraGoes();
				}
			}
			else if (KeyBegins(4, 4))
			{
				ShakeView(Quake);
				AuraComes();
			}
			if (bOver) { bBallOut = !bBallOut; }
		}
		MoveBy(OrdyneMoves);
		return bOver;
	}

	void FClassicOrdyne::StrainsWith(int16 Which)
	{
		constexpr std::size_t OfBody = 1;
		if (Beat() != 0) { return; }
		if (BeatBegins())
		{
			Restart(Which);
			AuraComes();
			return;
		}
		if (Animation() == Straining && KeyBegins(3, OfBody)) { TremblesOn(); }
		if (Animation() == StrainsForRays && KeyBegins(2, OfBody)) { TremblesOn(); }
		if (AnimationOver() && !Presses(Strikes))
		{
			EnterBeat(1);
			TremblesNoMore();
		}
	}

	/** The beats of a strain that is over: each blow has its own to go on in. */
	namespace OrdyneBeats { enum : uint8 { Begun, Decides, OfLeap = 10, OfBehind = 20, OfAhead = 30, OfBelow = 40, GivesUp = 50 }; }

	bool FClassicOrdyne::Strain()
	{
		using namespace OrdyneBeats;
		StrainsWith(Straining);
		if (Beat() == Begun) { return false; }
		if (Beat() == Decides)
		{
			EnterBeat(Presses(WayAhead()) ? OfAhead : Presses(WayBack()) ? OfBehind : Presses(GoesDown) ? OfBelow : Presses(GoesUp) ? OrdyneBeats::OfLeap : GivesUp);
		}
		if (Beat() < OfBehind) { return Carry(LeapsUp); }
		if (Beat() < OfAhead) { return Carry(StrikesBehind); }
		if (Beat() < OfBelow) { return Carry(StrikesAhead); }
		if (Beat() < GivesUp) { return Carry(StrikesBelow); }
		bool bOver = false;
		if (BeatBegins())
		{
			Restart(GivesUpStrain);
			TremblesNoMore();
		}
		else { bOver = BlowIsOver(); }
		MoveBy(OrdyneMoves);
		return bOver;
	}

	bool FClassicOrdyne::BlowIsOver()
	{
		if (!AnimationOver()) { return false; }
		AuraGoes();
		return true;
	}

	bool FClassicOrdyne::LeapUp()
	{
		enum : uint8 { Begun, Crouches = 10, Rises, Slows, Stays, Halts, FliesAtHer, ComesDown, HasLanded };
		constexpr int32 LeapsAt = 5, StaysFor = 0x1D, HaltsFor = 9;
		constexpr float LeavesGround = -100.0f, SlowEnough = -1.0f, FliesBy = 12.0f, StrikesFrom = -200.0f;
		constexpr std::size_t OfBody = 1;
		StrikeWith(OrdyneBlows[OfLeap]);
		bool bOver = false;
		if (Beat() == Begun) { EnterBeat(Crouches); }
		if (Beat() == Crouches)
		{
			if (BeatBegins()) { Restart(Leaping); }
			if (!KeyBegins(LeapsAt, OfBody)) { Press(Aloft); }
			else
			{
				Lift(OrdyneLeaps.Lifts, OrdyneLeaps.MostLift);
				EnterBeat(Rises);
				Press(WayAhead());
				GoBy(OrdyneLeaps);
				ShakeView(Quake);
			}
		}
		const float OverGround = Place[1] - Ground;
		if (Beat() == Rises)
		{
			if (LeavesGround < OverGround) { Press(Aloft | KeepsFlying); }
			else { EnterBeat(Slows); }
		}
		if (Beat() == Slows && SlowEnough < Speed[1]) { EnterBeat(Stays); }
		if (Beat() == Stays)
		{
			Press(Aloft | KeepsFlying);
			if (StaysFor < BeatSteps()) { EnterBeat(Halts); }
		}
		if (Beat() == Halts)
		{
			Press(Aloft | KeepsFlying);
			SetAcross(0.0f);
			SetDown(0.0f);
			if (HaltsFor < BeatSteps()) { EnterBeat(FliesAtHer); }
		}
		if (Beat() == FliesAtHer)
		{
			if (BeatBegins()) { Push(FliesBy); }
			Press(KeepsFlying);
			if (StrikesFrom < OverGround) { EnterBeat(ComesDown); }
		}
		if (Beat() == ComesDown)
		{
			if (BeatBegins()) { Restart(LeapStrikes); }
			if (Presses(IsDown)) { EnterBeat(HasLanded); }
			else { Press(KeepsFlying); }
			bOver = BlowIsOver();
		}
		if (Beat() == HasLanded)
		{
			if (BeatBegins())
			{
				SetAcross(0.0f);
				SetDown(0.0f);
				ShakeView(Quake);
			}
			bOver = BlowIsOver() || bOver;
		}
		MoveBy(OrdyneLeaps);
		return bOver;
	}

	bool FClassicOrdyne::StrikeBehind()
	{
		using namespace OrdyneBeats;
		constexpr int32 GoesFrom = 3, GoesUntil = 5, StrikesAt = 2;
		StrikeWith(OrdyneBlows[OfBlowBehind]);
		if (Beat() == Begun) { EnterBeat(OfBehind); }
		bool bOver = false;
		if (Beat() == OfBehind)
		{
			if (BeatBegins()) { Restart(StrikingBehind); }
			else
			{
				if (GoesFrom <= TrackKey() && TrackKey() <= GoesUntil) { Press(KeepsGoing); }
				if (KeyBegins(StrikesAt)) { ShakeView(Quake); }
				bOver = BlowIsOver();
				Stride(OrdyneStepsBehind);
			}
		}
		MoveBy(OrdyneMoves);
		return bOver;
	}

	bool FClassicOrdyne::StrikeAhead()
	{
		using namespace OrdyneBeats;
		constexpr int32 SecondFrom = 6, ThirdFrom = 10;
		constexpr std::size_t OfBody = 1;
		if (Beat() == Begun) { EnterBeat(OfAhead); }
		bool bOver = false;
		if (Beat() == OfAhead)
		{
			if (BeatBegins()) { Restart(StrikingAhead); }
			else
			{
				if (KeyBegins(2, OfBody) || KeyBegins(6, OfBody) || KeyBegins(0xB, OfBody)) { ShakeView(Quake); }
				bOver = BlowIsOver();
			}
			Stride(OrdyneStepsAhead, OfBody);
		}
		MoveBy(OrdyneMoves);
		StrikeWith(OrdyneBlows[TrackKey(OfBody) < SecondFrom ? OfFirst : TrackKey(OfBody) < ThirdFrom ? OfSecond : OfThird]);
		return bOver;
	}

	bool FClassicOrdyne::StrikeBelow()
	{
		using namespace OrdyneBeats;
		constexpr int32 GoesAt = 7, StrikesAt = 8;
		constexpr float Goes = 20.0f;
		constexpr std::size_t OfBody = 1;
		StrikeWith(OrdyneBlows[OfBlowBelow]);
		if (Beat() == Begun) { EnterBeat(OfBelow); }
		bool bOver = false;
		if (Beat() == OfBelow)
		{
			if (BeatBegins()) { Restart(StrikingBelow); }
			else
			{
				if (KeyBegins(StrikesAt, OfBody)) { ShakeView(Quake); }
				if (KeyBegins(GoesAt, OfBody)) { Place[0] = Side * Goes + Place[0]; }
				bOver = BlowIsOver();
			}
		}
		MoveBy(OrdyneMoves);
		return bOver;
	}

	void FClassicOrdyne::SendsLot(uint32 Way)
	{
		FClassicSending Sending;
		Sending.Kind = ClassicFoeKinds::OrdynePart;
		Sending.All = -1;
		Sending.Lot = RaysNow;
		Sending.AtOnce = 30;
		Sending.bOnlyWhenTold = true;
		using enum FClassicShape::EForm;
		if (Way == GoesUp || Way == GoesDown)
		{
			Sending.Variants = {FClassicOrdynePart::SlowRay, 0};
			Sending.Each = 3;
			Sending.Shapes = {{Circle, Way == GoesUp ? std::array{5.0f, 60.0f, 170.0f} : std::array{5.0f, 120.0f, 40.0f}, true}};
		}
		else
		{
			const bool bAhead = Way == WayAhead();
			const float Strays = bAhead ? 0.5f : 0.2f;
			Sending.Variants = {FClassicOrdynePart::FastRay, 0};
			Sending.Each = bAhead ? 5 : 8;
			Sending.Shapes = {{Fan, {bAhead ? 15.0f : 8.0f, 90.0f, 0.0f}, true}, {About, {Strays, Strays}, true}};
		}
		TremblesOn();
		Has.Rays->Place = {Side * Mouth[0] + Place[0], Place[1] + Mouth[1]};
		Has.Rays->Face(Side);
		Has.Rays->Tell(Sending);
		Has.Rays->SendLot();
	}

	bool FClassicOrdyne::LetRaysGo()
	{
		enum : uint8 { Begun, Decides, Above, Before, Below, Behind, SlowOnes, WaitsLonger, FastOnes, Waits, Shuts, GivesUp };
		constexpr int32 LetsGoAt = 4, WaitsLongerFor = 75, WaitsFor = 45;
		constexpr std::size_t OfBody = 1;
		StrainsWith(StrainsForRays);
		if (Beat() == Decides && BeatBegins())
		{
			const uint8 Which = Presses(WayAhead()) ? Before : Presses(WayBack()) ? Behind : Presses(GoesUp) ? Above : Presses(GoesDown) ? Below : GivesUp;
			if (Which != GivesUp) { Restart(RaysBegin); }
			EnterBeat(Which);
		}
		if (Above <= Beat() && Beat() <= Behind && KeyBegins(LetsGoAt, OfBody))
		{
			const bool bSlow = Beat() == Above || Beat() == Below;
			SendsLot(Beat() == Above ? GoesUp : Beat() == Below ? GoesDown : Beat() == Before ? WayAhead() : WayBack());
			EnterBeat(bSlow ? SlowOnes : FastOnes);
		}
		if ((Beat() == SlowOnes || Beat() == FastOnes) && !Has.Rays->IsSending()) { EnterBeat(static_cast<uint8>(Beat() + 1)); }
		if ((Beat() == WaitsLonger && WaitsLongerFor <= BeatSteps()) || (Beat() == Waits && WaitsFor <= BeatSteps())) { EnterBeat(Shuts); }
		bool bOver = false;
		if (Beat() == Shuts || Beat() == GivesUp)
		{
			if (BeatBegins())
			{
				Restart(Beat() == Shuts ? RaysEnd : GivesUpRays);
				TremblesNoMore();
				AuraGoes();
			}
			else { bOver = AnimationOver(); }
		}
		MoveBy(OrdyneMoves);
		return bOver;
	}

	void FClassicOrdyne::LetsBallGo(const FPoint& Off, FClassicOrdynePart::EIs As)
	{
		Has.Ball->Becomes(FClassicOrdynePart::LooseBall);
		Has.Ball->PutBeside(*this, Off);
		Has.LooksOfBall->Becomes(FClassicOrdynePart::LooksOfBall);
		Has.EndOfChain->IsOf(Has.Ball);
		Has.EndOfChain->Becomes(FClassicOrdynePart::EndOfChain);
		if (As != FClassicOrdynePart::LooseBall) { Has.Ball->Becomes(As); }
	}

	void FClassicOrdyne::DropsBall(FClassicOrdynePart::EIs As)
	{
		AuraGoes();
		TremblesNoMore();
		if (!std::exchange(bBallOut, false)) { return; }
		const FPoint At = MarkedPoint().value_or(FPoint{});
		LetsBallGo({(At[0] - Place[0]) * Side, At[1] - Place[1]}, As);
	}

	bool FClassicOrdyne::ThrowBall()
	{
		enum : uint8 { Begun, Swings, SwingsOn, LetsBeltGo, ThrowsAway };
		constexpr std::size_t OfChain = 5, OfHand = 7;
		constexpr float Fast = 15.0f;
		bool bOver = false;
		if (Beat() == Begun) { EnterBeat(Presses(WayAhead()) ? ThrowsAway : Swings); }
		if (Beat() == Swings)
		{
			if (BeatBegins()) { Restart(SwingBegins); }
			else
			{
				if (KeyBegins(4, OfChain))
				{
					SwingsEnd();
					ShakeView(Quake);
				}
				if (KeyBegins(8, OfChain) || KeyBegins(0xF, OfChain) || KeyBegins(0x12, OfChain)) { LightsUp(); }
				if (AnimationOver()) { EnterBeat(SwingsOn); }
			}
			StrikeWith(OrdyneBlows[OfBall]);
		}
		if (Beat() == SwingsOn && !Presses(Strikes)) { EnterBeat(LetsBeltGo); }
		if (Beat() == LetsBeltGo)
		{
			if (BeatBegins()) { Restart(SwingEnds); }
			else
			{
				if (KeyBegins(6, OfChain) || KeyBegins(1, OfHand)) { ShakeView(Quake); }
				if (KeyBegins(3, OfHand)) { Has.EndOfChain->GoesOnWith(2); }
				bOver = AnimationOver();
			}
		}
		if (Beat() == ThrowsAway)
		{
			if (BeatBegins()) { Restart(ThrowsItAway); }
			if (KeyBegins(4, OfChain))
			{
				ShakeView(Quake);
				SwingsEnd();
			}
			if (KeyBegins(7, OfChain))
			{
				bBallOut = false;
				AuraGoes();
				LetsBallGo({508.0f, -164.0f}, FClassicOrdynePart::LooseBall);
				Has.Ball->FliesOff(Fast);
			}
			bOver = AnimationOver();
		}
		MoveBy(OrdyneMoves);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicOrdyne(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicOrdyne>(World, Flags); }

	std::unique_ptr<FClassicFoe> MakeClassicOrdynePart(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicOrdynePart>(World, Flags, static_cast<FClassicOrdynePart::EIs>(Variant));
	}
}

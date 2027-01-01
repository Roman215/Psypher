#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWaves.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr float Radian = 0.017453292f;
		constexpr FClassicArtFiles ArtOfThings{"WAGNER.MBS", "WAGNER.FTX"}, ArtOfWind{"EFFECT.MBS", "EFFECT.FTX"};
		/** As long as he does not put an end to it. */
		constexpr FCameraShakeWave Trembling{0.0f, 1.5f, 2.0f, 1.0f, -1};

		enum EBlow : std::size_t { Rising, Breath, Charge, Whirlwind, FallingFire };
	}

	class FClassicWagner;

	/** What Wagner lets go: a whirlwind that spits flinges, his breath of fire, or fire that falls from the sky and leaves a burning. */
	class FClassicWagnerThing final : public FClassicFoe
	{
	public:
		enum EIs : uint8 { IsWhirlwind, IsBreath, IsFallingFire };

		FClassicWagnerThing(FClassicWorld& World, const FClassicFlags& Flags, uint8 Is) : FClassicFoe(World, Flags, ItsKind)
		{
			constexpr uint8 LayerOfWinds = 7, LayerOfFire = 6;
			constexpr int32 SoundOfWinds = 0x254;
			bOtherWay = bHidesLife = true;
			if (Is == IsWhirlwind && !IsAny(World, IsWhirlwind)) { Sounds(SoundOfWinds); }
			SetState(Is);
			SetLayer(Is == IsWhirlwind ? LayerOfWinds : LayerOfFire);
		}

	private:
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::WagnerThing, {100, 100, 10, 60, 13, 0}, ArtOfThings};
		enum EPart : uint8 { Begun, IsOn, Goes };
		enum EShows : int16 { Whirling = 0x2D, Falling, Bursting, Breathing };

		bool Carry(uint8 Is) override
		{
			switch (Is)
			{
				case IsWhirlwind: Whirl(); break;
				case IsBreath: Breathe(); break;
				case IsFallingFire: FallDown(); break;
				default: break;
			}
			return false;
		}
		void Choose() override {}
		void Struck(FClassicCharacter*) override { Meets(); }
		void HasMet(FClassicCharacter&) override { Meets(); }
		void Meets()
		{
			if (State() == IsFallingFire) { Enter(Goes); }
			bHasMetOne = true;
		}

		static bool IsAny(const FClassicWorld& World, uint8 Is)
		{
			return std::ranges::any_of(World.Listed(), [Is](const auto& Actor)
			{
				const FClassicCharacter* const Each = Actor->AsCharacter();
				const FClassicFoe* const Foe = Each != nullptr ? Each->AsFoe() : nullptr;
				return Foe != nullptr && Foe->Kind() == ClassicFoeKinds::WagnerThing && Foe->State() == Is;
			});
		}
		/** Whose it is, as long as he is there (else: null). */
		FClassicWagner* His() const;
		void Whirl();
		void Breathe();
		void FallDown();

		bool bHasMetOne = false;
		/** The flinges it may yet spit. */
		int32 SpitsYet = 0;
	};

	/**
	 * Wagner, the dragon: on the ground he breathes fire and lifts off, or draws her in with whirlwinds; aloft he flies after her, charges
	 * along the ground and lands. Fire falls from the sky, and she can stand on his back.
	 */
	class FClassicWagner final : public FClassicFlier
	{
	public:
		FClassicWagner(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFlier(World, Flags, Wagners[0])
		{
			constexpr uint8 LayerOverGround = 2;
			constexpr FColour Shade{128.0f / 255.0f, 0.0f, 0.0f, 1.0f};
			bOtherWay = bHidesLife = true;
			Press(FallsDown | SlowsDown | SlowsAloft);
			ShadeIcon(Shade);
			SetLayer(LayerOverGround);
			Shock.Picture.Use(World.FindArt(Wagners[0].Art));
			Winds.Picture.Use(World.FindArt(ArtOfWind));
		}

		std::span<FClassicPicture* const> Over() override { return Pictures; }

		/** She stands on him. */
		bool BearsHer() const { return Her() != nullptr && Her()->Bearer == this; }
		/** He draws the winds together: the whirlwinds stay. */
		bool bKeepsWinds = false;
		/** What the things he lets go let go in their turn (as many there as there may be: null). */
		FClassicFoe* SpitsFlinge() { return Flinges->SendOneNow(); }
		FClassicFoe* LeavesBurning() { return Burnings->SendOneNow(); }

	private:
		enum EPosture : uint8 { OnGround, Reared, Aloft };
		enum EMove : uint8
		{
			FightsHer, StaysThere, Turns, GoesThere, LiftsOff, RearsUp, BreathesFire, DrawsHerIn, Charges, Dies = 10,
		};
		enum EPart : uint8
		{
			LooksAtHer = 0, LooksAgain = 3, Decides, DrawsIn, LooksOnceMore, DecidesAgain, Rears, BacksOff, Breathes, RearsAtOnce, Follows, ChargesNow,
			TakesOff, Lands, Waits,
		};
		enum EShows : int16
		{
			Standing, Walking, WalkingOn, WalkEnds, Backing, BackingOn, BackEnds, TurningRound = 9, Rises, Hovering, HoveringElse = 0x11, TurningAloft = 0x16, Landing, RearsBack,
			StandingReared, BreathingFire, BreathEnds, ComesDown, ChargeBegins, Charging, ChargeEnds, CallsWinds, HoldsWinds, WindsEnd, DyingOnGround, DyingAloft,
			ShockOfCharge = 0x31, IsFrozen = 0x43, IsFrozenAloft,
		};
		enum EWind : int16 { WindBlows = 8 };
		/** A drawing about him that comes and goes slowly. */
		struct FVeil
		{
			enum EPhase : uint8 { Away, Comes, Stays, Fades };

			void Show(int32 Animation, float InSide, EPhase InPhase, uint8 InSeen)
			{
				Picture.Set(Animation);
				bMirrored = 0.0f < InSide;
				Phase = InPhase;
				Seen = InSeen;
			}
			/** More or less of it seen by so much; true once it is all there, or nothing of it. */
			bool Goes(float By)
			{
				constexpr float Whole = 255.0f, OfWhole = 1.0f / Whole;
				Seen = static_cast<uint8>(TruncateToInt32(std::clamp(static_cast<float>(Seen) * OfWhole + By, 0.0f, 1.0f) * Whole));
				return By < 0.0f ? Seen == 0 : Seen == static_cast<uint8>(Whole);
			}

			FClassicPicture Picture;
			EPhase Phase = Away;
			uint8 Seen = 0;
			bool bMirrored = false;
		};

		void Do() override;
		void Reflect() override;
		void Choose() override { SetState(!bDead ? FightsHer : Posture == Reared ? RearsUp : Presses(IsDown) ? Dies : StaysThere); }
		bool Carry(uint8 Number) override;
		/** Nothing moves him; dead, he comes down first. */
		void Struck(FClassicCharacter* By) override
		{
			LoseLife(By, NoState);
			bDead = bDead || Life() < 1;
		}
		void ShowsFrozen() override { Play(Posture == Aloft ? IsFrozenAloft : IsFrozen); }
		void ShowOver(bool bHeld) override;

		bool FightHer();
		/** The next part of his plan, with nothing pressed for the last one; true when he is dead, and has none any more. */
		bool GoesOnTo(uint8 Number)
		{
			Enter(Number);
			Release(~static_cast<uint32>(Lasting));
			return bDead;
		}
		bool TurnsToHerIn(uint8 InPart)
		{
			TurnsToHer(InPart);
			return Carry(Turns);
		}
		/** Fire falls about her, when there is room for all of it. */
		void SendsFire()
		{
			if (bDead) { return; }
			Fire->Face(SideOf(HerX()));
			Fire->SendLot();
		}
		void FliesAsHigh() { if (IsTooLow()) { Press(GoesUp); } }

		bool StayThere();
		bool GoThere();
		/** From the ground to a posture, or from that to the ground. */
		bool ChangeTo(EPosture To);
		bool BreatheFire();
		void LetsFireGo();
		bool DrawHerIn();
		bool ChargeOn();
		bool Die();
		void GoAsPressed(const FClassicFoeMotion& Motion, uint32 Way)
		{
			if (Presses(GoesUp)) { Lift(Motion.Lifts, Motion.MostLift); }
			if (Presses(Way)) { GoBy(Motion); }
		}
		bool IsAtKey(int32 From, int32 To) const { return From <= TrackKey() && TrackKey() <= To; }

		FVeil Shock, Winds;
		std::array<FClassicPicture*, 2> Pictures{&Winds.Picture, &Shock.Picture};
		FClassicGenerator *Fire = nullptr, *Flinges = nullptr, *Burnings = nullptr;
		bool bDead = false;
		/** How far he draws her in a step. */
		float Draws = 0.0f;
	};

	FClassicWagner* FClassicWagnerThing::His() const
	{
		for (const auto& Actor : World.Listed())
		{
			FClassicCharacter* const Each = Actor->AsCharacter();
			const FClassicFoe* const Foe = Each != nullptr ? Each->AsFoe() : nullptr;
			if (Foe != nullptr && Foe->Kind() == ClassicFoeKinds::Wagner && !Foe->bGone) { return static_cast<FClassicWagner*>(Each); }
		}
		return nullptr;
	}

	void FClassicWagnerThing::Whirl()
	{
		constexpr int32 Spits = 3, SpitsEvery = 120, StaysFor = 420, StrikesFrom = 12;
		constexpr std::size_t OfBlow = 10;
		constexpr float Gain = 0.1f, Most = 1.5f, SpitsWithin = 600.0f, Highest = -500.0f, Lowest = -200.0f, Fading = 1.0f / 180.0f, Slows = 0.001f;
		FClassicWagner* const Whose = His();
		StrikeWith(WagnerBlows[Whirlwind]);
		Stance.bPassesThrough = true;
		if (Whose != nullptr && Whose->BearsHer()) { Stance.bHarmless = true; }
		if (Part() == Begun)
		{
			Play(Whirling);
			Enter(IsOn);
			SetMeets(PlayersBody, FoesBody);
			SpitsYet = Spits;
		}
		if (Part() == IsOn)
		{
			bGrips = true;
			if (TrackKey(OfBlow) < StrikesFrom) { Stance.bHarmless = true; }
			else
			{
				Push(Gain, Most);
				if (OffHer() <= SpitsWithin && 0 < SpitsYet && Whose != nullptr && !IsOutOfSight() && Steps() % SpitsEvery == 0)
				{
					if (FClassicFoe* const One = Whose->SpitsFlinge())
					{
						const float Over = Between(Lowest, Highest);
						One->Face(Side);
						One->Place = {Place[0], Over + Place[1]};
						One->Speed[0] *= One->SideOf(HerX());
						--SpitsYet;
					}
				}
			}
			if (Whose == nullptr || !Whose->bKeepsWinds) { Enter(Goes); }
		}
		if (Part() == Goes)
		{
			if (Begins()) { Until = StaysFor; }
			if (Until <= Steps())
			{
				Stance.bHarmless = true;
				if (FadeAway(Fading)) { LeaveAtOnce(0, 0); }
			}
		}
		Slow(Slows);
	}

	void FClassicWagnerThing::Breathe()
	{
		bGroundless = true;
		StrikeWith(WagnerBlows[Breath]);
		if (Part() == Begun)
		{
			Play(Breathing);
			Enter(IsOn);
			ShadeIcon({});
		}
		if (Part() == IsOn && AnimationOver()) { Enter(Goes); }
		if (Part() == Goes) { LeaveAtOnce(0, 0); }
	}

	void FClassicWagnerThing::FallDown()
	{
		constexpr float Gravity = 0.1f, MostFall = 15.0f, QuarterTurn = 1.5707964f, Red = 32.0f / 255.0f;
		constexpr int32 SoundOfFire = 0x253;
		StrikeWith(WagnerBlows[FallingFire]);
		if (bHasMetOne) { Stance.bHarmless = true; }
		if (Part() == Begun)
		{
			Restart(Falling);
			Enter(IsOn);
			ShadeIcon({1.0f, Red, Red, 1.0f});
			SetMeets(PlayersBody, FoesBody);
			Sounds(SoundOfFire);
		}
		if (Part() == IsOn)
		{
			if (Fall(Gravity, MostFall)) { Enter(Goes); }
			else
			{
				TurnToFlight();
				Tilt = Side * -QuarterTurn + Tilt;
			}
		}
		if (Part() != Goes) { return; }
		Stance.bUntouched = true;
		if (Begins())
		{
			Restart(Bursting);
			Tilt = 0.0f;
			SetAcross(0.0f);
			SetDown(0.0f);
			FClassicWagner* const Whose = His();
			if (FClassicFoe* const Left = Whose != nullptr && !bHasMetOne ? Whose->LeavesBurning() : nullptr)
			{
				Left->Face(Side);
				Left->Place = Place;
			}
		}
		else if (AnimationOver()) { LeaveAtOnce(0, 0); }
	}

	void FClassicWagner::Do()
	{
		if (Fire == nullptr)
		{
			using EForm = FClassicShape::EForm;
			const auto Send = [this](uint16 Kind, int32 Variant, int32 Lot, int32 AtOnce, std::vector<FClassicShape> Shapes)
			{
				FClassicSending Sending;
				Sending.Kind = Kind;
				Sending.Variants = {Variant, 0};
				Sending.All = -1;
				Sending.Lot = Lot;
				Sending.AtOnce = AtOnce;
				Sending.bFirstWaits = Sending.bOnlyWhenTold = true;
				Sending.Shapes = std::move(Shapes);
				if (Kind == ClassicFoeKinds::WagnerThing)
				{
					Sending.Each = 20;
					Sending.Strewn = {500, 0};
				}
				return static_cast<FClassicGenerator*>(&World.AddTo(*this, std::make_unique<FClassicGenerator>(World, Flags, Sending)));
			};
			Fire = Send(ClassicFoeKinds::WagnerThing, FClassicWagnerThing::IsFallingFire, 5, 15,
				{{EForm::Same, {-200.0f}}, {EForm::Player, {0.0f, -1000.0f}}, {EForm::Same, {3.0f, 5.0f}, true}, {EForm::About, {3.0f, 1.0f}, true}});
			Flinges = Send(ClassicFoeKinds::Flinge, 1, 1, 10, {{EForm::Same, {6.0f, 5.0f}, true}, {EForm::About, {2.0f, 2.0f}, true}});
			Burnings = Send(ClassicFoeKinds::Burning, 1, 1, 5, {{EForm::Same, {0.0f, -5.0f}, true}, {EForm::About, {0.0f, 2.0f}, true}});
		}
		FClassicFlier::Do();
	}

	void FClassicWagner::Reflect()
	{
		constexpr float Ahead = 150.0f, Over = 250.0f;
		bNear = Stance.bHeavy = true;
		if (bDead) { Stance.bUntouched = Stance.bHarmless = true; }
		if (BearsHer() && World.Fight != nullptr) { World.Fight->LookTo({.At = {Side * Ahead + Place[0], Place[1] - Over}}); }
	}

	bool FClassicWagner::Carry(uint8 Number)
	{
		switch (Number)
		{
			case FightsHer: return FightHer();
			case StaysThere: return StayThere();
			case Turns:
				MoveBy(WagnerMoves);
				return TurnsAbout(Posture == Aloft ? TurningAloft : TurningRound);
			case GoesThere: return GoThere();
			case LiftsOff: return ChangeTo(Aloft);
			case RearsUp: return ChangeTo(Reared);
			case BreathesFire: return BreatheFire();
			case DrawsHerIn: return DrawHerIn();
			case Charges: return ChargeOn();
			case Dies: return Die();
			default: return false;
		}
	}

	bool FClassicWagner::FightHer()
	{
		constexpr float Close = 300.0f, NotFar = 600.0f, Far = 1200.0f, High = 150.0f;
		constexpr int32 Second = 60;
		if (Her() == nullptr) { return true; }
		const float Off = OffHer();
		const bool bHigh = High < std::fabs(Place[1] - Her()->Middle()[1]);
		const auto Seconds = [this](int32 Span, int32 AndSo) { return Draw() % Span * Second + AndSo; };

		if (Part() == LooksAtHer && TurnsToHerIn(LooksAtHer) && GoesOnTo(LooksAgain)) { return true; }
		if (Part() == LooksAgain && TurnsToHerIn(LooksAgain) && GoesOnTo(Decides)) { return true; }
		if (Part() == Decides)
		{
			constexpr std::array<uint8, 4> Then{DrawsIn, Rears, Follows, TakesOff};
			Enter(Then[NotFar <= Off ? Pick({5, 4, 2, 0}) : Close <= Off ? Pick({3, 3, 3, 0}) : bHigh ? Pick({4, 5, 2, 0}) : Pick({4, 3, 4, 6})]);
		}
		if (Part() == DrawsIn)
		{
			constexpr int32 SendsEvery = 300, SendsAt = 120, SendsOnceIn = 3;
			if (Begins())
			{
				Hold(Strikes);
				Until = Off < Close ? Seconds(3, 120) : Seconds(5, Off < Far ? 240 : 0);
			}
			if (Until <= Steps()) { Hold(0); }
			if (Steps() % SendsEvery == SendsAt && Draw() % SendsOnceIn == 0) { SendsFire(); }
			if (Carry(DrawsHerIn) && GoesOnTo(LooksOnceMore)) { return true; }
		}
		if (Part() == LooksOnceMore && TurnsToHerIn(LooksOnceMore) && GoesOnTo(DecidesAgain)) { return true; }
		if (Part() == DecidesAgain)
		{
			constexpr std::array<uint8, 3> Then{Rears, Follows, TakesOff};
			Enter(Then[NotFar <= Off || (Off < Close && bHigh) ? Pick({5, 2, 0}) : Close <= Off ? Pick({5, 3, 0}) : Pick({5, 4, 6})]);
		}
		if (Part() == Rears)
		{
			if (Begins() && Posture == Reared) { Enter(BacksOff); }
			if (Carry(RearsUp) && GoesOnTo(IsOutOfSight() ? Breathes : BacksOff)) { return true; }
		}
		if (Part() == BacksOff)
		{
			constexpr int32 RearsOnceIn = 5;
			if (Begins())
			{
				Hold(WayBack());
				Until = Seconds(3, 30);
				WantsToBeAbout(-200.0f, 200);
			}
			FliesAsHigh();
			if (Until <= Steps()) { Hold(0); }
			if (Carry(StaysThere) && GoesOnTo(!IsOutOfSight() && Draw() % RearsOnceIn == 0 ? RearsAtOnce : Breathes)) { return true; }
		}
		if (Part() == Breathes)
		{
			if (Begins())
			{
				Hold(WayAhead() | Strikes);
				Until = Seconds(6, 300);
				WantsToBeAbout(-200.0f, 200);
			}
			FliesAsHigh();
			if (Until <= Steps()) { Hold(0); }
			if (Carry(BreathesFire) && GoesOnTo(Waits)) { return true; }
		}
		if (Part() == RearsAtOnce)
		{
			if (Begins())
			{
				if (Posture != Reared) { Enter(Waits); }
				SendsFire();
			}
			if (Carry(RearsUp) && GoesOnTo(Waits)) { return true; }
		}
		if (Part() == Follows)
		{
			constexpr int32 GivesUpAfter = 600, Nearest = 1800, AndUpTo = 1000;
			if (Begins())
			{
				Hold(WayAhead());
				Until = Seconds(3, 180);
				WantsToBeAbout(-300.0f, 250);
				Goal[0] = static_cast<float>(Draw() % AndUpTo + Nearest);
			}
			FliesAsHigh();
			if (Steps() < GivesUpAfter) { if (Until <= Steps() && IsWithin(Goal[0], 0.0f)) { Hold(Runs); } }
			else if (!Presses(Runs)) { Hold(0); }
			if (Carry(GoesThere))
			{
				const bool bCharges = Presses(Runs);
				if (!bCharges) { SendsFire(); }
				if (GoesOnTo(bCharges ? ChargesNow : Waits)) { return true; }
			}
		}
		if (Part() == ChargesNow)
		{
			if (Begins()) { Hold(WayAhead()); }
			if (Carry(Charges) && GoesOnTo(Lands)) { return true; }
		}
		if (Part() == TakesOff && Carry(LiftsOff) && GoesOnTo(Lands)) { return true; }
		if (Part() == Lands)
		{
			if (Begins() && Posture != Aloft) { Enter(Waits); }
			if (Carry(LiftsOff) && GoesOnTo(Waits)) { return true; }
		}
		return Part() == Waits && Carry(StaysThere);
	}

	bool FClassicWagner::StayThere()
	{
		constexpr int32 FlapsFrom = 3, FlapsTo = 8, SometimesElse = 5;
		bool bOver = false;
		if (!BeatBegins())
		{
			if (!bDead && IsAtKey(FlapsFrom, FlapsTo))
			{
				if (Posture == Reared) { GoAsPressed(WagnerFlaps, WayBack()); }
				else if (Posture == OnGround) { GoAsPressed(WagnerMoves, 0); }
			}
			bOver = AnimationOver();
		}
		else if (Posture != Aloft) { Play(Posture == Reared ? StandingReared : Standing); }
		else if (Animation() == Hovering) { RestartEither(Hovering, HoveringElse, SometimesElse); }
		else { Play(Hovering); }
		MoveBy(WagnerMoves);
		return bOver;
	}

	bool FClassicWagner::GoThere()
	{
		enum : uint8 { Begun, Goes = 7, Ends };
		bool bOver = false;
		if (Beat() == Begun)
		{
			if (!Presses(AnyWay)) { return true; }
			EnterBeat(Goes);
		}
		if (Beat() == Goes)
		{
			if (BeatBegins()) { Play(Presses(WayAhead()) ? Walking : Backing); }
			else
			{
				const bool bBacks = Animation() == Backing || Animation() == BackingOn;
				const FClassicFoeMotion& Motion = bBacks ? WagnerFlaps : WagnerWalks;
				if (AnimationOver())
				{
					if (!bBacks && Presses(Runs)) { return true; }
					if (!Presses(bBacks ? WayBack() : WayAhead()) || bDead) { EnterBeat(Ends); }
				}
				if (!bDead && (bBacks ? IsAtKey(4, 8) : IsAtKey(2, 7))) { GoAsPressed(Motion, AnyWay); }
				if (AnimationOver()) { Play(bBacks ? BackingOn : WalkingOn); }
				MoveBy(Motion);
			}
		}
		if (Beat() == Ends)
		{
			if (BeatBegins()) { Play(Animation() == BackingOn ? BackEnds : WalkEnds); }
			else { bOver = AnimationOver(); }
		}
		if (Beat() != Goes) { MoveBy(WagnerMoves); }
		return bOver;
	}

	bool FClassicWagner::ChangeTo(EPosture To)
	{
		constexpr FCameraShakeWave Quake{0.0f, 8.0f, 8.0f, 0.9f, 0x3C};
		constexpr int32 LeavesGroundAt = 7;
		bool bOver = false;
		if (BeatBegins())
		{
			if (Posture == To) { Restart(To == Aloft ? Landing : ComesDown); }
			else if (Posture == OnGround) { Restart(To == Aloft ? Rises : RearsBack); }
		}
		else
		{
			bOver = AnimationOver();
			if (bOver) { Posture = Posture == OnGround ? To : OnGround; }
			if (Animation() == Rises && KeyBegins(LeavesGroundAt, 1)) { ShakeView(Quake); }
		}
		if (To == Aloft && Posture == OnGround) { StrikeWith(WagnerBlows[Rising]); }
		MoveBy(WagnerMoves);
		return bOver;
	}

	bool FClassicWagner::BreatheFire()
	{
		enum : uint8 { Breathes, Ends };
		constexpr std::size_t OfFire = 4;
		constexpr int32 FireEvery = 7;
		bool bOver = false;
		if (Beat() == Breathes)
		{
			if (BeatBegins())
			{
				Restart(BreathingFire);
				Posture = OnGround;
			}
			if (AnimationOver() && (!Presses(Strikes) || bDead)) { EnterBeat(Ends); }
			else
			{
				if (KeyBegins(1, OfFire)) { ShakeView(Trembling); }
				if (0 < TrackKey(OfFire) && BeatSteps() % FireEvery == 1) { LetsFireGo(); }
				if (!bDead)
				{
					if (IsAtKey(2, 9)) { GoAsPressed(WagnerFlaps, WayBack()); }
					else if (IsAtKey(15, 17) || IsAtKey(20, 27)) { GoAsPressed(WagnerBreathes, WayAhead()); }
				}
			}
		}
		if (Beat() == Ends)
		{
			if (BeatBegins())
			{
				Restart(BreathEnds);
				SteadyView();
			}
			else { bOver = AnimationOver(); }
		}
		MoveBy(WagnerMoves);
		return bOver;
	}

	void FClassicWagner::LetsFireGo()
	{
		constexpr int32 TurnsLeast = 30, TurnsAndUpTo = 21, LargerBy = 301;
		constexpr float OfLarger = 0.001f;
		auto Made = std::make_unique<FClassicWagnerThing>(World, Flags, FClassicWagnerThing::IsBreath);
		Made->Face(Side);
		// By how far it is from him, as the game puts it there: the sums round so.
		const FPoint Mouth = MarkedPoint().value_or(FPoint{});
		const FPoint Off{(Mouth[0] - Place[0]) * Side, Mouth[1] - Place[1]};
		Made->Place = {Side * Off[0] + Place[0], Place[1] + Off[1]};
		Made->Turn = static_cast<float>(Draw() % TurnsAndUpTo + TurnsLeast) * -Radian * Side;
		const float Larger = static_cast<float>(Draw() % LargerBy) * OfLarger + 1.0f;
		Made->Scale = {Larger, Larger};
		World.Add(std::move(Made));
	}

	bool FClassicWagner::DrawHerIn()
	{
		enum : uint8 { Calls, Gathers, Pulls, Ends };
		constexpr int32 WindsAfter = 23, HowMany = 5, DrawsFrom = 1, DrawsTo = 10;
		constexpr float Apart = 1200.0f, First = -800.0f, Reach = 1200.0f, Gain = 0.1f, Most = 3.0f, Loses = 0.01f;
		bool bOver = false;
		if (Beat() == Calls)
		{
			if (BeatBegins())
			{
				Restart(CallsWinds);
				Winds.Show(WindBlows, Side, FVeil::Comes, Winds.Seen);
				Draws = 0.0f;
			}
			else if (AnimationOver())
			{
				EnterBeat(Gathers);
				bKeepsWinds = true;
			}
		}
		if (Beat() == Gathers)
		{
			if (!Presses(Strikes))
			{
				if (AnimationOver()) { EnterBeat(Ends); }
			}
			else
			{
				if (BeatBegins())
				{
					Restart(HoldsWinds);
					ShakeView(Trembling);
				}
				if (WindsAfter < BeatSteps())
				{
					for (int32 Each = 0; Each < HowMany; ++Each)
					{
						auto Made = std::make_unique<FClassicWagnerThing>(World, Flags, FClassicWagnerThing::IsWhirlwind);
						Made->Face(Side);
						Made->Place = {(static_cast<float>(Each) * Apart + First) * Side + Place[0], Place[1]};
						World.Add(std::move(Made));
					}
					EnterBeat(Pulls);
				}
			}
		}
		if (Beat() == Pulls)
		{
			if ((!Presses(Strikes) || bDead) && AnimationOver()) { EnterBeat(Ends); }
			if (IsAtKey(DrawsFrom, DrawsTo)) { Draws = std::min(Most, IsWithin(Reach, Reach) ? Draws + Gain : Draws); }
		}
		if (Her() != nullptr) { Her()->Place[0] = Draws * Side + Her()->Place[0]; }
		Draws = std::max(Draws - Loses, 0.0f);
		if (Beat() == Ends)
		{
			if (BeatBegins())
			{
				Restart(WindsEnd);
				SteadyView();
				bKeepsWinds = false;
			}
			else if (AnimationOver())
			{
				bOver = true;
				Winds.Phase = FVeil::Fades;
			}
		}
		MoveBy(WagnerMoves);
		return bOver;
	}

	bool FClassicWagner::ChargeOn()
	{
		enum : uint8 { Begun, Goes, Ends };
		constexpr float ShockEndsUnder = 10.0f, Slowest = 5.0f;
		constexpr int32 SoundOfCharge = 0x255, StandsAt = 3;
		bool bOver = false;
		StrikeWith(WagnerBlows[Charge]);
		if (Beat() == Begun)
		{
			if (BeatBegins()) { Play(ChargeBegins); }
			if (!bDead && IsAtKey(2, 10)) { GoBy(WagnerCharges); }
			if (AnimationOver())
			{
				Posture = Aloft;
				EnterBeat(Goes);
			}
		}
		if (Beat() == Goes)
		{
			if (BeatBegins())
			{
				constexpr uint8 Whole = 255;
				Play(Charging);
				Shock.Show(ShockOfCharge, Side, FVeil::Comes, Whole);
				ShakeView(Trembling);
				Sounds(SoundOfCharge);
			}
			const float Fast = std::fabs(Speed[0]);
			if (Fast < ShockEndsUnder) { Shock.Phase = FVeil::Fades; }
			if (Fast < Slowest) { EnterBeat(Ends); }
		}
		if (Beat() == Ends)
		{
			if (BeatBegins()) { Play(ChargeEnds); }
			if (KeyBegins(StandsAt)) { SteadyView(); }
			bOver = AnimationOver();
		}
		MoveBy(WagnerCharges);
		return bOver;
	}

	bool FClassicWagner::Die()
	{
		bool bOver = false;
		if (BeatBegins()) { Restart(Posture == Aloft ? DyingAloft : DyingOnGround); }
		else { bOver = AnimationOver(); }
		MoveBy(WagnerMoves);
		if (bOver)
		{
			bDead = false;
			SetState(StaysDead);
		}
		return bOver;
	}

	void FClassicWagner::ShowOver(bool bHeld)
	{
		constexpr float Each = 1.0f / 60.0f, ShockAhead = 150.0f;
		const auto ShowVeil = [this, bHeld](FVeil& Veil, const FPoint& At)
		{
			constexpr uint8 LayerOfVeils = 7;
			if (Veil.Phase == FVeil::Away) { return; }
			FSprite& Sprite = Veil.Picture.Sprite;
			Sprite.Colours[0] = Sprite.ColourTargets[0] = {255, 255, 255, Veil.Seen};
			ShowAlone(Veil.Picture, At, Veil.bMirrored, bHeld);
			Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + LayerOfVeils);
		};
		if (!bHeld)
		{
			if (Winds.Phase == FVeil::Fades && Winds.Goes(-Each)) { Winds.Phase = FVeil::Away; }
			else if (Winds.Phase == FVeil::Comes && Winds.Goes(Each)) { Winds.Phase = FVeil::Stays; }
			if (Shock.Phase == FVeil::Fades && Shock.Goes(-Each)) { Shock.Phase = FVeil::Away; }
			Shock.bMirrored = 0.0f < Side;
		}
		ShowVeil(Winds, World.Camera);
		ShowVeil(Shock, {Side * ShockAhead + Place[0], Place[1]});
	}

	std::unique_ptr<FClassicFoe> MakeClassicWagner(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicWagner>(World, Flags); }
	std::unique_ptr<FClassicFoe> MakeClassicWagnerThing(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicWagnerThing>(World, Flags, static_cast<uint8>(Variant));
	}
}

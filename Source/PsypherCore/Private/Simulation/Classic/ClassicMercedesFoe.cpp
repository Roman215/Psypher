#include "Simulation/Classic/ClassicFoes.h"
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
		constexpr FClassicIconFiles MercedesIcon{{"MERCEDES_ENEMY_ICON.MBS", "MERCEDES_ENEMY_ICON.FTX"}, 0};
		constexpr float Quarter = 64.0f / 255.0f;
	}

	/** A shot of hers, the plain one or the one she has loaded: it flies straight on until it meets something, and bursts. */
	class FClassicMercedesShot final : public FClassicFoe
	{
	public:
		FClassicMercedesShot(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& Whose, bool bLoaded) : FClassicFoe(World, Flags, MercedesFoes[1])
		{
			SetIcon(MercedesIcon);
			ShadeIcon({1.0f, Quarter, Quarter, 1.0f});
			// Her art looks left.
			bOtherWay = bNoShadow = true;
			Owner = &Whose;
			SetLayer(0);
			SetState(bLoaded ? 1 : 0);
		}

	private:
		enum EPart : uint8 { Flies, Bursts };

		void Do() override
		{
			constexpr int32 Flying = 0x46, Bursting = 0x47;
			constexpr std::array<int32, 2> FliesFor{113, 100};
			StrikeWith(MercedesShotBlows[State()]);
			if (Part() == Flies)
			{
				if (Begins()) { Play(State() * 2 + Flying); }
				if (Landed() || FliesFor[State()] <= Steps()) { Enter(Bursts); }
				TurnToFlight();
			}
			if (Part() == Bursts)
			{
				if (Begins())
				{
					Play(State() * 2 + Bursting);
					Rest();
				}
				else if (AnimationOver()) { LeaveAtOnce(0, 0); }
			}
		}
		bool Carry(uint8) override { return false; }
		void Choose() override {}
		void Struck(FClassicCharacter*) override { Enter(Bursts); }
		void HasMet(FClassicCharacter&) override { Enter(Bursts); }
	};

	/**
	 * Mercedes as a foe, the sixth chapter's last: she keeps her distance on the ground or hovering, lets rows of shots go at her
	 * from there, crouched or in a leap, loads one that throws, draws in what phozons there are, and mends at times.
	 */
	class FClassicMercedesFoe final : public FClassicFoe
	{
	public:
		FClassicMercedesFoe(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicFoe(InWorld, InFlags, MercedesFoes[0])
		{
			constexpr FClassicArtFiles MemoryArt{"ONMEMORY.MBS", "ONMEMORY.FTX"};
			constexpr uint8 LayerOverGround = 4;
			ShadeIcon({1.0f, 1.0f, Quarter, 1.0f});
			// Her art looks left.
			bOtherWay = true;
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetLayer(LayerOverGround);
			for (FAbout* const Each : {&BowLight, &Flash}) { Each->Picture.Use(World.FindArt(MercedesFoes[0].Art)); }
			Glow.Picture.Use(World.FindArt(MemoryArt));
		}

		std::span<FClassicPicture* const> Over() override { return Pictures; }
		FPoint PhozonsGoTo() const override
		{
			constexpr float Ahead = 50.0f, Up = 60.0f;
			return {Side * Ahead + Place[0], Place[1] - Up};
		}
		void TakePhozon(const FPoint&) override
		{
			constexpr float Mends = 0.01f;
			MendShare(Mends);
		}

	private:
		enum EMove : uint8 { FightsHer, StaysThere, Turns, GoesThere, GoesThroughAir, CrouchesDown, Shoots, DrawsIn = 8, MendsHerself, Staggers, IsThrown };
		enum EPosture : uint8 { Stands, Crouches, IsAloft, Hovers };
		enum EPart : uint8
		{
			Decides, LeapsOff, FindsPlace, TurnsThere, GoesOn, ArrivesThere, LooksAtHer, FromGround, FromAir, ShootsStanding, GoesDown, ShootsCrouched,
			LeapsFirst, FallsFirst, ShootsAloft, ShootsHovering = 0x10, LoadsShot, LetsShotGo, Heals, TakesPhozons, RestsAtLast,
		};
		enum EShows : int16
		{
			Standing = 2, Going, GoingFast, SetsOff, TurningRound, HaltsFromGoing, HaltsFromFast, CrouchBegins = 0x0A, Crouching, CrouchEnds, TurnsCrouched,
			DrawBegins, Drawing, DrawEnds, MendBegins = 0x12, MendDrinks = 0x15, MendGlows = 0x1A, MendWaits, MendEnds, Reeling = 0x22, FliesBack, FliesBackOn,
			HitsGround, LandsThrown, LiesThere, GetsUp, LeapBegins = 0x2C, Rising, Falling, Landing, Hovering, Gliding, GlideBegins, GlideEnds,
			GlideEndsLate, TurnsHovering, ShotEndsDown = 0x36, ShotEndsAloft = 0x38, ShotEndsHovering, ShotFromGround = 0x3B, LoadedFromGround,
			ShotFromHover, LoadedFromHover, ShotCrouched = 0x43, FlashOfLoaded = 0x4A, FlashOfShot, LightOnBow, GlowBegins = 0xD3, GlowBursts = 0xD5,
		};
		static constexpr float NoBound = 1e6f;
		static constexpr FSpots BeforeHer{{450.0f, -400.0f, 1200.0f, 150.0f}}, CloseBefore{{150.0f, -300.0f, 500.0f, 200.0f}}, AboveHer{{100.0f, -600.0f, 1200.0f, -70.0f}},
			FarInAir{{400.0f, -250.0f, 600.0f, -100.0f}, 100.0f, 50.0f},
			NearInAir{{200.0f, -250.0f, 300.0f, -100.0f}, 100.0f, 50.0f};
		/** Where she goes on the ground: as high as whom she is after. */
		static constexpr FZone OnGround{300.0f, -NoBound, 700.0f, NoBound};
		static constexpr int32 LoadedAfter = 60, UntilMends = 1800;

		/** A picture about her, at a place of its own. */
		struct FAbout
		{
			FClassicPicture Picture;
			FPoint At{};
			float Turned = 0.0f;
			bool bOn = false;

			void Begins(int32 Animation)
			{
				Picture.Set(Animation);
				bOn = true;
			}
		};

		void Reflect() override;
		void ShowOver(bool bHeld) override
		{
			for (FAbout* const Each : {&BowLight, &Flash, &Glow})
			{
				if (Each->bOn) { ShowAlone(Each->Picture, Each->At, Side < 0.0f, bHeld, true, Each->Turned); }
			}
		}
		void Choose() override { SetState(FightsHer); }
		bool Carry(uint8 Number) override;
		void Struck(FClassicCharacter* By) override { Hurt(By, Staggers, IsThrown); }

		/** The next part of her plan, with nothing pressed for the last one; and with nothing held either. */
		void GoesOnTo(uint8 Number)
		{
			Enter(Number);
			Release(~static_cast<uint32>(Lasting));
		}
		void GoesOnFreeTo(uint8 Number)
		{
			GoesOnTo(Number);
			Hold(0);
		}
		void EndsUpright(uint8 Number)
		{
			Enter(Number);
			LetGoOf(EPress::GoesDown);
		}
		void MendShare(float Of) { Mend(TruncateToInt32(static_cast<float>(MostLife()) * Of), false); }
		/** A place in a zone about whom she is after, on her side of them or beyond. */
		FPoint SpotIn(const FSpots& Spots, bool bBeyond)
		{
			const float Towards = Her()->SideOf(Place[0]);
			return PlaceIn(Spots.Zone, bBeyond ? -Towards : Towards, LoweredBy(Spots, *Her()));
		}
		bool HasHerBefore(const FSpots& Spots) const { return Spots.Zone.Holds(LoweredBy(Spots, *this), SideOf(HerX()), Her()->Place); }

		bool FightHer();
		void Decide();
		void LeapOff();
		void FindPlace();
		/** A row of shots, so many at least and at most: each so many steps at most after the last one is out. */
		void ShootsRow(int32 Fewest, int32 Most, int32 Apart);
		void LoadShot();
		bool RestAtLast();

		/** The moves. */
		bool Stay();
		bool TurnRound();
		bool GoOnFoot();
		bool GlideOn();
		bool GoThroughAir();
		bool CrouchDown();
		bool Shoot();
		bool ShootCrouched(bool bLoaded);
		bool DrawIn();
		bool MendHerself();
		bool Stagger();
		bool FlyOff();
		void MovesHovering()
		{
			Press(Aloft);
			MoveBy(MercedesHovers);
		}
		/** As a move ends that she can load in: a step more of it, or none any longer. */
		void Loads() { Loaded = !Presses(Strikes) ? 0 : std::min(Loaded + 1, LoadedAfter); }
		void LosesHold()
		{
			Glow.bOn = false;
			Loaded = 0;
		}
		void LetShotGo(float Angle, bool bLoaded);
		void PushedBy(const FClassicFoeMotion& Motion) { Push(Motion.Gain, Motion.Most); }
		void LiftedBy(const FClassicFoeMotion& Motion) { Lift(Motion.Lifts, Motion.MostLift); }

		FAbout BowLight, Flash, Glow;
		std::array<FClassicPicture*, 3> Pictures{&BowLight.Picture, &Flash.Picture, &Glow.Picture};
		/** Where the last shot left, beside her. */
		FPoint Muzzle{};
		int32 Loaded = 0;
		int32 MendsAfter = UntilMends;
		/** The steps of a part of her plan; those until the next shot of a row, and how many are left of it. */
		int32 PartLasts = 0;
		int32 Waits = 0;
		int32 ShotsLeft = 0;
	};

	void FClassicMercedesFoe::Reflect()
	{
		bDrawsPhozons = false;
		if (Loaded == 0) { BowLight.bOn = false; }
		else if (!BowLight.bOn) { BowLight.Begins(LightOnBow); }
		MendsAfter = std::max(MendsAfter - 1, 0);
		BowLight.At = MarkedPoint().value_or(Place);
		Flash.At = {Side * Muzzle[0] + Place[0], Muzzle[1] + Place[1]};
	}

	bool FClassicMercedesFoe::Carry(uint8 Number)
	{
		switch (Number)
		{
			case FightsHer: return FightHer();
			case StaysThere: return Stay();
			case Turns: return TurnRound();
			case GoesThere: return Posture == Hovers ? GlideOn() : GoOnFoot();
			case GoesThroughAir: return GoThroughAir();
			case CrouchesDown: return CrouchDown();
			case Shoots: return Shoot();
			case DrawsIn: return DrawIn();
			case MendsHerself: return MendHerself();
			case Staggers: return Stagger();
			case IsThrown: return FlyOff();
			default: return false;
		}
	}

	void FClassicMercedesFoe::Decide()
	{
		if (Posture != Stands)
		{
			constexpr std::array<uint8, 3> Next{FindsPlace, LeapsOff, LooksAtHer};
			return Enter(Next[Pick({3, 1, 2})]);
		}
		constexpr int32 MostMinded = 8, OrElse = 16;
		constexpr float IsFarOff = 300.0f, MoreByWay = 50.0f, IsWeak = 0.66f;
		int32 ForPhozons = std::min(World.CountMotes(), MostMinded);
		if (IsFarOff < OffHer() && 0 < ForPhozons) { ForPhozons = TruncateToInt32(static_cast<float>(ForPhozons) + OffHer() / MoreByWay); }
		if (Pick({ForPhozons, OrElse}) == 0) { return Enter(TakesPhozons); }
		const int32 ToMend = ShareOfLife() < IsWeak && MendsAfter == 0 ? TruncateToInt32((1.0f - ShareOfLife()) * 4.0f + 1.0f) : 0;
		constexpr std::array<uint8, 4> Next{FindsPlace, LeapsOff, Heals, LooksAtHer};
		Enter(Next[Pick({1, 10, ToMend, 4})]);
	}

	void FClassicMercedesFoe::LeapOff()
	{
		if (Begins())
		{
			constexpr int32 Soonest = 20, Each = 10, Many = 11;
			if (Posture == Hovers) { PartLasts = 0; }
			else if (Posture == Stands) { PartLasts = Draw() % Many * Each + Soonest; }
			const std::size_t Way = Pick({1, 2, 4});
			if (Way != 1) { Hold(Way == 0 ? WayAhead() : WayBack()); }
		}
		if (Posture == IsAloft && PartLasts != 0 && Steps() == PartLasts) { Press(StrikesElse); }
		if (Carry(GoesThroughAir)) { GoesOnFreeTo(FindsPlace); }
	}

	void FClassicMercedesFoe::FindPlace()
	{
		if (Begins())
		{
			constexpr float TooNear = 400.0f, TooFar = 700.0f;
			if (Posture == Stands) { Goal = PlaceIn(OnGround, Her()->SideOf(Place[0]), Her()->Place); }
			else
			{
				const bool bBeyond = Draw() % 2 == 0;
				Goal = SpotIn(OffHer() < TooNear || TooFar < OffHer() ? FarInAir : NearInAir, bBeyond);
			}
		}
		Enter(TurnsThere);
	}

	void FClassicMercedesFoe::ShootsRow(int32 Fewest, int32 Most, int32 Apart)
	{
		if (Begins())
		{
			Waits = Draw() % Apart;
			ShotsLeft = Draw() % (Most - Fewest + 1) + Fewest;
		}
		if (Beat() != 1 || BeatSteps() < Waits || ShotsLeft == 0) { return; }
		if (--ShotsLeft == 0) { return; }
		CountAnew();
		EnterBeat(0);
		Again();
		Waits = Draw() % Apart;
	}

	void FClassicMercedesFoe::LoadShot()
	{
		if (Begins())
		{
			constexpr int32 Soonest = 60, Later = 31, All = 255;
			const int32 Goes = TruncateToInt32(ShareOfLife() * -200.0f + 255.0f);
			if (Pick({Goes, All - Goes}) != 0) { EndsUpright(RestsAtLast); }
			Waits = Draw() % Later + Soonest;
			if (Part() != LoadsShot) { return; }
		}
		Press(Strikes);
		if (Waits <= Steps()) { return Enter(LetsShotGo); }
		if (Posture == IsAloft)
		{
			if (Carry(GoesThroughAir))
			{
				EnterBeat(0);
				Again();
			}
		}
		else { Carry(Posture == Crouches ? CrouchesDown : StaysThere); }
	}

	bool FClassicMercedesFoe::RestAtLast()
	{
		if (Posture == Crouches || Posture == IsAloft)
		{
			if (Carry(Posture == Crouches ? CrouchesDown : GoesThroughAir)) { GoesOnTo(RestsAtLast); }
			return false;
		}
		if (Begins())
		{
			constexpr float IsNearHer = 200.0f;
			constexpr int32 Soonest = 20, Each = 10, Many = 10;
			PartLasts = IsNearHer <= OffHer() ? Draw() % Many * Each + Soonest : 0;
		}
		return Carry(StaysThere) || PartLasts <= Steps();
	}

	bool FClassicMercedesFoe::FightHer()
	{
		if (Her() == nullptr) { return false; }
		if (Part() == Decides) { Decide(); }
		if (Part() == LeapsOff) { LeapOff(); }
		if (Part() == FindsPlace) { FindPlace(); }
		if (Part() == TurnsThere)
		{
			if (Begins()) { Press(WayTo(Goal[0])); }
			if (Carry(Turns)) { GoesOnTo(GoesOn); }
		}
		if (Part() == GoesOn)
		{
			if (Begins()) { Hold(WaysTo(Goal) | GoesStraight); }
			LetGoOf(WaysPast(Goal));
			if (Carry(GoesThere)) { GoesOnFreeTo(ArrivesThere); }
		}
		if (Part() == ArrivesThere)
		{
			switch (Pick({3, 8, Posture == Hovers ? 1 : 0}))
			{
				case 0: Enter(RestsAtLast); break;
				case 1: Enter(LooksAtHer); break;
				default:
					Goal = SpotIn(FarInAir, true);
					Enter(TurnsThere);
					break;
			}
		}
		if (Part() == LooksAtHer)
		{
			TurnsToHer(LooksAtHer);
			if (Carry(Turns)) { GoesOnTo(Posture == Hovers ? FromAir : FromGround); }
		}
		if (Part() == FromGround) { Enter(HasHerBefore(AboveHer) ? GoesDown : HasHerBefore(BeforeHer) ? LeapsFirst : ShootsStanding); }
		if (Part() == FromAir)
		{
			if (HasHerBefore(CloseBefore)) { Enter(ShootsHovering); }
			else { Enter(HasHerBefore(BeforeHer) || Pick({5, 1}) == 0 ? FallsFirst : ShootsHovering); }
		}
		if (Part() == ShootsStanding)
		{
			ShootsRow(3, 5, 10);
			if (Carry(Shoots)) { GoesOnTo(LoadsShot); }
		}
		if (Part() == GoesDown)
		{
			if (Begins())
			{
				constexpr int32 WaitsAtMost = 10;
				Hold(EPress::GoesDown);
				Waits = Draw() % WaitsAtMost;
			}
			if (Carry(CrouchesDown) || (Beat() == 1 && Waits <= BeatSteps())) { GoesOnTo(ShootsCrouched); }
		}
		if (Part() == ShootsCrouched)
		{
			ShootsRow(4, 7, 5);
			if (Carry(Shoots))
			{
				if (HasHerBefore(AboveHer)) { Enter(LoadsShot); }
				else { EndsUpright(RestsAtLast); }
				Release(~static_cast<uint32>(Lasting));
			}
		}
		if (Part() == LeapsFirst || Part() == FallsFirst)
		{
			if (Begins())
			{
				constexpr int32 FallsFor = 30, Soonest = 20, Later = 21;
				Waits = Part() == LeapsFirst ? Draw() % Later + Soonest : FallsFor;
			}
			if (Carry(GoesThroughAir)) { GoesOnTo(RestsAtLast); }
			else if (Waits <= Steps()) { GoesOnTo(ShootsAloft); }
		}
		if (Part() == ShootsAloft)
		{
			ShootsRow(4, 7, 12);
			if (Carry(Shoots)) { GoesOnTo(RestsAtLast); }
		}
		if (Part() == ShootsHovering)
		{
			ShootsRow(5, 8, 10);
			if (Carry(Shoots)) { GoesOnTo(LoadsShot); }
		}
		if (Part() == LoadsShot) { LoadShot(); }
		if (Part() == LetsShotGo && Carry(Shoots))
		{
			GoesOnTo(RestsAtLast);
			LetGoOf(EPress::GoesDown);
		}
		if (Part() == Heals && Carry(MendsHerself))
		{
			GoesOnTo(RestsAtLast);
			MendsAfter = UntilMends;
		}
		if (Part() == TakesPhozons)
		{
			if (Begins())
			{
				constexpr int32 Soonest = 600, Each = 60, Many = 21;
				PartLasts = Draw() % Many * Each + Soonest;
			}
			if (0 < World.CountMotes() && Steps() < PartLasts) { Press(StrikesElse); }
			if (Carry(DrawsIn)) { GoesOnTo(RestsAtLast); }
		}
		return Part() == RestsAtLast && RestAtLast();
	}

	bool FClassicMercedesFoe::Stay()
	{
		bool bOver = false;
		if (Posture == Hovers || Posture == Stands)
		{
			if (Beat() == 0)
			{
				if (BeatBegins()) { Play(Posture == Hovers ? Hovering : Standing); }
				else { bOver = AnimationOver(); }
			}
			if (Posture == Hovers)
			{
				RiseBy(MercedesHovers);
				MovesHovering();
			}
			else { MoveBy(MercedesGoes); }
		}
		Loads();
		return bOver;
	}

	bool FClassicMercedesFoe::TurnRound()
	{
		const bool bOver = TurnsAbout(Posture == Hovers ? TurnsHovering : Posture == Crouches ? TurnsCrouched : TurningRound);
		if (Posture == Hovers) { MovesHovering(); }
		else { MoveBy(MercedesGoes); }
		Loads();
		return bOver;
	}

	bool FClassicMercedesFoe::GoOnFoot()
	{
		enum : uint8 { Goes, Stops, Halts };
		constexpr float IsFast = 3.0f;
		constexpr std::size_t OfSteps = 1;
		/** Where one way to go passes into the other: at a key of its steps, from a time in the other's. */
		struct FPasses { int32 Key; float Time; };
		static constexpr std::array<FPasses, 2> Passes{{{3, 32.0f}, {9, 76.0f}}};
		if (Posture == Crouches) { return false; }
		bool bOver = false, bPushed = false;
		if (Beat() == Goes)
		{
			const bool bNew = BeatBegins();
			if ((Presses() & AnyWay) == WayAhead())
			{
				const auto TurnsInto = [&](EShows Other)
				{
					const auto At = std::ranges::find_if(Passes, [this](const FPasses& Each) { return KeyBegins(Each.Key, OfSteps); });
					if (At != Passes.end()) { Restart(Other, At->Time); }
				};
				switch (Animation())
				{
					case Going:
						if (IsFast < std::fabs(Speed[0])) { TurnsInto(GoingFast); }
						break;
					case GoingFast:
						if (std::fabs(Speed[0]) < IsFast) { TurnsInto(Going); }
						break;
					case SetsOff:
						if (AnimationOver()) { Play(Going); }
						break;
					case TurningRound: Play(Going); break;
					default: Play(SetsOff); break;
				}
				bPushed = true;
			}
			else if (bNew) { bOver = true; }
			else { EnterBeat(Stops); }
		}
		if (Beat() == Stops)
		{
			if (Animation() == GoingFast) { Play(HaltsFromFast); }
			else if (Animation() == Going) { Play(HaltsFromGoing); }
			EnterBeat(Halts);
			bPushed = true;
		}
		if (Beat() == Halts && AnimationOver()) { bOver = true; }
		if (bPushed) { PushedBy(MercedesGoes); }
		MoveBy(MercedesGoes);
		Loads();
		return bOver;
	}

	bool FClassicMercedesFoe::GlideOn()
	{
		enum : uint8 { Glides, Halts, HaltsLate };
		constexpr int32 IsLong = 120;
		bool bOver = false;
		if (Beat() == Glides)
		{
			const bool bNew = BeatBegins();
			if ((Presses() & AnyWay) == WayAhead())
			{
				if (Animation() == TurnsHovering || (Animation() == GlideBegins && AnimationOver())) { Play(Gliding); }
				else if (Animation() != Gliding) { Play(GlideBegins); }
				PushedBy(MercedesHovers);
			}
			else if (bNew) { bOver = true; }
			else { EnterBeat(BeatSteps() < IsLong ? Halts : HaltsLate); }
		}
		if (Beat() == Halts || Beat() == HaltsLate)
		{
			if (BeatBegins()) { Play(Beat() == Halts ? GlideEnds : GlideEndsLate); }
			else if (AnimationOver()) { bOver = true; }
		}
		RiseBy(MercedesHovers);
		MovesHovering();
		Loads();
		return bOver;
	}

	bool FClassicMercedesFoe::GoThroughAir()
	{
		enum : uint8 { Begun, Rises, Falls, IsOver = 4 };
		static constexpr int16 Leap[]{LeapBegins, Rising, Falling, Landing};
		if (Beat() == Begun && BeatBegins())
		{
			if (Posture == IsAloft && Presses(IsDown))
			{
				Posture = Stands;
				return true;
			}
			if (Posture == IsAloft || Posture == Hovers) { EnterBeat(Falls); }
			else { StandsSteady(true); }
		}
		bool bOver = false;
		if (Beat() < IsOver)
		{
			bOver = Blown(Leap);
			if ((Beat() == Rises || Beat() == Falls) && Presses(StrikesElse))
			{
				Posture = Hovers;
				return true;
			}
			Posture = IsAloft;
			if (Beat() == Rises && BeatBegins() && Presses(IsDown)) { LiftedBy(MercedesGoes); }
			if (Beat() == Falls && BeatBegins()) { StandsSteady(false); }
			if (Beat() <= Falls) { GoBy(MercedesGoes); }
			if (bOver) { Posture = Stands; }
		}
		Loads();
		MoveBy(MercedesGoes);
		return bOver;
	}

	bool FClassicMercedesFoe::CrouchDown()
	{
		enum : uint8 { Begun, IsDownThere, Rises };
		constexpr int32 HasCrouched = 5;
		bool bOver = false;
		if (Beat() == Begun)
		{
			if (BeatBegins())
			{
				if (Posture == Crouches)
				{
					Play(Crouching);
					EnterBeat(IsDownThere);
				}
				else { Play(CrouchBegins); }
			}
			else if (KeyBegins(HasCrouched))
			{
				EnterBeat(IsDownThere);
				Posture = Crouches;
			}
		}
		if (Beat() == IsDownThere)
		{
			if (!Presses(EPress::GoesDown)) { EnterBeat(Rises); }
			else if (AnimationOver()) { Play(Crouching); }
		}
		if (Beat() == Rises)
		{
			if (BeatBegins()) { Play(CrouchEnds); }
			else if (AnimationOver())
			{
				Posture = Stands;
				bOver = true;
			}
		}
		MoveBy(MercedesGoes);
		Loads();
		return bOver;
	}

	void FClassicMercedesFoe::LetShotGo(float Angle, bool bLoaded)
	{
		constexpr float Fast = 8.0f, FastLoaded = 12.0f;
		if (const std::optional<FPoint> At = MarkedPoint()) { Muzzle = *At; }
		Muzzle = {(Muzzle[0] - Place[0]) * Side, Muzzle[1] - Place[1]};
		auto Made = std::make_unique<FClassicMercedesShot>(World, Flags, *this, bLoaded);
		const float Goes = bLoaded ? FastLoaded : Fast;
		Made->Face(Side);
		Made->Place = {Side * Muzzle[0] + Place[0], Place[1] + Muzzle[1]};
		Made->Speed = {Cosf(Angle) * Side * Goes + Speed[0], Sinf(Angle) * Goes};
		Made->SetLevels(Made->LifeLevel(), StrengthLevel());
		World.AddTo(*this, std::move(Made));
		Flash.Turned = Angle * Side;
		Flash.Begins(bLoaded ? FlashOfLoaded : FlashOfShot);
		if (bLoaded) { ShakeView({0.0f, 8.0f, 8.0f, 0.9f, 20}); }
		Loaded = 0;
	}

	bool FClassicMercedesFoe::ShootCrouched(bool bLoaded)
	{
		constexpr float Lowest = -0x1.becde4p-2f, Highest = -0x1.226c3cp+0f;
		constexpr int32 HasLetGo = 3;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				Restart(ShotCrouched);
				LetShotGo(Between(Lowest, Highest), bLoaded);
			}
			if (KeyBegins(HasLetGo)) { EnterBeat(1); }
		}
		if (Beat() == 1) { bOver = AnimationOver(); }
		MoveBy(MercedesGoes);
		return bOver;
	}

	bool FClassicMercedesFoe::Shoot()
	{
		enum : uint8 { Aims, HasLetGo, Ends };
		constexpr int32 LetsGo = 1, IsPast = 3, IsPastLoaded = 6;
		constexpr float Level = 0x1.1df46ap-3f, DownLeast = 0x1.657186p-2f, DownMost = 0x1.0c1524p+0f;
		const bool bLoaded = LoadedAfter <= Loaded, bHovers = Posture == Hovers;
		if (Posture == Crouches) { return ShootCrouched(bLoaded); }
		const int32 Plain = bHovers ? ShotFromHover : ShotFromGround, WhenLoaded = bHovers ? LoadedFromHover : LoadedFromGround;
		bool bOver = false;
		if (Beat() == Aims)
		{
			if (BeatBegins()) { Restart(bLoaded ? WhenLoaded : Plain); }
			if ((Animation() == Plain && KeyBegins(IsPast)) || (Animation() == WhenLoaded && KeyBegins(IsPastLoaded))) { EnterBeat(HasLetGo); }
			if (KeyBegins(LetsGo))
			{
				LetShotGo(bHovers ? Between(DownLeast, DownMost) : Between(-Level, Level), bLoaded);
				if (bLoaded)
				{
					PushedBy(MercedesRecoils);
					if (bHovers) { LiftedBy(MercedesRecoils); }
				}
			}
		}
		if (Beat() == HasLetGo && AnimationOver()) { EnterBeat(Ends); }
		if (Beat() == Ends)
		{
			if (BeatBegins()) { Play(Presses(IsDown) ? ShotEndsDown : bHovers ? ShotEndsHovering : ShotEndsAloft); }
			else if (AnimationOver())
			{
				bOver = true;
				if (Presses(IsDown) && !bHovers) { Posture = Stands; }
			}
		}
		if (bHovers) { MovesHovering(); }
		else
		{
			if (!Presses(IsDown)) { GoBy(MercedesGoes); }
			MoveBy(MercedesGoes);
		}
		return bOver;
	}

	bool FClassicMercedesFoe::DrawIn()
	{
		enum : uint8 { Opens, Draws, Shuts };
		constexpr int32 IsOpen = 4;
		bool bOver = false;
		if (Beat() == Opens)
		{
			if (BeatBegins()) { Restart(DrawBegins); }
			if (IsOpen <= TrackKey()) { EnterBeat(Draws); }
		}
		if (Beat() == Draws)
		{
			if (AnimationOver()) { Play(Drawing); }
			if (Presses(StrikesElse)) { bDrawsPhozons = true; }
			else { EnterBeat(Shuts); }
		}
		if (Beat() == Shuts)
		{
			if (BeatBegins()) { Restart(DrawEnds); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(MercedesGoes);
		return bOver;
	}

	bool FClassicMercedesFoe::MendHerself()
	{
		constexpr int32 Kindles = 9, Bursts = 3;
		constexpr float Mends = 0.1f;
		const bool bOver = PlaysOut({MendBegins, MendDrinks, MendGlows, MendWaits, MendEnds});
		if (Animation() == MendBegins && KeyBegins(Kindles)) { Glow.Begins(GlowBegins); }
		if (Animation() == MendGlows && KeyBegins(Bursts)) { Glow.Begins(GlowBursts); }
		if (Animation() == MendEnds && KeyBegins(0))
		{
			Glow.bOn = false;
			MendShare(Mends);
		}
		Glow.At = MarkedPoint().value_or(Place);
		MoveBy(MercedesGoes);
		return bOver;
	}

	bool FClassicMercedesFoe::Stagger()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				FaceStriker();
				ThrowByBlow(0.7f, 0.15f, true, true, {0.3f, 0.05f});
				const bool bDown = Presses(IsDown);
				Restart(bDown ? Reeling : FliesBack);
				Posture = bDown ? Stands : Hovers;
				LosesHold();
			}
			else { bOver = AnimationOver(); }
		}
		if (!Presses(IsDown)) { Press(Aloft); }
		MoveBy(MercedesGoes);
		return bOver;
	}

	bool FClassicMercedesFoe::FlyOff()
	{
		enum : uint8 { Begun, Flies, Falls, Settles = 4, Rises };
		static constexpr int16 Falling[]{FliesBack, FliesBackOn, HitsGround, LandsThrown};
		constexpr int32 LiesFor = 60;
		if (Beat() == Begun && BeatBegins())
		{
			if (!Presses(IsDown)) { EnterBeat(Flies); }
			LosesHold();
		}
		if (Beat() == Flies && BeatBegins()) { ThrowByBlow(0.7f, 0.5f, false, true, {0.2f, 0.2f}); }
		if (Beat() < Settles)
		{
			if (Blown(Falling)) { EnterBeat(Settles); }
			else if (Beat() == Flies || Beat() == Falls) { Press(KeepsFlying); }
		}
		if (Beat() == Settles)
		{
			if (BeatBegins()) { Restart(LiesThere); }
			if (LiesFor <= BeatSteps())
			{
				EnterBeat(Rises);
				Posture = Stands;
			}
		}
		bool bOver = false;
		if (Beat() == Rises)
		{
			if (IsDead()) { SetState(StaysDead); }
			else if (BeatBegins()) { Restart(GetsUp); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(MercedesIsThrown);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicMercedesFoe(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicMercedesFoe>(World, Flags); }
}

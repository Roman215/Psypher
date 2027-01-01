#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWaves.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <numbers>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr FClassicArtFiles BugbearArt{"BUGBEAR.MBS", "BUGBEAR.FTX"};
		/** What a bugbear drains with is drawn over all. */
		constexpr uint8 LayerOverAll = 7;
	}

	/**
	 * A bugbear: it lurks in the ground until she is near, stretches itself out at her, spits flinges, and once she is far dives
	 * and comes up beside her. Hurt enough it drains her, until it is hurt much more or has her.
	 */
	class FClassicBugbear final : public FClassicFoe
	{
	public:
		/** How far it is with draining her: of all there are only one does at a time. */
		enum class EDrain : uint8 { No, DrawsNear, Drains };

		FClassicBugbear(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Bugbears[0])
		{
			constexpr uint8 LayerOfThem = 3;
			bNoShadow = true;
			bHidden = true;
			SetState(LurksUntilNear);
			ShadeIcon(IconShade);
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetLayer(LayerOfThem);
		}

		/** The one that drains her (none: null). */
		static FClassicBugbear* DrainingIn(const FClassicWorld& World)
		{
			for (FClassicBugbear* const Each : AllIn(World))
			{
				if (Each->Drain != EDrain::No) { return Each; }
			}
			return nullptr;
		}

		EDrain Drain = EDrain::No;

	private:
		enum EDoes : uint8 { LooksWhatToDo = 2, LurksUntilNear, LurksAwhile = 5, Walks, Dives, Stretches, Turns, Spits, DrainsHer, Dies };
		/** The parts of what it does: after each move it looks about, and then chooses. */
		enum EPart : uint8 { FacesHer, Chooses, Reaches, HasReached, SpitsNow, HasSpat, DrainsNow, HasDrained, DivesNow, HasDived, LooksAbout };
		enum EShows : int32
		{
			Idles, TurnsAbout, ReachesOut, Breath, IsDying = 5, SpitBegins, SpitEnds, IsFrozen, DrainBegins, DrainEnds, ComesUp = 0x10, Sinks,
		};
		/** What it can only do again after a time. */
		enum EAgain : std::size_t { Stretch, Spit, Draining, Dive, HowMany };
		static constexpr std::array<int32, HowMany> AgainAfter{180, 900, 1800, 300};
		static constexpr FColour IconShade{64.0f / 255.0f, 64.0f / 255.0f, 64.0f / 255.0f, 1.0f};

		static std::vector<FClassicBugbear*> AllIn(const FClassicWorld& World);

		bool Carry(uint8 Number) override;
		void Choose() override { SetState(LooksWhatToDo); }
		void Reflect() override
		{
			bAway = false;
			Stance.bPassesThrough = true;
			++Ticks;
		}
		void Struck(FClassicCharacter* By) override;
		void ShowsFrozen() override { Play(IsFrozen); }
		void Do() override;

		void WaitsWith(EAgain Which, float Share = 1.0f) { From[Which] = Ticks + TruncateToInt32(static_cast<float>(AgainAfter[Which]) * Share); }
		bool Can(EAgain Which) const;
		/** Any of the others is so near that it would be in its way. */
		bool IsCrowded() const;

		bool DoesSomething();
		bool Lurk(bool bUntilNear);
		/** Beside her, where none of the others is. */
		void PicksPlace();
		bool Walk();
		bool DiveDown();
		bool StretchOut();
		bool TurnRound();
		bool SpitThem();
		bool DrainHer();
		bool Die();

		std::array<int32, HowMany> From = AgainAfter;
		int32 Ticks = 0;
		int32 LurksFor = 0;
		/** How often it can still drain her, and what was left of its life as it began. */
		int32 DrainsLeft = 2;
		float DrainBegan = 0.0f;
		/** Below the ground it is not there for the others. */
		bool bAway = false;
		/** What sends the flinges it spits. */
		FClassicGenerator* Spitting = nullptr;
	};

	/** What a bugbear drains her with: none of it is anything to strike or to be struck. */
	class FClassicBugbearsOwn : public FClassicFoe
	{
	protected:
		FClassicBugbearsOwn(FClassicWorld& World, const FClassicFlags& Flags, uint8 First) : FClassicFoe(World, Flags, ItsKind)
		{
			bNoShadow = true;
			ShadeIcon({1.0f, 1.0f, 1.0f, 0.0f});
			SetState(First);
		}

		void Begin(int32 Shows, float Seen)
		{
			SetLayer(LayerOverAll);
			Restart(Shows);
			Fade = Seen;
		}
		/** More to be seen of it; true once it is all there. */
		bool FadeIn(float By)
		{
			Fade = std::min(1.0f, Fade + By);
			return 1.0f <= Fade;
		}
		FClassicBugbear* WhoDrains(FClassicBugbear::EDrain How) const
		{
			FClassicBugbear* const Who = FClassicBugbear::DrainingIn(World);
			return Who != nullptr && Who->Drain == How ? Who : nullptr;
		}

	private:
		static constexpr FClassicFoeKind ItsKind{0, {100, 100, 10, 60, 13, 0}, BugbearArt};
	};

	/** A drop of what it drains: it flies in a curve to the bugbear. */
	class FClassicBugbearDrop final : public FClassicBugbearsOwn
	{
	public:
		FClassicBugbearDrop(FClassicWorld& World, const FClassicFlags& Flags) : FClassicBugbearsOwn(World, Flags, FliesToIt) { bLeavesArea = bHidesLife = true; }

	private:
		static constexpr uint8 FliesToIt = 0x0F;

		bool Carry(uint8 Number) override;
		/** On its way to the middle of the bugbear; false once it is there, or cannot be. */
		bool GoesOn();
	};

	/** The hold it has of her: drops come off her, and at its end it strikes her. */
	class FClassicBugbearHold final : public FClassicBugbearsOwn
	{
	public:
		FClassicBugbearHold(FClassicWorld& World, const FClassicFlags& Flags) : FClassicBugbearsOwn(World, Flags, Holds) {}

	private:
		static constexpr uint8 Holds = 0x0E;

		bool Carry(uint8 Number) override;
		bool KeepsHold();
	};

	/** The circle that opens about the bugbear before it drains her. */
	class FClassicBugbearCircle final : public FClassicBugbearsOwn
	{
	public:
		FClassicBugbearCircle(FClassicWorld& World, const FClassicFlags& Flags, const FClassicFoe& InOf)
			: FClassicBugbearsOwn(World, Flags, Opens), Of(InOf), IsThere(InOf.Presence())
		{
		}

	private:
		static constexpr uint8 Opens = 0x0D;

		bool Carry(uint8 Number) override;

		const FClassicFoe& Of;
		std::weak_ptr<const void> IsThere;
	};

	std::vector<FClassicBugbear*> FClassicBugbear::AllIn(const FClassicWorld& World)
	{
		std::vector<FClassicBugbear*> There;
		for (const auto& Actor : World.Listed())
		{
			const FClassicCharacter* Each = Actor->AsCharacter();
			const FClassicFoe* Foe = Each != nullptr ? Each->AsFoe() : nullptr;
			if (Foe != nullptr && !Foe->bGone && Foe->Kind() == ClassicFoeKinds::Bugbear) { There.push_back(static_cast<FClassicBugbear*>(Actor)); }
		}
		return There;
	}

	void FClassicBugbear::Do()
	{
		if (Spitting == nullptr)
		{
			FClassicSending Spat;
			Spat.Kind = ClassicFoeKinds::Flinge;
			Spat.Variants = {1, 0};
			Spat.All = -1;
			Spat.Lot = 3;
			Spat.AtOnce = 5;
			Spat.Each = 10;
			Spat.bFirstWaits = Spat.bOnlyWhenTold = true;
			Spat.Strewn = {30, 30};
			Spat.Shapes = {{FClassicShape::EForm::About, {3.0f, 4.0f}, true}, {FClassicShape::EForm::Same, {8.0f, -1.0f}, true}};
			Spitting = static_cast<FClassicGenerator*>(&World.AddTo(*this, std::make_unique<FClassicGenerator>(World, Flags, Spat)));
		}
		FClassicFoe::Do();
	}

	void FClassicBugbear::Struck(FClassicCharacter* By)
	{
		constexpr float LetsGoAfter = 0.2f;
		constexpr int32 Stays = -1;
		Hurt(By, Stays, Drain != EDrain::No ? Stays : Dives);
		if (Life() < 1) { SetState(Dies); }
		if (Drain != EDrain::No && (Life() < 1 || ShareOfLife() < DrainBegan - LetsGoAfter)) { Drain = EDrain::No; }
	}

	bool FClassicBugbear::Carry(uint8 Number)
	{
		switch (Number)
		{
			case LooksWhatToDo: return DoesSomething();
			case LurksUntilNear: return Lurk(true);
			case LurksAwhile: return Lurk(false);
			case Walks: return Walk();
			case Dives: return DiveDown();
			case Stretches: return StretchOut();
			case Turns: return TurnRound();
			case Spits: return SpitThem();
			case DrainsHer: return DrainHer();
			case Dies: return Die();
			default: return false;
		}
	}

	bool FClassicBugbear::IsCrowded() const
	{
		constexpr float Close = 100.0f;
		return std::ranges::any_of(AllIn(World), [&](const FClassicBugbear* Each)
		{
			if (Each == this || Each->Life() < 1 || Each->bAway) { return false; }
			const float X = NearerX(Each->Place[0]);
			return Place[0] - Close < X && X < Place[0] + Close;
		});
	}

	bool FClassicBugbear::Can(EAgain Which) const
	{
		if (Ticks < From[Which]) { return false; }
		switch (Which)
		{
			case Stretch:
			{
				constexpr float Reaches = 100.0f, Behind = 75.0f, ReachesUp = 300.0f, Over = -100.0f;
				return IsWithin(Reaches, Behind) || (IsWithin(ReachesUp, Reaches) && Her()->Place[1] - Her()->Ground < Over);
			}
			case Spit: return IsWithin(800.0f, 100.0f);
			case Draining:
			{
				// The more it has drained her, the less must be left of its life.
				static constexpr std::array<float, 2> AtMost{0.4f, 0.7f};
				return DrainingIn(World) == nullptr && DrainsLeft != 0 && ShareOfLife() <= AtMost[static_cast<std::size_t>(DrainsLeft) - 1];
			}
			case Dive: return Drain == EDrain::No && (!IsWithin(1000.0f, 300.0f) || IsCrowded());
			default: return false;
		}
	}

	bool FClassicBugbear::DoesSomething()
	{
		static constexpr uint8 Moves[] = {Turns, 0, Stretches, 0, Spits, 0, DrainsHer, 0, Dives, 0, Walks};
		TurnsToHer(FacesHer);
		if (Part() == Chooses)
		{
			Enter(Can(Draining) ? DrainsNow : Can(Dive) ? DivesNow : Can(Stretch) ? Reaches : Can(Spit) ? SpitsNow : LooksAbout);
		}
		if (Part() == HasReached || Part() == HasSpat) { Enter(LooksAbout); }
		if (Part() == HasDrained || Part() == HasDived) { return true; }
		if (Part() == LooksAbout)
		{
			constexpr int32 WalksFor = 0xB3, LooksEvery = 5;
			if (Begins()) { Hold(WayAhead()); }
			if (FClassicFoe::Holds())
			{
				if (Steps() % LooksEvery == 0 && (Can(Stretch) || Can(Dive)))
				{
					Enter(Chooses);
					return false;
				}
				if (WalksFor < Steps() || SideOf(HerX()) * Side < 0.0f) { Hold(0); }
			}
		}
		return Row(Moves);
	}

	bool FClassicBugbear::Lurk(bool bUntilNear)
	{
		enum : uint8 { Waits, ComesNow = 2 };
		MoveBy(BugbearMoves);
		Stance.bUntouched = Stance.bHarmless = true;
		if (Beat() == Waits)
		{
			constexpr float Shortest = 150.0f, Longest = 300.0f, Near = 300.0f;
			if (BeatBegins())
			{
				bHidden = true;
				ShadeIcon({IconShade[0], IconShade[1], IconShade[2], 0.0f});
				LurksFor = TruncateToInt32(Between(Shortest, Longest));
			}
			if (bUntilNear ? !IsWithin(Near, Near) : BeatSteps() < LurksFor)
			{
				bAway = true;
				return false;
			}
			if (!bUntilNear) { PicksPlace(); }
			EnterBeat(ComesNow);
		}
		if (BeatBegins())
		{
			bHidden = false;
			ShadeIcon(IconShade);
			Play(ComesUp);
			Face(SideOf(HerX()));
		}
		if (!AnimationOver()) { return false; }
		WaitsWith(Dive);
		return true;
	}

	void FClassicBugbear::PicksPlace()
	{
		constexpr float Beside = 500.0f, Apart = 400.0f;
		const std::vector<FClassicBugbear*> There = AllIn(World);
		float Off = Beside;
		if (There.size() < 2) { Off = (Draw() & 1) != 0 ? -Beside : Beside; }
		else if (Her() != nullptr)
		{
			float Left = Beside, Right = Beside;
			for (const FClassicBugbear* const Each : There)
			{
				if (Each == this || Each->Life() < 1 || Each->bAway) { continue; }
				float& So = Her()->SideOf(Each->Place[0]) < 0.0f ? Left : Right;
				const float Its = Each->OffTo(HerX());
				if (Its - Apart < So && So < Its + Apart) { So = Its + Apart; }
			}
			Off = Left < Right ? -Left : Right;
		}
		Place[0] = Off + HerX();
		// The game asks for the ground so far from the area's beginning, not from her.
		Place[1] = World.Floors.At(World.Within(Off)).value_or(0.0f);
	}

	bool FClassicBugbear::Walk()
	{
		constexpr int32 Breathes = 5, KeyTrack = 1;
		constexpr uint8 LayerOfBreath = 4;
		Stance.bHarmless = true;
		if (Animation() != Idles) { Restart(Idles); }
		else if (BeatBegins() && AnimationOver()) { return false; }
		bool bOver = AnimationOver();
		if (Presses(WayAhead()))
		{
			GoBy(BugbearMoves);
			bOver = false;
		}
		if (!IsOutOfSight() && KeyBegins(Breathes, KeyTrack))
		{
			FClassicEffect& Its = World.Effects.emplace_back();
			Its.Picture.Use(World.FindArt(BugbearArt));
			Its.Picture.Set(Breath);
			Its.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + LayerOfBreath);
			Its.Place = Place;
			Its.bMirrored = Side < 0.0f;
		}
		MoveBy(BugbearMoves);
		return bOver;
	}

	bool FClassicBugbear::DiveDown()
	{
		constexpr float FarOff = 1000.0f;
		MoveBy(BugbearMoves);
		const bool bOver = PlaysOut({Sinks});
		Stance.bUntouched = Stance.bHarmless = true;
		if (bOver || (IsOutOfSight() && !IsWithin(FarOff, FarOff))) { SetState(LurksAwhile); }
		bAway = true;
		return bOver;
	}

	bool FClassicBugbear::StretchOut()
	{
		constexpr int32 GoesUntil = 0x10;
		constexpr float IdlesFrom = 50.0f;
		StrikeWith(BugbearStretch[0]);
		MoveBy(BugbearMoves);
		if (BeatBegins()) { Play(ReachesOut); }
		if (TrackKey() < GoesUntil && Presses(WayAhead())) { GoBy(BugbearMoves); }
		if (!AnimationOver()) { return false; }
		ChangeAnimation(Idles, IdlesFrom);
		WaitsWith(Stretch);
		return true;
	}

	bool FClassicBugbear::TurnRound()
	{
		enum : uint8 { Begun, StandsUp, GoesRound, IsRound };
		constexpr int32 TurnsFrom = 19, TurnsTill = 49;
		constexpr float IdlesFrom = 45.0f;
		Stance.bHarmless = true;
		MoveBy(BugbearMoves);
		if (Beat() == Begun && BeatBegins())
		{
			if (!PressesBack()) { return true; }
			EnterBeat(StandsUp);
		}
		if (Beat() == StandsUp)
		{
			if (Animation() != Idles) { Restart(Idles); }
			else if (TurnsFrom <= TrackKey() && TrackKey() < TurnsTill) { EnterBeat(GoesRound); }
		}
		if (Beat() == GoesRound)
		{
			if (BeatBegins()) { TurnsTo(-Side, TurnsAbout); }
			if (AnimationOver()) { EnterBeat(IsRound); }
		}
		if (Beat() != IsRound) { return false; }
		ChangeAnimation(Idles, IdlesFrom);
		return true;
	}

	bool FClassicBugbear::SpitThem()
	{
		enum : uint8 { Begun, GetsReady, OpensMouth, LetsThemOut, ShutsMouth };
		constexpr int32 LetsGo = 10;
		constexpr float Ahead = 40.0f, Up = -270.0f, Least = 0.3f, More = 0.7f;
		Stance.bHarmless = true;
		if (Beat() == Begun)
		{
			if (!Spitting->IsDue()) { return true; }
			EnterBeat(GetsReady);
		}
		if (Beat() == GetsReady && AnimationOver())
		{
			EnterBeat(OpensMouth);
			Play(SpitBegins);
		}
		if (Beat() == OpensMouth && KeyBegins(LetsGo))
		{
			Spitting->Place = {Side * Ahead + Place[0], Place[1] + Up};
			Spitting->Face(Side);
			Spitting->SendLot();
			EnterBeat(LetsThemOut);
		}
		if (Beat() == LetsThemOut && AnimationOver() && !Spitting->IsSending())
		{
			EnterBeat(ShutsMouth);
			Play(SpitEnds);
		}
		const bool bOver = Beat() == ShutsMouth && AnimationOver();
		if (bOver) { WaitsWith(Spit, ShareOfLife() * More + Least); }
		MoveBy(BugbearMoves);
		return bOver;
	}

	bool FClassicBugbear::DrainHer()
	{
		enum : uint8 { GetsReady, OpensMouth, DrawsNear, ShutsMouth };
		constexpr int32 IsOpen = 4, KeyTrack = 1;
		Stance.bHarmless = true;
		if (Beat() == GetsReady)
		{
			if (BeatBegins() && DrainsLeft != 0) { --DrainsLeft; }
			if (AnimationOver()) { EnterBeat(OpensMouth); }
		}
		if (Beat() == OpensMouth)
		{
			if (BeatBegins())
			{
				Drain = EDrain::DrawsNear;
				DrainBegan = ShareOfLife();
				Restart(DrainBegins);
				World.Add(std::make_unique<FClassicBugbearCircle>(World, Flags, *this));
			}
			if (KeyBegins(IsOpen, KeyTrack)) { EnterBeat(DrawsNear); }
		}
		if (Beat() == DrawsNear)
		{
			const FClassicBugbear* const Who = DrainingIn(World);
			if (Who == nullptr || Who->Drain != EDrain::DrawsNear) { EnterBeat(ShutsMouth); }
		}
		bool bOver = false;
		if (Beat() == ShutsMouth)
		{
			if (BeatBegins()) { Restart(DrainEnds); }
			bOver = AnimationOver();
			if (bOver) { WaitsWith(Draining); }
		}
		MoveBy(BugbearMoves);
		return bOver;
	}

	bool FClassicBugbear::Die()
	{
		constexpr int32 Phozons = 15, Surely = 13;
		Stance.bUntouched = Stance.bHarmless = true;
		MoveBy(BugbearMoves);
		if (!PlaysOut({IsDying})) { return false; }
		LetPhozonsGo(Phozons, Surely, Place);
		bGone = true;
		return true;
	}

	bool FClassicBugbearCircle::Carry(uint8)
	{
		enum : uint8 { Comes, Stays, Goes };
		constexpr float Each = 1.0f / 60.0f;
		constexpr int32 StaysFor = 0xB3, Shows = 0x0B;
		if (!IsThere.expired())
		{
			Place = Of.Place;
			Face(Of.Side);
		}
		if (Beat() == Comes)
		{
			if (BeatBegins()) { Begin(Shows, 0.0f); }
			if (FadeIn(Each)) { EnterBeat(Stays); }
		}
		if (Beat() == Stays && StaysFor < BeatSteps())
		{
			EnterBeat(Goes);
			World.Add(std::make_unique<FClassicBugbearHold>(World, Flags));
		}
		if (Beat() != Goes)
		{
			if (WhoDrains(FClassicBugbear::EDrain::DrawsNear) != nullptr) { return false; }
			EnterBeat(Goes);
		}
		bGone = FadeAway(Each);
		return bGone;
	}

	bool FClassicBugbearHold::Carry(uint8)
	{
		enum : uint8 { Comes, KeepsHer, Goes };
		constexpr float Each = 1.0f / 120.0f;
		constexpr int32 Shows = 0x0E;
		StrikeWith(BugbearHold[0]);
		if (Her() != nullptr)
		{
			constexpr int32 Cornelius = 0x16, Mercedes = 0x1F;
			const int32 Who = Her()->Character();
			Place = {Her()->Place[0], Her()->Place[1] - (Who == Cornelius ? 50.0f : Who == Mercedes ? 70.0f : 80.0f)};
		}
		if (Beat() == Comes)
		{
			if (BeatBegins())
			{
				Begin(Shows, 0.0f);
				if (FClassicBugbear* const Who = WhoDrains(FClassicBugbear::EDrain::DrawsNear)) { Who->Drain = FClassicBugbear::EDrain::Drains; }
			}
			if (FadeIn(Each)) { EnterBeat(KeepsHer); }
		}
		if (Beat() == KeepsHer)
		{
			if (KeepsHold()) { return false; }
			EnterBeat(Goes);
		}
		if (Beat() != Goes) { return false; }
		FClassicBugbear* const Who = WhoDrains(FClassicBugbear::EDrain::Drains);
		if (BeatBegins() && Who != nullptr && Her() != nullptr) { StrikeAtOnce(BugbearHold[0], *Her(), false); }
		if (!FadeAway(Each)) { return false; }
		if (Who != nullptr) { Who->Drain = FClassicBugbear::EDrain::No; }
		bGone = true;
		return true;
	}

	bool FClassicBugbearHold::KeepsHold()
	{
		constexpr int32 HoldsFor = 780;
		constexpr std::array<int32, 6> LetsDropsGo{0, 180, 360, 600, 630, 660};
		constexpr float Lowest = -240.0f, Highest = 60.0f, Degree = 0.017453292f, Across = 3.0f, Down = 1.5f;
		if (HoldsFor <= BeatSteps() || WhoDrains(FClassicBugbear::EDrain::Drains) == nullptr) { return false; }
		if (std::ranges::find(LetsDropsGo, static_cast<int32>(BeatSteps())) == LetsDropsGo.end()) { return true; }
		FClassicActor& Drop = World.Add(std::make_unique<FClassicBugbearDrop>(World, Flags));
		Drop.Place = Place;
		const float Way = Between(Lowest, Highest) * Degree;
		Drop.Speed = {Cosf(Way) * Across, Sinf(Way) * Down};
		return true;
	}

	bool FClassicBugbearDrop::GoesOn()
	{
		constexpr int32 FliesFor = 300;
		constexpr float There = 50.0f, TurnsBy = 0.031415924f, Faster = 0.1f, NoLength = 1.1920929e-07f;
		const FClassicBugbear* const Who = WhoDrains(FClassicBugbear::EDrain::Drains);
		if (FliesFor <= BeatSteps() || Who == nullptr) { return false; }
		const std::optional<FPoint> At = Who->MiddleOfBoxes(ClassicBox::Body);
		if (!At)
		{
			TurnToFlight();
			return true;
		}
		const float Across = Place[0] - (*At)[0], Down = Place[1] - (*At)[1];
		if (std::sqrt(Across * Across + Down * Down) <= There) { return false; }
		if (std::fabs(TurnsFlightTo(*At, TurnsBy)) < TurnsBy)
		{
			const float Fast = std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]);
			const float Share = Fast < NoLength ? 0.0f : (Fast + Faster) / Fast;
			Speed = {Speed[0] * Share, Speed[1] * Share};
		}
		return true;
	}

	bool FClassicBugbearDrop::Carry(uint8)
	{
		enum : uint8 { Comes, Flies, Bursts };
		enum EShows : int32 { IsFlying = 0x0C, IsBursting };
		Stance.bPassesThrough = bGroundless = true;
		if (Beat() == Comes)
		{
			if (BeatBegins()) { Begin(IsFlying, 1.0f); }
			EnterBeat(Flies);
		}
		if (Beat() == Flies)
		{
			if (GoesOn()) { return false; }
			EnterBeat(Bursts);
		}
		if (BeatBegins())
		{
			Restart(IsBursting);
			Rest();
		}
		if (!AnimationOver()) { return false; }
		bGone = true;
		return true;
	}

	std::unique_ptr<FClassicFoe> MakeClassicBugbear(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicBugbear>(World, Flags); }
}

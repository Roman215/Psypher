#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <utility>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		/** What a wraith strikes with, in the order it is written down. */
		enum EWraithBlow : uint8
		{
			OfParry, OfComingAfter, OfClaw, OfClawsWake, OfSweep, OfWhirl, OfHands, OfGrasp, OfGraspNext, OfGraspThen, OfGraspLast, OfGraspAfter, OfShot,
			OfSpitting,
		};
		constexpr FClassicArtFiles WraithArt{"WRAITH.MBS", "WRAITH.FTX"}, AttackerArt{"WRAITH_ATTACKER.MBS", "WRAITH.FTX"};

		/** What it goes by of whom it is after: how low its shot flies, and how long its hands wait for them. */
		struct FForHer
		{
			int32 Whose;
			float Lower;
			int32 Waits;
		};
		constexpr FForHer ForHer[]{{6, 46.0f, 50}, {0x16, 44.0f, 35}, {0x1F, 18.0f, 100}, {0x37, 13.0f, 60}, {0x42, 6.0f, 75}};

		FForHer GoesBy(const FClassicCharacter* Her)
		{
			const auto Found = Her == nullptr ? std::ranges::end(ForHer) : std::ranges::find(ForHer, Her->Character(), &FForHer::Whose);
			return Found == std::ranges::end(ForHer) ? FForHer{} : *Found;
		}
	}

	class FClassicWraith;

	/** What a wraith strikes with beside its body: what its claws leave behind, the half of a sweep that lies before it, its hands about her, and its shot. */
	class FClassicWraithPart final : public FClassicFoe
	{
	public:
		enum EIs : uint8 { Wake, FrontHalf, HandsBehind, HandsBefore, Nothing, Shot };

		FClassicWraithPart(FClassicWorld& World, const FClassicFlags& Flags, FClassicWraith& InOf, EIs Is, uint8 InLayer, bool bAttackers)
			: FClassicFoe(World, Flags, bAttackers ? AttackersKind : ItsKind), Of(InOf)
		{
			// Its art looks left.
			bOtherWay = bNoShadow = true;
			if (Is == Shot) { Press(SlowsAloft); }
			SetState(Is);
			SetLayer(InLayer);
		}

		bool AreHands() const { return State() == HandsBehind || State() == HandsBefore; }
		/** The hands close, and are gone. */
		void Closes() { EnterBeat(1); }
		using FClassicFoe::StandStillFor;

	private:
		static constexpr FClassicFoeKind ItsKind{0, {100, 100, 10, 60, 13, 0}, WraithArt}, AttackersKind{0, {100, 100, 10, 60, 13, 0}, AttackerArt};
		enum EShows : int16 { WakeShows = 0x0F, FrontShows = 0x11, HandsOpen = 0x15, HandsClose = 0x17, HandsCloseBefore = 0x19, ShotFlies = 0x1E };

		void Reflect() override { Stance.bHeavy = bGroundless = true; }
		bool Carry(uint8 Number) override;
		void Choose() override {}
		void HasMet(FClassicCharacter& Whom) override;

		void Leaves();
		void Fly();
		/** So much under where it is let go it flies, by who she is. */
		float LowerForHer() const;

		FClassicWraith& Of;
	};

	/**
	 * The wraith: it drifts about her and warps to her, claws, sweeps, whirls over the ground, has its hands come up about her from
	 * the ground, or lets a shot go; and as it stands it parries a blow and is gone.
	 */
	class FClassicWraith final : public FClassicFoe
	{
	public:
		FClassicWraith(FClassicWorld& World, const FClassicFlags& Flags, int32 InVariant)
			: FClassicFoe(World, Flags, Wraiths[InVariant == HandsOnlyBehind || InVariant == HandsOnlyBefore ? 1 : 0]), Variant(InVariant)
		{
			constexpr uint8 LayerOfThem = 3;
			// Its art looks left.
			bOtherWay = bNoShadow = true;
			if (!IsAttacker()) { Play(Hovering); }
			SetState(Comes);
			SetLayer(LayerOfThem);
			Press(FallsDown | SlowsDown | SlowsAloft);
			if (IsAttacker()) { SetState(Grasps); }
		}

		/** All of it stands still for as long as one part of it does. */
		void AllStopFor(int32 Long);
		/** Whom its sweep has met with one half, the other has met too. */
		void SweepHasMet(const FClassicWraithPart& With, const FClassicCharacter& Whom)
		{
			if (With.Skill() == &WraithBlows[OfSweep] && Skill() == With.Skill()) { CountAsMet(Whom); }
		}
		void IsWithout(const FClassicWraithPart& Gone)
		{
			for (FClassicWraithPart*& Each : Halves)
			{
				if (Each == &Gone) { Each = nullptr; }
			}
		}

	private:
		/** A wraith's own; and what is sent of one: its hands behind her, or before her. */
		enum EVariant : int32 { Whole, HandsOnlyBehind = 2, HandsOnlyBefore };
		enum EMove : uint8 { FightsHer, Comes, Stays, Turns, Warps, Sweeps, Whirls, SpitsShot, Claws, Grasps, IsStruck, Parries };
		enum EPart : uint8
		{
			Decides, WarpsOnce, WarpsAgain, FacesHer, RestsFirst, DecidesHow, ComesToWhirl, WhirlsNow, HasWhirled, ComesToSweep, SweepsNow, HasSwept,
			ComesToClaw, ClawsNow, HasClawed, WaitsToSpit, FacesToSpit, SpitsNow, HasSpat, GrowsWild, GraspsNow, HasGrasped, RestsOrNot, StandsToParry, BacksOff,
		};
		enum EShows : int16
		{
			Coming = 0x01, Hovering, Watching, Parrying, ComesOutBehind, WarpsIn, WarpsOut, Turning, Falling, IsFrozen, GettingUp, Dying, Clawing = 0x0E, Sweeping = 0x10,
			WhirlBegins = 0x12, Whirling, HandsGoDown, HandsComeBack = 0x18, Spitting = 0x1D,
		};
		static constexpr FZone CloseBy{-230.0f, -400.0f, 300.0f, 100.0f}, AboutIt{-500.0f, -250.0f, 630.0f, 100.0f}, Ahead{0.0f, -400.0f, 300.0f, 100.0f};

		bool IsAttacker() const { return Variant == HandsOnlyBehind || Variant == HandsOnlyBefore; }
		void Reflect() override
		{
			Stance.bHeavy = true;
			if (IsAttacker()) { Stance.bUnhurt = true; }
		}
		void Choose() override { SetState(FightsHer); }
		bool Carry(uint8 Number) override;
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter& Whom) override;
		void ShowsFrozen() override { Play(IsFrozen); }
		/** So long at first, and as long again and again while she is not right before it. */
		int32 RestsFor() override;

		/** The next part of its plan, with nothing pressed for the last one. */
		void GoesOnTo(uint8 Number)
		{
			Enter(Number);
			Release(~static_cast<uint32>(Lasting));
		}
		bool FightHer();
		void Decide();
		void WarpAbout();
		void DecideHow();
		/** It hovers for a while, up to her where it is to strike; true once that is over. */
		bool ComesUp(bool bToHer);
		bool BackOff();

		/** It watches, and sees a blow coming then. */
		bool SeesBlows() const;
		bool Stay();
		bool Warp();
		bool Sweep();
		bool Whirl();
		bool SpitShot();
		bool Claw();
		bool Grasp();
		bool BeStruck();
		bool Parry();

		/** There from one step to the next, on the ground, looking at her. */
		void AppearsAt(float X);
		/** So long its hands stay open about her, by who she is. */
		int32 HandsLastFor() const;
		void AppearsNearHer();
		FClassicWraithPart& LetsOut(FClassicWraithPart::EIs Is, uint8 InLayer, bool bKept);

		int32 Variant;
		std::array<FClassicWraithPart*, 2> Halves{};
		/** How long it has to go on whirling; how often it still grows wild; and how often it was struck of late. */
		int32 WhirlsFor = 0, WildYet = 2, StruckOften = 0;
	};

	bool FClassicWraithPart::Carry(uint8 Number)
	{
		switch (Number)
		{
			case Wake:
			case FrontHalf:
				if (Beat() == 0)
				{
					if (BeatBegins()) { Restart(Number == Wake ? WakeShows : FrontShows); }
					else if (AnimationOver()) { Leaves(); }
				}
				StrikeWith(WraithBlows[Number == Wake ? OfClawsWake : OfSweep]);
				return false;
			case HandsBehind:
			case HandsBefore:
			{
				const int32 Before = Number == HandsBefore ? 1 : 0;
				if (Beat() == 0 && BeatBegins()) { Restart(HandsOpen + Before); }
				if (Beat() == 1)
				{
					if (BeatBegins()) { Restart(Before == 1 ? HandsCloseBefore : HandsClose); }
					else if (AnimationOver()) { Leaves(); }
				}
				StrikeWith(WraithBlows[OfHands]);
				return false;
			}
			case Shot: Fly(); return false;
			default: return false;
		}
	}

	void FClassicWraithPart::Leaves()
	{
		Of.IsWithout(*this);
		LeaveAtOnce(0, 0);
	}

	float FClassicWraithPart::LowerForHer() const
	{
		return GoesBy(Her()).Lower;
	}

	void FClassicWraithPart::Fly()
	{
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				Restart(ShotFlies);
				Goal = {Place[0], Place[1] + LowerForHer()};
			}
			constexpr int32 LastsFor = 600;
			constexpr float Fades = 0x1.111112p-7f;
			if (LastsFor <= BeatSteps())
			{
				Stance.bHarmless = true;
				if (FadeAway(Fades)) { LeaveAtOnce(0, 0); }
			}
			if (1 < TrackKey())
			{
				Push(WraithShotGoes.Gain, WraithShotGoes.Most);
				const float Fast = std::fabs(Speed[1]);
				const float Brakes = Fast * (Fast / std::fabs(WraithShotGoes.Hovers) - 1.0f) * 0.5f;
				if (Brakes + Place[1] < Goal[1]) { Lift(WraithShotGoes.Lifts, WraithShotGoes.MostLift); }
			}
		}
		StrikeWith(WraithBlows[OfShot]);
		MoveBy(WraithShotGoes);
	}

	void FClassicWraithPart::HasMet(FClassicCharacter& Whom)
	{
		Of.AllStopFor(StandsStill());
		Of.SweepHasMet(*this, Whom);
	}

	void FClassicWraith::AllStopFor(int32 Long)
	{
		StandStillFor(Long);
		for (FClassicWraithPart* const Each : Halves)
		{
			if (Each != nullptr) { Each->StandStillFor(Long); }
		}
	}

	void FClassicWraith::HasMet(FClassicCharacter& Whom)
	{
		AllStopFor(StandsStill());
		if (Skill() != &WraithBlows[OfSweep]) { return; }
		for (FClassicWraithPart* const Each : Halves)
		{
			if (Each != nullptr && Each->Skill() == Skill()) { Each->CountAsMet(Whom); }
		}
	}

	bool FClassicWraith::SeesBlows() const
	{
		constexpr int32 SeesFrom = 0x46, SeesUntil = 0x5E;
		return Animation() == Watching && SeesFrom <= TrackKey() && TrackKey() < SeesUntil;
	}

	void FClassicWraith::Struck(FClassicCharacter* By)
	{
		if (!SeesBlows())
		{
			Hurt(By, NoState, IsStruck);
			// It rests the less for it, and keeps the more from her.
			if (By != nullptr && By->Skill() != nullptr) { Until = std::max(Until - By->Skill()->Shock, 0); }
			++StruckOften;
			return;
		}
		AllStopFor(0);
		LoseLife(By, IsStruck);
		if (0 < Life()) { SetState(Parries); }
	}

	int32 FClassicWraith::RestsFor()
	{
		constexpr float Least = 20.0f, Most = 60.0f;
		int32 Long = TruncateToInt32(Between(Least, Most));
		for (const FZone* const Each : {&CloseBy, &AboutIt})
		{
			if (!HasHerIn(*Each)) { Long = TruncateToInt32(static_cast<float>(Long) + Between(Least, Most)); }
		}
		return Long;
	}

	bool FClassicWraith::Carry(uint8 Number)
	{
		switch (Number)
		{
			case FightsHer: return FightHer();
			case Comes:
				if (Beat() != 0) { return false; }
				if (!BeatBegins()) { return AnimationOver(); }
				Restart(Coming);
				return false;
			case Stays: return Stay();
			case Turns:
			{
				const bool bOver = TurnsAbout(Turning);
				MoveBy(WraithGoes);
				return bOver;
			}
			case Warps: return Warp();
			case Sweeps: return Sweep();
			case Whirls: return Whirl();
			case SpitsShot: return SpitShot();
			case Claws: return Claw();
			case Grasps: return Grasp();
			case IsStruck: return BeStruck();
			case Parries: return Parry();
			default: return false;
		}
	}

	void FClassicWraith::Decide()
	{
		constexpr float Near = 200.0f;
		constexpr int32 NearWeighs = 8;
		StruckOften = TruncateToInt32(static_cast<float>(StruckOften) * 0.2f);
		const float Off = OffHer();
		const int32 Warily = StruckOften / 2 + (Near <= Off ? TruncateToInt32(Off / Near + 1.0f) : NearWeighs);
		static constexpr uint8 Goes[]{WarpsOnce, FacesHer, DecidesHow, StandsToParry};
		Enter(Goes[Pick({Warily, 5, 2, StruckOften + 1})]);
	}

	void FClassicWraith::WarpAbout()
	{
		if (Part() == WarpsOnce)
		{
			if (Begins())
			{
				Hold(Pick({1, 1}) == 1 ? GoesRight : GoesLeft);
				const std::size_t Which = Pick({3, 6, 8});
				if (Which != 1) { HoldToo(Which == 0 ? GoesDown : GoesUp); }
			}
			if (Carry(Warps))
			{
				if (Pick({3, 1}) == 1) { Enter(WarpsAgain); }
				else
				{
					Enter(FacesHer);
					Hold(0);
				}
				Release(~static_cast<uint32>(Lasting));
			}
		}
		if (Part() != WarpsAgain) { return; }
		if (Begins())
		{
			const uint32 Across = Presses() & AnyWay;
			if (Across == GoesLeft) { Hold(GoesRight); }
			else if (Across == GoesRight) { Hold(GoesLeft); }
			else { Hold(Pick({1, 1}) == 1 ? GoesRight : GoesLeft); }
			if (Pick({2, 3}) == 0) { HoldToo(GoesDown); }
		}
		if (Carry(Warps))
		{
			GoesOnTo(FacesHer);
			Hold(0);
		}
	}

	void FClassicWraith::DecideHow()
	{
		Carry(Stays);
		if (WildYet != 0 && ShareOfLife() <= static_cast<float>(WildYet) / 3.0f && Pick({1, 3}) == 1)
		{
			--WildYet;
			GoesOnTo(GraspsNow);
			return;
		}
		const int32 Has = HasHerIn(AboutIt) ? 1 : 0;
		static constexpr uint8 Goes[]{ComesToSweep, ComesToClaw, WaitsToSpit, ComesToWhirl};
		Enter(Goes[Pick({Has * 4 + 2, 6, Has != 0 ? 0 : 15, Has != 0 ? 2 : 12})]);
	}

	bool FClassicWraith::ComesUp(bool bToHer)
	{
		if (Begins()) { Until = RestsFor(); }
		if (bToHer && !HasHerIn(Ahead)) { Press(WayAhead()); }
		Carry(Stays);
		return Until <= Steps();
	}

	bool FClassicWraith::BackOff()
	{
		if (Begins()) { Until = RestsFor(); }
		if (HasHerIn(Ahead)) { Press(WayBack()); }
		Carry(Stays);
		return Until <= Steps();
	}

	bool FClassicWraith::FightHer()
	{
		if (Part() == Decides) { Decide(); }
		if (Part() == WarpsOnce || Part() == WarpsAgain) { WarpAbout(); }
		if (Part() == FacesHer)
		{
			TurnsToHer(FacesHer);
			if (Carry(Turns)) { GoesOnTo(RestsFirst); }
		}
		if (Part() == RestsFirst && ComesUp(false)) { GoesOnTo(DecidesHow); }
		if (Part() == DecidesHow) { DecideHow(); }

		if (Part() == ComesToWhirl)
		{
			constexpr int32 AtMost = 300;
			WhirlsFor = AtMost;
			if (ComesUp(true)) { GoesOnTo(WhirlsNow); }
		}
		if (Part() == WhirlsNow)
		{
			constexpr float Under = 100.0f;
			if (Steps() < WhirlsFor) { Press(Strikes | (Her()->Place[1] + Under <= Place[1] ? GoesUp : GoesDown)); }
			if (Carry(Whirls)) { GoesOnTo(HasWhirled); }
		}
		if (Part() == ComesToSweep && ComesUp(true)) { GoesOnTo(SweepsNow); }
		if (Part() == SweepsNow && Carry(Sweeps)) { GoesOnTo(HasSwept); }
		if (Part() == ComesToClaw && ComesUp(true)) { GoesOnTo(ClawsNow); }
		if (Part() == ClawsNow && Carry(Claws)) { GoesOnTo(HasClawed); }
		if (Part() == WaitsToSpit && ComesUp(false)) { GoesOnTo(FacesToSpit); }
		if (Part() == FacesToSpit)
		{
			TurnsToHer(FacesToSpit);
			if (Carry(Turns)) { GoesOnTo(SpitsNow); }
		}
		if (Part() == SpitsNow && Carry(SpitsShot)) { GoesOnTo(HasSpat); }
		if (Part() == GraspsNow && Carry(Grasps)) { GoesOnTo(HasGrasped); }
		if (Part() == HasWhirled || Part() == HasSwept || Part() == HasClawed || Part() == HasSpat || Part() == HasGrasped || Part() == RestsOrNot)
		{
			GoesOnTo(Pick({7, 1}) == 0 ? BacksOff : StandsToParry);
		}
		if (Part() == StandsToParry)
		{
			if (Begins())
			{
				BearShock(0);
				StruckOften = 0;
			}
			Press(Strikes);
			if (Carry(Stays)) { GoesOnTo(BacksOff); }
		}
		return Part() == BacksOff && BackOff();
	}

	bool FClassicWraith::Stay()
	{
		enum : uint8 { Hovers, Watches };
		bool bOver = false;
		if (Beat() == Hovers)
		{
			if (!BeatBegins()) { bOver = AnimationOver(); }
			else if (Presses(Strikes)) { EnterBeat(Watches); }
			else { Play(Hovering); }
			GoBy(WraithGoes);
		}
		if (Beat() == Watches)
		{
			if (BeatBegins()) { Restart(Watching); }
			else { bOver = AnimationOver(); }
			if (SeesBlows() && Presses(StrikesElse)) { SetState(Parries); }
		}
		MoveBy(WraithGoes);
		return bOver;
	}

	int32 FClassicWraith::HandsLastFor() const
	{
		return GoesBy(Her()).Waits;
	}

	void FClassicWraith::AppearsAt(float X)
	{
		Place = {X, World.Floors.At(World.Within(X)).value_or(0.0f)};
		Face(SideOf(HerX()));
	}

	void FClassicWraith::AppearsNearHer()
	{
		constexpr float Least = 150.0f, Most = 1000.0f;
		const float Off = Between(Least, Most);
		AppearsAt((Draw() & 1) == 0 ? HerX() - Off : Off + HerX());
	}

	bool FClassicWraith::Warp()
	{
		enum : uint8 { GoesIn, IsAway, ComesOut };
		bool bOver = false;
		if (Beat() == GoesIn)
		{
			if (BeatBegins())
			{
				Rest();
				Restart(WarpsIn);
			}
			else if (AnimationOver())
			{
				EnterBeat(IsAway);
				if (IsAttacker()) { LeaveAtOnce(0, 0); }
			}
		}
		if (Beat() == IsAway)
		{
			if (BeatBegins()) { bHidden = true; }
			if (!Presses(Strikes))
			{
				bHidden = false;
				EnterBeat(ComesOut);
			}
		}
		if (Beat() == ComesOut)
		{
			if (BeatBegins())
			{
				constexpr float Plainly = 350.0f, Closer = 150.0f, Farther = 500.0f;
				Restart(WarpsOut);
				float X = HerX();
				const float Off = Presses(GoesDown) ? Closer : Presses(GoesUp) ? Farther : Plainly;
				if (Presses(GoesLeft)) { X -= Off; }
				if (Presses(GoesRight)) { X = Off + X; }
				AppearsAt(X);
			}
			else { bOver = AnimationOver(); }
		}
		MoveBy(WraithGoes);
		return bOver;
	}

	FClassicWraithPart& FClassicWraith::LetsOut(FClassicWraithPart::EIs Is, uint8 InLayer, bool bKept)
	{
		auto& Made = static_cast<FClassicWraithPart&>(World.AddTo(*this, std::make_unique<FClassicWraithPart>(World, Flags, *this, Is, InLayer, IsAttacker())));
		Made.Face(Side);
		Made.Place = Place;
		if (bKept)
		{
			for (FClassicWraithPart*& Each : Halves)
			{
				if (Each != nullptr) { continue; }
				Each = &Made;
				break;
			}
		}
		return Made;
	}

	bool FClassicWraith::Sweep()
	{
		constexpr uint8 LayerBefore = 5;
		constexpr int32 BodyTrack = 3, IsThereFrom = 0x11, GoesSoftAt = 0x0C;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (!BeatBegins()) { bOver = AnimationOver(); }
			else
			{
				Restart(Sweeping);
				LetsOut(FClassicWraithPart::FrontHalf, LayerBefore, true);
			}
		}
		StrikeWith(WraithBlows[OfSweep]);
		MoveBy(WraithGoes);
		if (TrackKey(BodyTrack) < IsThereFrom) { Stance.bUnhurt = true; }
		if (KeyBegins(GoesSoftAt, BodyTrack)) { Stance.bHarmless = true; }
		return bOver;
	}

	bool FClassicWraith::Whirl()
	{
		enum : uint8 { SetsOff, IsWhirling, ComesOut };
		constexpr uint8 LayerBefore = 5;
		constexpr int32 BodyTrack = 3, OffFrom = 0x11, GoesSoftAt = 0x0C;
		bool bOver = false, bWhirls = false;
		if (Beat() == SetsOff)
		{
			if (BeatBegins())
			{
				Restart(WhirlBegins);
				LetsOut(FClassicWraithPart::FrontHalf, LayerBefore, true);
			}
			else if (AnimationOver()) { EnterBeat(IsWhirling); }
			else { bWhirls = OffFrom <= TrackKey(BodyTrack); }
		}
		if (Beat() == IsWhirling)
		{
			constexpr float TooFar = 1500.0f;
			constexpr int32 AtMost = 600;
			if (BeatBegins()) { Restart(Whirling); }
			else if ((IsOutOfSight() && !IsWithin(TooFar, TooFar) && !Presses(Strikes)) || AtMost <= BeatSteps()) { EnterBeat(ComesOut); }
			bWhirls = bWhirls || Beat() == IsWhirling;
		}
		if (Beat() == ComesOut)
		{
			if (BeatBegins())
			{
				Rest();
				Restart(WarpsOut);
				AppearsNearHer();
			}
			else { bOver = AnimationOver(); }
		}
		if (bWhirls)
		{
			Press(Aloft);
			Push(WraithWhirls.Gain, WraithWhirls.Most);
			RiseBy(WraithWhirls);
			bFloats = true;
			MoveBy(WraithWhirls);
			StrikeWith(WraithBlows[OfWhirl]);
		}
		else
		{
			MoveBy(WraithGoes);
			StrikeWith(WraithBlows[OfSweep]);
		}
		Stance.bUnhurt = true;
		if (KeyBegins(GoesSoftAt, BodyTrack)) { Stance.bHarmless = true; }
		return bOver;
	}

	bool FClassicWraith::SpitShot()
	{
		constexpr uint8 LayerOfShot = 4;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (!BeatBegins()) { bOver = AnimationOver(); }
			else
			{
				Restart(Spitting);
				LetsOut(FClassicWraithPart::Shot, LayerOfShot, false);
			}
		}
		MoveBy(WraithGoes);
		StrikeWith(WraithBlows[OfSpitting]);
		return bOver;
	}

	bool FClassicWraith::Claw()
	{
		constexpr uint8 LayerBefore = 5;
		constexpr int32 StrikesAt = 6;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Restart(Clawing); }
			else { bOver = AnimationOver(); }
			if (Animation() == Clawing && KeyBegins(StrikesAt)) { LetsOut(FClassicWraithPart::Wake, LayerBefore, false); }
		}
		MoveBy(WraithGoes);
		StrikeWith(WraithBlows[OfClaw]);
		return bOver;
	}

	bool FClassicWraith::Grasp()
	{
		enum : uint8 { GoesDown, IsBelow, HandsAreUp, ComesBack };
		constexpr uint8 LayerBehind = 2, LayerBefore = 5;
		bool bOver = false;
		if (Beat() == GoesDown)
		{
			if (BeatBegins())
			{
				if (IsAttacker())
				{
					bHidden = true;
					EnterBeat(HandsAreUp);
				}
				else { Restart(HandsGoDown); }
			}
			else if (AnimationOver()) { EnterBeat(IsBelow); }
		}
		if (Beat() == IsBelow)
		{
			if (BeatBegins()) { bHidden = true; }
			if (!Presses(Strikes)) { EnterBeat(HandsAreUp); }
		}
		if (Beat() == HandsAreUp)
		{
			if (BeatBegins())
			{
				Halves = {};
				if (!IsAttacker())
				{
					constexpr float Beside = 480.0f;
					const float X = Between(Beside, Beside) + HerX();
					(void)Draw();
					AppearsAt(X);
				}
				if (Variant != HandsOnlyBefore) { LetsOut(FClassicWraithPart::HandsBehind, LayerBehind, true); }
				if (Variant != HandsOnlyBehind) { LetsOut(FClassicWraithPart::HandsBefore, LayerBefore, true); }
			}
			if (HandsLastFor() <= BeatSteps()) { EnterBeat(ComesBack); }
		}
		if (Beat() == ComesBack)
		{
			constexpr int32 HandsCloseAt = 8, SoftUntil = 0x1C;
			if (BeatBegins())
			{
				bHidden = false;
				Restart(HandsComeBack);
			}
			else if (AnimationOver())
			{
				bOver = true;
				if (IsAttacker()) { SetState(Warps); }
			}
			if (KeyBegins(HandsCloseAt))
			{
				for (FClassicWraithPart* const Each : Halves)
				{
					if (Each != nullptr && Each->AreHands()) { Each->Closes(); }
				}
			}
			const int32 Hand = TrackKey(1);
			if (KeyBegins(1, 2)) { StrikeWith(WraithBlows[OfGrasp]); }
			else if (2 < Hand) { StrikeWith(WraithBlows[Hand < 6 ? OfGraspNext : Hand < 0x0C ? OfGraspThen : Hand < 0x16 ? OfGraspLast : OfGraspAfter]); }
			if (TrackKey() < SoftUntil) { Stance.bUnhurt = true; }
		}
		MoveBy(WraithGoes);
		return bOver;
	}

	bool FClassicWraith::BeStruck()
	{
		enum : uint8 { Begun, Dies, Falls, Lies, GetsUp };
		bool bOver = false;
		if (Beat() == Begun) { EnterBeat(Life() < 1 ? Dies : Falls); }
		if (Beat() == Dies)
		{
			constexpr int32 Phozons = 15;
			if (BeatBegins()) { Restart(Dying); }
			else if (AnimationOver()) { LeaveAtOnce(Phozons, Phozons); }
		}
		if (Beat() == Falls)
		{
			if (BeatBegins()) { Restart(Falling); }
			else if (AnimationOver()) { EnterBeat(Lies); }
		}
		if (Beat() == Lies)
		{
			constexpr int32 LiesFor = 60;
			if (LiesFor <= BeatSteps()) { EnterBeat(GetsUp); }
		}
		if (Beat() == GetsUp)
		{
			if (BeatBegins()) { Restart(GettingUp); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(WraithGoes);
		return bOver;
	}

	bool FClassicWraith::Parry()
	{
		enum : uint8 { Wards, IsAway, ComesOut };
		bool bOver = false;
		if (Beat() == Wards)
		{
			constexpr FCameraShakeWave Quake{0.0f, 8.0f, 8.0f, 0.9f, 0x3C};
			constexpr int32 QuakesAt = 5;
			if (BeatBegins()) { Restart(Parrying); }
			else if (AnimationOver()) { EnterBeat(IsAway); }
			StrikeWith(WraithBlows[OfParry]);
			if (Animation() == Parrying && KeyBegins(QuakesAt, 1)) { ShakeView(Quake); }
		}
		if (Beat() == IsAway)
		{
			constexpr int32 AwayFor = 30;
			if (BeatBegins()) { bHidden = true; }
			if (AwayFor <= BeatSteps())
			{
				bHidden = false;
				EnterBeat(ComesOut);
			}
		}
		if (Beat() == ComesOut)
		{
			if (BeatBegins())
			{
				Restart(ComesOutBehind);
				AppearsNearHer();
			}
			else { bOver = AnimationOver(); }
			StrikeWith(WraithBlows[OfComingAfter]);
		}
		MoveBy(WraithGoes);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicWraith(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicWraith>(World, Flags, Variant);
	}
}

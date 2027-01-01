#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWaves.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr float Radian = 0.017453292f;
		constexpr float Degrees(float Many) { return Many * Radian; }
		constexpr FClassicArtFiles ArtOfThings{"VULCAN.MBS", "VULCAN.FTX"};

		enum EBlow : std::size_t { Dive, DiveLands, Fists, Stone, OnGuard, Stamp, Pillar };
	}

	/** What Vulcan lets go: a stone off his fists, that turns to her or flies straight on, or a pillar of fire where he stamps. */
	class FClassicVulcanThing final : public FClassicFoe
	{
	public:
		enum EIs : uint8 { SeekingStone = 1, StraightStone, FirePillar };

		FClassicVulcanThing(FClassicWorld& World, const FClassicFlags& Flags, EIs InIs) : FClassicFoe(World, Flags, ItsKind), Is(InIs)
		{
			constexpr uint8 LayerOverAll = 5;
			SetState(IsLetGoOf);
			SetLayer(LayerOverAll);
		}

	private:
		static constexpr FClassicFoeKind ItsKind{0, {100, 100, 10, 60, 13, 0}, ArtOfThings};
		static constexpr uint8 IsLetGoOf = 0x0E;
		enum EPart : uint8 { Flies, Fades };
		enum EShows : int16 { Flying = 0x2B, Burning };

		bool Carry(uint8) override;
		void Choose() override {}
		void Struck(FClassicCharacter*) override { Breaks(); }
		void HasMet(FClassicCharacter&) override { Breaks(); }
		/** A stone is gone with whatever it meets; a pillar minds nothing. */
		void Breaks() { if (Is != FirePillar) { LeaveAtOnce(0, 0); } }

		void Burn();
		void Fly();

		EIs Is;
	};

	/** The roar of a row of pillars, a little after them. */
	class FClassicVulcanRoar final : public FClassicActor
	{
	public:
		explicit FClassicVulcanRoar(FClassicWorld& World) : FClassicActor(World)
		{
			bBody = false;
			bNoShadow = true;
		}

	private:
		void Act() override
		{
			constexpr int32 After = 15, Roar = 0x109;
			if (Steps() < After) { return; }
			Parent->Sounds(Roar);
			bGone = true;
		}
	};

	/**
	 * Vulcan: he flies about her, dives at her from beside or over her, lets stones go at her off his fists, holds his guard, stamps
	 * pillars of fire out of the ground, and sends burnings.
	 */
	class FClassicVulcan final : public FClassicFoe
	{
	public:
		FClassicVulcan(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Vulcans[0])
		{
			constexpr uint8 LayerOverGround = 4;
			constexpr int32 SteadyLong = 600;
			Press(SlowsAloft);
			SteadyTime = SteadyLong;
			SetLayer(LayerOverGround);
		}

	private:
		enum EPlan : uint8 { FightsHer, SendsBurnings };
		enum EMove : uint8 { StaysThere = 2, Turns, Flies, SpringsBack = 6, Dives, LetsStonesGo, KeepsGuard, Stamps, SendsLot, Staggers, IsThrown };
		enum EPart : uint8
		{
			Begun, LooksAtHer, Decides, MindsShots, SpringsOff, GoesNear, LooksAgain, Chooses, ToDiveNear, DivesNear, ToDiveFar, DivesFar,
			Punches, GuardsAwhile, GuardsFromShots, ToStampNear, StampsNear, BacksOff, PunchesOn, ToStampFar, StampsFar, Waits,
		};
		enum EShows : int16
		{
			Hovering = 0x0B, TurningRound = 0x0F, GoingAhead, StoppingAhead, GoingBack, StoppingBack, DiveBegins, DiveWaits, Diving, DiveRebounds,
			DiveEnds, FistsUp, FirstFist, SecondFist, OnHisGuard, GuardEnds, StampBegins, StampFalls, Stamping, StampEnds, SendBegins, SendEnds,
			Staggering, Thrown, ThrownDead, SpringingBack, Dying, FallsDead, LiesDead, IsFrozen = 0x2E,
		};
		static constexpr FZone BeforeHim{-150.0f, -300.0f, 150.0f, 100.0f}, InReach{120.0f, -120.0f, 220.0f, 100.0f}, RightThere{-150.0f, -50.0f, 150.0f, 50.0f};
		static constexpr FSpots NearHer{{300.0f, -200.0f, 500.0f, 0.0f}, 150.0f, 100.0f}, DiveFromNear{{300.0f, -100.0f, 600.0f, 100.0f}, 0.0f, 0.0f},
			DiveFromFar{{500.0f, -220.0f, 700.0f, -120.0f}, 0.0f, 0.0f}, Below{{-50.0f, 50.0f, 450.0f, 500.0f}, 300.0f, 200.0f},
			OverHer{{-10.0f, -250.0f, 50.0f, -200.0f}, 200.0f, 100.0f}, FarOverHer{{100.0f, -250.0f, 600.0f, -200.0f}, 200.0f, 100.0f},
			BehindHim{{-100.0f, -100.0f, -50.0f, -50.0f}, 200.0f, 100.0f};

		void Do() override;
		void Reflect() override
		{
			bNear = true;
			Shield->SetState(FClassicWard::IsAway);
		}
		void Choose() override
		{
			constexpr int32 SendsOnceIn = 16;
			const bool bRoom = Sends == nullptr || Sends->HasRoom();
			SetState(bRoom && Draw() % SendsOnceIn == 0 ? SendsBurnings : FightsHer);
		}
		bool Carry(uint8 Number) override;
		void Struck(FClassicCharacter* By) override { Hurt(By, Staggers, IsThrown); }
		void ShowsFrozen() override { Play(IsFrozen); }

		/** A place in a zone about another, on the side of it that lies one way. */
		FPoint SpotIn(const FSpots& Spots, const FClassicCharacter& Of, float Towards) { return PlaceIn(Spots.Zone, Towards, LoweredBy(Spots, Of)); }
		bool IsIn(const FSpots& Spots) const { return Spots.Zone.Holds(LoweredBy(Spots, *Her()), Her()->SideOf(Place[0]), Place); }
		bool HasHerBelow() const { return HasHerIn(Below); }
		/** The next part of his plan, with nothing pressed for the last one; and with nothing held either. */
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
		void HeadsFor(const FPoint& There)
		{
			Goal = There;
			Hold(WaysTo(There) | GoesStraight);
		}
		/** On his way to his goal; true once he is there and has stopped. */
		bool FliesThere()
		{
			LetGoOf(WaysPast(Goal));
			return Carry(Flies);
		}

		bool FightHer();
		void Decide();
		void ChooseHow();
		/** To beside her, for a dive, unless he is there; and the dive. */
		void GetsReadyToDive(const FSpots& From);
		void DiveFrom(bool bFromNear);
		void PunchHer(float Off, bool bAhead);
		void PunchOn();
		void GuardAwhile(float Off);
		/** He goes on stamping as long as his pillars have not come as far as she is; from near for so long at most. */
		void StampOn(float Off, bool bFromNear);
		void WaitsFor(float Off);
		bool SendThem();

		bool Fly();
		bool DiveAtHer();
		bool LetStonesGo();
		void LetStoneGo(const FPoint& From, float Lowest, float Highest, bool bStraight);
		bool KeepGuard();
		bool StampGround();
		void RaisePillars(int32 Which);
		bool SendLot();
		bool Stagger();
		bool FallAbout();
		/** What he holds up is where his drawing marks a hand (it marks none: false). */
		bool HoldsUp();
		void GoAsPressed(const FClassicFoeMotion& Motion)
		{
			GoBy(Motion);
			RiseBy(Motion);
		}
		/** Thrown ahead or back, and up or down, at once. */
		void SpringBy(const FClassicFoeMotion& Motion, float Ahead)
		{
			Lift(Motion.Lifts, Motion.MostLift);
			Push(Ahead * Motion.Gain, Motion.Most);
		}

		/** His stone or his fists, there only in a step in which he holds them up. */
		FClassicWard* Shield = nullptr;
		FClassicGenerator* Sends = nullptr;
		/** How long he has held back a blow of his fists: its stones fly the faster. */
		int32 HeldFor = 0;
	};

	bool FClassicVulcanThing::Carry(uint8)
	{
		Stance.bPassesThrough = true;
		if (Is == FirePillar) { Burn(); }
		else { Fly(); }
		return false;
	}

	void FClassicVulcanThing::Burn()
	{
		constexpr FCameraShakeWave Quake{0.0f, 8.0f, 8.0f, 0.9f, 0x3C};
		constexpr int32 Breaks = 2;
		StrikeWith(VulcanBlows[Pillar]);
		bGrips = true;
		if (Begins()) { Play(Burning); }
		else if (AnimationOver()) { LeaveAtOnce(0, 0); }
		if (KeyBegins(Breaks)) { ShakeView(Quake); }
	}

	void FClassicVulcanThing::Fly()
	{
		constexpr int32 FliesFor = 180;
		constexpr float TurnsBy = Degrees(0.75f), WithinTurn = Degrees(60.0f), Fading = 1.0f / 30.0f;
		StrikeWith(VulcanBlows[Stone]);
		if (Part() == Flies)
		{
			if (Begins()) { Play(Flying); }
			if (FliesFor <= Steps() || Landed()) { Enter(Fades); }
			else if (Is == SeekingStone && Her() != nullptr)
			{
				if (const std::optional<FPoint> At = Her()->MiddleOfBoxes(ClassicBox::Body)) { TurnsFlightTo(*At, TurnsBy, WithinTurn); }
				else { TurnToFlight(); }
			}
		}
		if (Part() != Fades) { return; }
		if (FadeAway(Fading)) { LeaveAtOnce(0, 0); }
		Stance.bUntouched = bFloats = true;
	}

	void FClassicVulcan::Do()
	{
		if (Shield == nullptr)
		{
			constexpr float Round = 150.0f;
			constexpr int32 HeldUp = 0x2D;
			Shield = static_cast<FClassicWard*>(&World.AddTo(*this, std::make_unique<FClassicWard>(World, Flags, Vulcans[0].Art, HeldUp)));
			FClassicSending Sending;
			Sending.Kind = ClassicFoeKinds::Burning;
			Sending.Variants = {1, 0};
			Sending.All = -1;
			Sending.Lot = 5;
			Sending.AtOnce = 10;
			Sending.Each = 5;
			Sending.bOnlyWhenTold = true;
			Sending.Strewn = {20, 20};
			Sending.Shapes = {{FClassicShape::EForm::Circle, {Round}}};
			Sends = static_cast<FClassicGenerator*>(&World.AddTo(*this, std::make_unique<FClassicGenerator>(World, Flags, Sending)));
		}
		FClassicFoe::Do();
	}

	bool FClassicVulcan::Carry(uint8 Number)
	{
		switch (Number)
		{
			case FightsHer: return FightHer();
			case SendsBurnings: return SendThem();
			case StaysThere:
			{
				bool bOver = false;
				if (BeatBegins()) { Play(Hovering); }
				else { bOver = AnimationOver(); }
				RiseBy(VulcanMoves);
				MoveBy(VulcanMoves);
				return bOver;
			}
			case Turns:
			{
				const bool bOver = TurnsAbout(TurningRound);
				MoveBy(VulcanMoves);
				return bOver;
			}
			case Flies: return Fly();
			case SpringsBack:
			{
				Press(FallsNow);
				bool bOver = false;
				if (BeatBegins())
				{
					Restart(SpringingBack);
					SpringBy(VulcanSpringsBack, 1.0f);
				}
				else { bOver = AnimationOver(); }
				MoveBy(VulcanSpringsBack);
				return bOver;
			}
			case Dives: return DiveAtHer();
			case LetsStonesGo: return LetStonesGo();
			case KeepsGuard: return KeepGuard();
			case Stamps: return StampGround();
			case SendsLot: return SendLot();
			case Staggers: return Stagger();
			case IsThrown: return FallAbout();
			default: return false;
		}
	}

	bool FClassicVulcan::FightHer()
	{
		constexpr float DuckIn = 0.5f;
		if (Her() == nullptr) { return true; }
		const float Off = OffHer();
		const bool bAhead = SideOf(HerX()) == Side;
		if (Part() == Begun) { Enter(LooksAtHer); }
		if (Part() == LooksAtHer)
		{
			TurnsToHer(LooksAtHer);
			if (Carry(Turns)) { GoesOnTo(Decides); }
		}
		if (Part() == Decides) { Decide(); }
		if (Part() == MindsShots)
		{
			constexpr std::array<uint8, 4> Then{GoesNear, Chooses, GuardsFromShots, SpringsOff};
			Enter(Then[Pick({3, 3, 6, 3})]);
		}
		if (Part() == SpringsOff && Carry(SpringsBack))
		{
			constexpr std::array<uint8, 3> Then{GoesNear, BacksOff, GuardsAwhile};
			GoesOnTo(Then[Pick({4, DuckIn <= ShareOfLife() ? 0 : 6, 2})]);
		}
		if (Part() == GoesNear)
		{
			if (Begins()) { HeadsFor(SpotIn(NearHer, *Her(), Her()->SideOf(Place[0]))); }
			if (FliesThere()) { GoesOnFreeTo(LooksAgain); }
		}
		if (Part() == LooksAgain)
		{
			TurnsToHer(LooksAgain);
			if (Carry(Turns)) { GoesOnTo(Chooses); }
		}
		if (Part() == Chooses) { ChooseHow(); }
		if (Part() == ToDiveNear || Part() == ToDiveFar) { GetsReadyToDive(Part() == ToDiveNear ? DiveFromNear : DiveFromFar); }
		if (Part() == DivesNear || Part() == DivesFar) { DiveFrom(Part() == DivesNear); }
		else if (Part() == Punches) { PunchHer(Off, bAhead); }
		else if (Part() == GuardsAwhile) { GuardAwhile(Off); }
		else if (Part() == GuardsFromShots)
		{
			constexpr int32 GuardsFor = 300, ManyShots = 3;
			if (Steps() < GuardsFor && ManyShots <= ShotsAbout()) { Press(Strikes); }
			if (Carry(KeepsGuard)) { GoesOnTo(Waits); }
		}
		if (Part() == ToStampNear)
		{
			if (Begins()) { HeadsFor(SpotIn(OverHer, *Her(), Her()->SideOf(Place[0]))); }
			if (FliesThere()) { GoesOnFreeTo(StampsNear); }
		}
		if (Part() == StampsNear) { StampOn(Off, true); }
		if (Part() == BacksOff)
		{
			if (Begins()) { HeadsFor(SpotIn(BehindHim, *this, SideOf(HerX()))); }
			FliesThere();
			if (!Presses(AnyWay)) { GoesOnFreeTo(PunchesOn); }
		}
		if (Part() == PunchesOn) { PunchOn(); }
		if (Part() == ToStampFar)
		{
			if (Begins()) { HeadsFor(SpotIn(FarOverHer, *Her(), Her()->SideOf(Place[0]))); }
			if (FliesThere()) { GoesOnFreeTo(StampsFar); }
		}
		if (Part() == StampsFar) { StampOn(Off, false); }
		if (Part() != Waits) { return false; }
		WaitsFor(Off);
		Carry(StaysThere);
		return Until <= Steps();
	}

	void FClassicVulcan::Decide()
	{
		constexpr int32 ManyShots = 5;
		constexpr std::array<uint8, 4> Then{GoesNear, Chooses, SpringsOff, Waits};
		const bool bTooNear = HasHerIn(BeforeHim), bNearHer = IsIn(NearHer);
		Enter(ManyShots <= ShotsAbout() ? uint8{MindsShots} : Then[Pick({bNearHer ? 1 : 12, bNearHer ? 8 : 4, bTooNear ? 16 : 0, 3})]);
	}

	void FClassicVulcan::ChooseHow()
	{
		constexpr float Little = 0.33f, Less = 0.66f;
		constexpr int32 ManyShots = 5;
		constexpr std::array<uint8, 4> Then{ToDiveNear, Punches, GuardsAwhile, ToStampNear};
		const int32 Worn = ShareOfLife() < Little ? 2 : ShareOfLife() < Less ? 1 : 0;
		const int32 Guards = IsAfterMercedes() ? (ManyShots <= ShotsAbout() ? 8 : 0) : IsOutOfSight() ? 0 : 3;
		if (Pick({Guards + 11, Worn, Worn}) == 0) { return Enter(Then[Pick({5, 3, Guards, 3})]); }
		Enter(Pick({Worn, Worn}) == 0 ? BacksOff : ToStampFar);
	}

	void FClassicVulcan::GetsReadyToDive(const FSpots& From)
	{
		bool bThere = false;
		if (Begins())
		{
			bThere = IsIn(From);
			Goal = bThere ? FPoint{} : SpotIn(From, *Her(), Her()->SideOf(Place[0]));
			Hold(WaysTo(Goal));
		}
		LetGoOf(WaysPast(Goal));
		if (bThere || Carry(Flies)) { GoesOnFreeTo(static_cast<uint8>(Part() + 1)); }
	}

	void FClassicVulcan::DiveFrom(bool bFromNear)
	{
		enum : uint8 { GetsReady, HoldsBack, IsDiving, Rebounds };
		constexpr float Hurried = 0.3f;
		constexpr int32 HoldsFor = 120;
		if (Begins()) { HeadsFor(PlaceIn(RightThere, Her()->SideOf(Place[0]), Her()->Place)); }
		if (Beat() == Rebounds) { Hold(SideOf(HerX()) == Side ? 0u : uint32{StrikesElse}); }
		else if (Beat() == HoldsBack)
		{
			LetGoOf(WaysPast(Goal));
			if ((ShareOfLife() < Hurried && HasHerIn(InReach)) || HoldsFor < BeatSteps() || !Presses(AnyWay)) { Hold(0); }
			else { Press(Strikes); }
		}
		else if (Beat() == GetsReady)
		{
			LetGoOf(WaysPast(Goal));
			Press(Strikes);
		}
		if (Carry(Dives)) { GoesOnTo(Pick({bFromNear ? 1 : 0, 3}) == 0 ? ToDiveFar : Waits); }
	}

	void FClassicVulcan::PunchHer(float Off, bool bAhead)
	{
		enum : uint8 { GetsReady, HoldsBack };
		constexpr float Near = 300.0f, Far = 900.0f, Each = 10.0f;
		constexpr int32 HoldsFor = 60;
		if (Begins())
		{
			if (HasHerBelow()) { Hold(StrikesElse); }
			Until = !bAhead || Off < Near ? 0 : Far < Off ? HoldsFor : TruncateToInt32((Off - Near) / Each);
		}
		if (Beat() == GetsReady || (Beat() == HoldsBack && BeatSteps() <= Until)) { Press(Strikes); }
		if (Carry(LetsStonesGo)) { GoesOnFreeTo(Waits); }
	}

	void FClassicVulcan::PunchOn()
	{
		enum : uint8 { GetsReady, HoldsBack };
		constexpr int32 HoldsFor = 61, Least = 60, More = 121;
		if (Begins())
		{
			if (HasHerBelow()) { Hold(StrikesElse); }
			Until = Draw() % HoldsFor;
		}
		if (Beat() == HoldsBack && Until < BeatSteps())
		{
			Until = Draw() % More + Least;
			Press(Runs);
		}
		else if (Beat() <= HoldsBack) { Press(Strikes | Runs); }
		else if (Until != 0)
		{
			--Until;
			Press(Runs);
		}
		if (Carry(LetsStonesGo)) { GoesOnFreeTo(Waits); }
	}

	void FClassicVulcan::GuardAwhile(float Off)
	{
		constexpr float Near = 300.0f, Each = 3.0f, Least = 60.0f;
		constexpr int32 LeastAhead = 30, More = 31;
		if (Begins())
		{
			const bool bTooNear = Off <= Near;
			Until = bTooNear ? TruncateToInt32((Near - Off) / Each + Least) : Draw() % More + LeastAhead;
			Hold(bTooNear ? WayBack() : WayAhead());
		}
		if (Her()->IsFirm()) { Until = 0; }
		if (Steps() <= Until) { Press(Strikes); }
		if (Carry(KeepsGuard)) { GoesOnTo(Waits); }
	}

	namespace
	{
		constexpr int32 PillarsEvery = 25;
		constexpr float FirstPillar = 130.0f, NextPillar = 260.0f;
		/** How far to either side the pillars have come after so many steps. */
		float PillarsReach(int32 Steps) { return Steps < PillarsEvery ? 0.0f : static_cast<float>(Steps / PillarsEvery - 1) * NextPillar + FirstPillar; }
	}

	void FClassicVulcan::StampOn(float Off, bool bFromNear)
	{
		enum : uint8 { GetsReady, ComesDown, IsStamping };
		constexpr float Each = 25.0f, Most = 7.0f;
		const bool bLongEnough = bFromNear && (1.0f - ShareOfLife()) * Each * Most < static_cast<float>(BeatSteps());
		if (Beat() < IsStamping || (Beat() == IsStamping && !bLongEnough && PillarsReach(BeatSteps()) < Off)) { Press(Strikes); }
		if (Carry(Stamps)) { GoesOnTo(Waits); }
	}

	void FClassicVulcan::WaitsFor(float Off)
	{
		constexpr float Near = 100.0f, Far = 600.0f, Each = 10.0f;
		constexpr int32 Short = 10, Long = 90, Least = 30;
		if (!Begins()) { return; }
		Until = Off < Near ? Short : Far <= Off ? Long : Draw() % TruncateToInt32(Off / Each + 1.0f) + Least;
	}

	bool FClassicVulcan::SendThem()
	{
		enum : uint8 { Looks, GoesOff, CallsThem, WaitsThen };
		static constexpr uint8 Moves[]{Turns, Flies, SendsLot, StaysThere};
		constexpr uint8 HoldsOn = 1;
		constexpr int32 HoldsFor = 120, HoldsForMost = 600, FewLeft = 2;
		if (Her() == nullptr) { return true; }
		const float Off = OffHer();
		TurnsToHer(Looks);
		if (Part() == GoesOff)
		{
			if (Begins()) { HeadsFor(SpotIn(NearHer, *Her(), Her()->SideOf(Place[0]))); }
			LetGoOf(WaysPast(Goal));
		}
		if (Part() == CallsThem)
		{
			if (Begins()) { Hold(Strikes); }
			if (Beat() == HoldsOn && Presses(Strikes)
				&& (HasHerIn(BeforeHim) || (HoldsFor <= BeatSteps() && (Sends->StillThere() < FewLeft || HoldsForMost <= BeatSteps())))) { LetGoOf(Strikes); }
		}
		if (Part() == WaitsThen)
		{
			WaitsFor(Off);
			if (Until <= Steps()) { return true; }
		}
		return Row(Moves);
	}

	bool FClassicVulcan::Fly()
	{
		enum : uint8 { NotYet, GoesAhead, StopsAhead, GoesBack, StopsBack };
		bool bOver = false;
		if (Beat() == NotYet)
		{
			if (!Presses(AnyWay)) { bOver = true; }
			else { EnterBeat((Presses() & AnyWay) == WayAhead() ? GoesAhead : GoesBack); }
		}
		if (Beat() == GoesAhead || Beat() == GoesBack)
		{
			const bool bAhead = Beat() == GoesAhead;
			if (BeatBegins()) { Play(bAhead ? GoingAhead : GoingBack); }
			else if ((Presses() & AnyWay) != (bAhead ? WayAhead() : WayBack())) { EnterBeat(bAhead ? StopsAhead : StopsBack); }
			GoAsPressed(VulcanMoves);
		}
		if (Beat() == StopsAhead || Beat() == StopsBack)
		{
			if (BeatBegins()) { Play(Beat() == StopsAhead ? StoppingAhead : StoppingBack); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(VulcanMoves);
		return bOver;
	}

	bool FClassicVulcan::DiveAtHer()
	{
		enum : uint8 { GetsReady, HoldsBack, GoesDown, Hits, Rebounds, Lands };
		constexpr int32 GoesFrom = 8, SpringsAt = 5, TurnsAt = 6, IsDownAt = 1;
		constexpr float Slowest = 1.0f;
		const FClassicFoeMotion* Motion = &VulcanMoves;
		const auto GoesOn = [&]
		{
			Motion = &VulcanDives;
			Push(VulcanDives.Gain, VulcanDives.Most);
			RiseBy(VulcanDives);
		};
		if (Beat() == GetsReady)
		{
			if (BeatBegins()) { Restart(DiveBegins); }
			else if (AnimationOver()) { EnterBeat(HoldsBack); }
			else if (GoesFrom <= TrackKey(1))
			{
				GoesOn();
				StandsSteady(true);
			}
		}
		if (Beat() == HoldsBack)
		{
			if (BeatBegins()) { Restart(DiveWaits); }
			if (Presses(Strikes)) { GoesOn(); }
			else { EnterBeat(GoesDown); }
			Motion = &VulcanDives;
		}
		if (Beat() == GoesDown)
		{
			Motion = &VulcanDives;
			if (BeatBegins()) { Restart(Diving); }
			else if (Presses(IsAtRest))
			{
				EnterBeat(Hits);
				StandsSteady(false);
			}
		}
		if (Beat() == Hits)
		{
			if (BeatBegins()) { Restart(DiveRebounds); }
			if (KeyBegins(SpringsAt))
			{
				SpringBy(VulcanEndsDive, Presses(StrikesElse) ? 1.0f : -1.0f);
				EnterBeat(Rebounds);
			}
		}
		if (Beat() == Rebounds && SpringsAt <= TrackKey())
		{
			if (KeyBegins(TurnsAt) && BeatBegins() && Presses(StrikesElse)) { Face(-Side); }
			if (std::fabs(Speed[0]) < Slowest || Presses(IsDown)) { EnterBeat(Lands); }
			else
			{
				Motion = &VulcanEndsDive;
				Press(FallsNow);
			}
		}
		bool bOver = false;
		if (Beat() == Lands)
		{
			if (BeatBegins()) { Restart(DiveEnds); }
			else { bOver = AnimationOver(); }
		}
		StrikeWith(VulcanBlows[Animation() == Diving && TrackKey(1) == IsDownAt ? DiveLands : Dive]);
		MoveBy(*Motion);
		return bOver;
	}

	void FClassicVulcan::LetStoneGo(const FPoint& From, float Lowest, float Highest, bool bStraight)
	{
		constexpr float Least = 6.0f, Each = 0.1f;
		using EIs = FClassicVulcanThing::EIs;
		FClassicActor& Let = World.AddTo(*this, std::make_unique<FClassicVulcanThing>(World, Flags, bStraight ? EIs::StraightStone : EIs::SeekingStone));
		Let.Face(Side);
		Let.Place = {Side * From[0] + Place[0], Place[1] + From[1]};
		const float Angle = Between(Lowest, Highest), Fast = static_cast<float>(HeldFor) * Each + Least;
		Let.Tilt = Angle * Side;
		Let.Throw(Cosf(Angle) * Fast, Sinf(Angle) * Fast);
	}

	bool FClassicVulcan::LetStonesGo()
	{
		enum : uint8 { GetsReady, HoldsBack, FirstAlone, SecondAlone, FirstOfRow, SecondOfRow };
		constexpr int32 HoldsAt = 2, MostHeld = 60, LetsGoAt = 2, SecondFrom = 0x0A, FirstFrom = 0x0B;
		constexpr std::size_t OfFists = 1, OfStones = 8;
		constexpr float GoesOnAt = 22.0f;
		if (Beat() == GetsReady)
		{
			if (BeatBegins())
			{
				Restart(FistsUp);
				HeldFor = 0;
			}
			else if (KeyBegins(HoldsAt)) { EnterBeat(HoldsBack); }
		}
		if (Beat() == HoldsBack)
		{
			if (Presses(Strikes) && HeldFor != MostHeld) { ++HeldFor; }
			else { EnterBeat(Presses(Runs) ? (Presses(StrikesElse) ? SecondOfRow : FirstOfRow) : Presses(StrikesElse) ? SecondAlone : FirstAlone); }
		}
		bool bOver = false;
		const auto StrikesNow = [&](bool bSecond)
		{
			const uint8 InRow = bSecond ? SecondOfRow : FirstOfRow;
			if (Beat() != (bSecond ? SecondAlone : FirstAlone) && Beat() != InRow) { return; }
			if (BeatBegins()) { Play(bSecond ? SecondFist : FirstFist); }
			else if (AnimationOver()) { bOver = true; }
			else if (Beat() == InRow && Presses(Runs) && KeyBegins(bSecond ? FirstFrom : SecondFrom, OfFists))
			{
				Restart(bSecond ? FirstFist : SecondFist, GoesOnAt);
				EnterBeat(bSecond ? FirstOfRow : SecondOfRow);
				ForgetMet();
			}
			if (!KeyBegins(LetsGoAt, OfStones)) { return; }
			if (bSecond) { LetStoneGo({97.0f, -68.0f}, Degrees(30.0f), Degrees(50.0f), Beat() == InRow); }
			else { LetStoneGo({110.0f, -132.0f}, Degrees(-10.0f), Degrees(30.0f), Beat() == InRow); }
		};
		StrikesNow(false);
		StrikesNow(true);
		if (!bOver) { HoldsUp(); }
		StrikeWith(VulcanBlows[Fists]);
		GoAsPressed(VulcanStrikes);
		MoveBy(VulcanStrikes);
		return bOver;
	}

	bool FClassicVulcan::HoldsUp()
	{
		const std::optional<FPoint> At = MarkedPoint();
		if (!At) { return false; }
		const FPoint Off{((*At)[0] - Place[0]) * Side, (*At)[1] - Place[1]};
		Shield->HeldAt({Side * Off[0] + Place[0], Place[1] + Off[1]}, Side);
		return true;
	}

	bool FClassicVulcan::KeepGuard()
	{
		enum : uint8 { Holds, LetsDown };
		constexpr int32 EndsAt = 0x0D;
		constexpr std::size_t OfGuard = 8;
		if (Beat() == Holds)
		{
			if (BeatBegins()) { Restart(OnHisGuard); }
			if (!Presses(Strikes) && KeyBegins(EndsAt, OfGuard)) { EnterBeat(LetsDown); }
			else { GoAsPressed(VulcanStrikes); }
		}
		bool bOver = false;
		if (Beat() == LetsDown)
		{
			if (BeatBegins()) { Restart(GuardEnds); }
			bOver = AnimationOver();
		}
		const bool bHolds = !bOver && HoldsUp();
		if (bHolds) { bGuards = true; }
		StandsSteady(bHolds);
		StrikeWith(VulcanBlows[OnGuard]);
		MoveBy(VulcanStrikes);
		return bOver;
	}

	void FClassicVulcan::RaisePillars(int32 Which)
	{
		const float Off = PillarsReach(Which * PillarsEvery);
		for (const float Beside : {Off, -Off})
		{
			FClassicActor& Raised = World.AddTo(*this, std::make_unique<FClassicVulcanThing>(World, Flags, FClassicVulcanThing::FirePillar));
			Raised.Face(Side);
			Raised.Place = {Side * Beside + Place[0], Place[1]};
			if (Which == 0) { break; }
		}
		World.AddTo(*this, std::make_unique<FClassicVulcanRoar>(World));
	}

	bool FClassicVulcan::StampGround()
	{
		enum : uint8 { GetsReady, ComesDown, IsStamping, Ends };
		constexpr int32 FallsFrom = 5, StampsFor = 174, RaisesAt = 5, StopsAt = 24;
		if (Beat() == GetsReady)
		{
			if (BeatBegins()) { Play(StampBegins); }
			else if (AnimationOver()) { EnterBeat(ComesDown); }
			if (FallsFrom <= TrackKey()) { Press(FallsNow); }
		}
		if (Beat() == ComesDown)
		{
			Press(FallsNow);
			if (BeatBegins()) { Restart(StampFalls); }
			if (Presses(IsDown)) { EnterBeat(IsStamping); }
		}
		if (Beat() == IsStamping)
		{
			if (BeatBegins()) { Restart(Stamping); }
			const int32 Gone = BeatSteps(), InThis = Gone % PillarsEvery;
			if (StampsFor < Gone || (InThis == StopsAt && !Presses(Strikes))) { EnterBeat(Ends); }
			else if (InThis == RaisesAt) { RaisePillars(Gone / PillarsEvery); }
		}
		bool bOver = false;
		if (Beat() == Ends)
		{
			if (BeatBegins()) { Restart(StampEnds); }
			else { bOver = AnimationOver(); }
		}
		StrikeWith(VulcanBlows[Stamp]);
		MoveBy(VulcanMoves);
		return bOver;
	}

	bool FClassicVulcan::SendLot()
	{
		enum : uint8 { GetsReady, Calls, Ends };
		constexpr int32 CallsAt = 0x12, LetsGoAt = 0x0D, SpringsAt = 1;
		constexpr float Over = 210.0f;
		if (Beat() == GetsReady)
		{
			if (BeatBegins()) { Restart(SendBegins); }
			else if (KeyBegins(CallsAt, 1)) { EnterBeat(Calls); }
		}
		if (Beat() == Calls)
		{
			if (Presses(Strikes)) { GoAsPressed(VulcanStrikes); }
			else { EnterBeat(Ends); }
		}
		bool bOver = false;
		if (Beat() == Ends)
		{
			Press(FallsNow);
			if (BeatBegins()) { Restart(SendEnds); }
			else { bOver = AnimationOver(); }
			if (KeyBegins(SpringsAt)) { SpringBy(VulcanSpringsBack, 1.0f); }
		}
		MoveBy(Beat() == Ends ? VulcanSpringsBack : VulcanStrikes);
		if (Animation() == SendBegins && KeyBegins(LetsGoAt, 1))
		{
			Sends->Face(Side);
			Sends->Place = {Place[0], Place[1] - Over};
			Sends->SendLot();
		}
		return bOver;
	}

	bool FClassicVulcan::Stagger()
	{
		constexpr float Across = 0.7f, Down = 0.15f;
		bool bOver = false;
		if (BeatBegins())
		{
			FaceStriker();
			ThrowByBlow(Across, Down, true, true, {0.3f, 0.05f});
			Restart(Staggering);
		}
		else { bOver = AnimationOver(); }
		MoveBy(VulcanMoves);
		return bOver;
	}

	bool FClassicVulcan::FallAbout()
	{
		enum : uint8 { IsFlying, Recovers, Falls, Lies };
		constexpr float Slowest = 3.0f;
		constexpr int32 DiesAt = 2, Phozons = 15, Surely = 14;
		const FClassicFoeMotion* Motion = &VulcanSpringsBack;
		if (Beat() == IsFlying)
		{
			if (BeatBegins())
			{
				FaceStriker();
				ThrowByBlow(1.0f, 0.0f, false, true, {0.5f, 0.0f});
				Play(IsDead() ? ThrownDead : Thrown);
			}
			if (Animation() == ThrownDead && KeyBegins(DiesAt, 1)) { Play(Dying); }
			if (!IsDead()) { if (std::fabs(Speed[0]) < Slowest) { EnterBeat(Recovers); } }
			else if (AnimationOver()) { EnterBeat(Falls); }
		}
		bool bOver = false;
		if (Beat() == Recovers)
		{
			Press(FallsNow);
			if (BeatBegins())
			{
				Play(SpringingBack);
				SpringBy(VulcanSpringsBack, 1.0f);
			}
			else { bOver = AnimationOver(); }
		}
		if (Beat() == Falls)
		{
			Stance.bUntouched = true;
			Press(FallsNow);
			Motion = &VulcanFallsDead;
			if (BeatBegins()) { Play(FallsDead); }
			else if (Landed()) { EnterBeat(Lies); }
		}
		if (Beat() == Lies)
		{
			Stance.bUntouched = true;
			if (BeatBegins()) { Play(LiesDead); }
			else if (AnimationOver())
			{
				LeaveAtOnce(Phozons, Surely);
				bOver = true;
			}
		}
		MoveBy(*Motion);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicVulcan(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicVulcan>(World, Flags); }
}

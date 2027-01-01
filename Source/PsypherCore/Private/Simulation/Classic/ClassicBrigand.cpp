#include "Simulation/Classic/ClassicBrigand.h"

#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr FClassicArtFiles ThingsArt{"BRIGAND.MBS", "BRIGAND.FTX"};
		constexpr FCameraShakeWave Quake{0.0f, 8.0f, 8.0f, 0.9f, 0x3C};
		constexpr int32 Smoke = 0x35, Ember = 0x34;

		/** How long until each plan may come again: also how much rather than another it then comes. */
		constexpr std::array<int32, 10> ComesAgain{0, 30, 1800, 600, 900, 480, 1800, 2700, 5400, 3600};
		/** Where each piece of its armour is, as it looks to the right; the first two are on the arm that is seen before it. */
		constexpr std::array<std::array<float, 2>, FClassicBrigand::AllPieces> PlacesOfPieces{{{-30.0f, -240.0f}, {-30.0f, -160.0f}, {55.0f, -250.0f}, {60.0f, -170.0f}}};

		/** A puff of what it lets go, right over all. */
		FClassicEffect& LetsPuff(FClassicWorld& World, const FClassicActor& Of, int32 Animation)
		{
			constexpr uint8 OverAll = 7;
			FClassicEffect& Its = World.Effects.emplace_back();
			Its.Of = &Of;
			Its.Picture.Use(World.FindArt(ThingsArt));
			Its.Picture.Set(Animation);
			Its.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + OverAll);
			Its.Place = Of.Place;
			Its.bMirrored = Of.Side < 0.0f;
			return Its;
		}

		/** One of a brigand's: until it is over it strikes, and nothing it meets stops it. */
		class FBrigandThing final : public FClassicFoe
		{
		public:
			FBrigandThing(FClassicWorld& InWorld, const FClassicFlags& InFlags, EClassicBrigandThing Which, int32 InDelay)
				: FClassicFoe(InWorld, InFlags, ItsKind), Delay(InDelay)
			{
				constexpr uint8 LayerOfGround = 7, LayerOfThem = 5;
				constexpr FClassicIconFiles Icon{ThingsArt, 0};
				SetIcon(Icon);
				SetState(static_cast<uint8>(Which));
				SetLayer(Which == EClassicBrigandThing::Wave || Which == EClassicBrigandThing::Landing ? LayerOfGround : LayerOfThem);
				bNoShadow = true;
			}

		private:
			static constexpr FClassicFoeKind ItsKind{0, {100, 100, 10, 60, 13, 0}, ThingsArt};
			enum EShows : int16 { Hammer = 0x2E, Shield, Wave, Landing, Flame };
			enum EBlow : uint8 { OfWave = 3, OfHammerBack, OfHammer, OfFlame, OfLanding };

			void Reflect() override
			{
				Stance.bHeavy = true;
				Stance.bHarmless = Stance.bHarmless || bSpent;
				Stance.bUnhurt = Stance.bUnhurt || bStruckOff;
			}
			bool Carry(uint8 Number) override;
			void Struck(FClassicCharacter* By) override;

			void HammerFalls();
			void HammerComesBack();
			void ShieldFalls();
			void WaveRises();
			void ShowsLanding();
			void Burns();

			int32 Delay = 0;
			/** Struck, it strikes nobody any more; or it cannot be struck again. */
			bool bSpent = false;
			bool bStruckOff = false;
			FPoint LastOnCurve{};
		};

		bool FBrigandThing::Carry(uint8 Number)
		{
			switch (static_cast<EClassicBrigandThing>(Number))
			{
				case EClassicBrigandThing::Hammer: HammerFalls(); break;
				case EClassicBrigandThing::HammerBack: HammerComesBack(); break;
				case EClassicBrigandThing::Shield: ShieldFalls(); break;
				case EClassicBrigandThing::Wave: WaveRises(); break;
				case EClassicBrigandThing::Landing: ShowsLanding(); break;
				case EClassicBrigandThing::Flame: Burns(); break;
			}
			return false;
		}

		void FBrigandThing::Struck(FClassicCharacter*)
		{
			constexpr float Share = 0.5f;
			switch (static_cast<EClassicBrigandThing>(State()))
			{
				case EClassicBrigandThing::Hammer:
					// It flies back, and strikes its own side from now on.
					ThrowByBlow(Share, Share, false, true);
					SetMeets(FoesBody, 0);
					EnterBeat(1);
					break;
				case EClassicBrigandThing::HammerBack: bSpent = bStruckOff = true; break;
				case EClassicBrigandThing::Shield:
					ThrowByBlow(Share, Share, false, true);
					bStruckOff = true;
					break;
				default: break;
			}
		}

		void FBrigandThing::HammerFalls()
		{
			enum : uint8 { Rebounds, IsStruckBack };
			constexpr float Slowest = 5.0f, KeepsUp = -0.5f, KeepsAcross = 0.5f, Slowly = 0.5f;
			if (Beat() == Rebounds)
			{
				if (BeatBegins())
				{
					Restart(EShows::Hammer);
					Press(FallsDown);
					DrawnFast = Slowly;
				}
				if (Landed())
				{
					if (std::fabs(Speed[1]) <= Slowest) { bGone = true; }
					else { Speed = {Speed[0] * KeepsAcross, Speed[1] * KeepsUp}; }
				}
			}
			if (Beat() == IsStruckBack && Landed()) { bGone = true; }
			StrikeWith(BrigandBlows[OfHammer]);
			MoveBy(BrigandHammers);
		}

		void FBrigandThing::HammerComesBack()
		{
			static constexpr std::array<FClassicBend, 2> Way{{{{250.0f, -300.0f}, {3000.0f, -200.0f}, 120}, {{50.0f, -150.0f}, {-3000.0f, -1000.0f}}}};
			constexpr float Fast = 2.0f;
			Stance.bHeavy = bGroundless = true;
			if (Beat() == 0)
			{
				if (BeatBegins())
				{
					Restart(EShows::Hammer);
					SetTint({1.0f, 0.0f, 0.0f, 1.0f}, 0);
					DrawnFast = Fast;
					LastOnCurve = Way[0].At;
				}
				const int32 Gone = BeatSteps() + 1;
				if (Way[0].Steps <= Gone) { bGone = true; }
				if (Way[0].Steps - 1 <= Gone && Owner != nullptr) { static_cast<FClassicBrigand*>(Owner)->HasHammerBack(); }
				const FPoint At = PlaceOnCurve(Way, Gone);
				Place = {(At[0] - LastOnCurve[0]) * Side + Place[0], At[1] - LastOnCurve[1] + Place[1]};
				LastOnCurve = At;
			}
			StrikeWith(BrigandBlows[OfHammerBack]);
		}

		void FBrigandThing::ShieldFalls()
		{
			enum : uint8 { Flies, Rebounds, Lies };
			constexpr float Slowest = 5.0f, KeepsUp = -0.5f;
			constexpr int32 LiesFor = 0x3B, Clatter = 0x2A9;
			if (Beat() == Flies)
			{
				if (BeatBegins())
				{
					Restart(EShows::Shield);
					Press(FallsDown | SlowsDown);
				}
				if (Landed()) { EnterBeat(Rebounds); }
			}
			if (Beat() == Rebounds)
			{
				if (!BeatBegins())
				{
					if (Landed()) { EnterBeat(Lies); }
				}
				else if (Slowest < std::fabs(Speed[1])) { Speed[1] *= KeepsUp; }
				else { EnterBeat(Lies); }
			}
			if (Beat() == Lies)
			{
				Stance.bUnhurt = true;
				if (LiesFor < BeatSteps()) { bGone = true; }
			}
			MoveBy(BrigandShields);
			if (JustStood()) { Sounds(Clatter); }
		}

		void FBrigandThing::WaveRises()
		{
			bGroundless = true;
			if (Beat() != 0) { return; }
			StrikeWith(BrigandBlows[OfWave]);
			if (0 < Delay)
			{
				--Delay;
				bHidden = true;
				return;
			}
			bHidden = false;
			if (BeatBegins())
			{
				Restart(EShows::Wave);
				ShakeView(Quake);
			}
			else if (AnimationOver()) { bGone = true; }
		}

		void FBrigandThing::ShowsLanding()
		{
			bGroundless = true;
			if (Beat() != 0) { return; }
			if (BeatBegins())
			{
				Restart(EShows::Landing);
				ShakeView(Quake);
			}
			if (AnimationOver()) { bGone = true; }
			StrikeWith(BrigandBlows[OfLanding]);
		}

		void FBrigandThing::Burns()
		{
			constexpr float Soonest = 14.0f, Latest = 34.0f;
			bGroundless = true;
			if (Beat() != 0) { return; }
			if (BeatBegins())
			{
				Delay = Pick({1, 2}) == 0 ? TruncateToInt32(Between(Soonest, Latest)) : 0;
				Restart(EShows::Flame);
			}
			if (Delay != 0 && BeatSteps() == Delay)
			{
				FClassicEffect& Its = LetsPuff(World, *this, Ember);
				Its.Turn = Turn;
				Its.Larger = Scale[0];
				Delay = 0;
			}
			if (AnimationOver()) { bGone = true; }
			StrikeWith(BrigandBlows[OfFlame]);
		}
	}

	std::unique_ptr<FClassicFoe> MakeClassicBrigandThing(FClassicWorld& World, const FClassicFlags& Flags, EClassicBrigandThing Which, int32 Delay)
	{
		return std::make_unique<FBrigandThing>(World, Flags, Which, Delay);
	}

	FClassicBrigand::FClassicBrigand(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicFoe(InWorld, InFlags, Brigands[0]), ReadyAt(ComesAgain)
	{
		constexpr uint8 LayerOfThem = 3;
		Press(FallsDown | SlowsDown | SlowsAloft);
		SetLayer(LayerOfThem);
		Play(Standing);
		Second.Use(World.FindArt(Brigands[0].Art));
	}

	void FClassicBrigand::BeginStep(bool bHeld)
	{
		FClassicFoe::BeginStep(bHeld);
		// Held as well: a word it could not hear is lost.
		bDrinkWaits = std::exchange(bToldOfDrink, false);
	}

	void FClassicBrigand::Reflect()
	{
		static constexpr FZone AtArm{115.0f, -300.0f, 380.0f, 50.0f}, AtFoot{60.0f, -70.0f, 320.0f, 50.0f}, InBreath{300.0f, -300.0f, 550.0f, 50.0f},
			InGrasp{120.0f, -250.0f, 600.0f, 50.0f};
		Stance.bHeavy = true;
		ToPunch = WhereIn(AtArm);
		ToStamp = WhereIn(AtFoot);
		ToBreath = WhereIn(InBreath);
		ToCatch = WhereIn(InGrasp);
		if (Pieces != 0) { bGuards = true; }
		bJugOut = bBusy = false;
		Sobers(1);
		Redden();
		++OwnSteps;
	}

	void FClassicBrigand::Redden()
	{
		constexpr float InEach = 0.004166667f, Reddest = 0.5f, MostDrunk = 5000.0f, OfDrink = 0.25f;
		const float Comes = Drunk == 0 ? 1.0f : (static_cast<float>(Drunk) / -MostDrunk + 1.0f) * OfDrink + Reddest;
		const float Was = (Tint()[1] + Tint()[2]) * 0.5f;
		const float Is = std::clamp(Was < Comes ? std::min(Was + InEach, Comes) : std::max(Was - InEach, Comes), Reddest, 1.0f);
		SetTint({Tint()[0], Is, Is, Tint()[3]}, 0);
	}

	bool FClassicBrigand::LooksRight() const
	{
		constexpr int32 IsRound = 3;
		return (0.0f < Side) != (Animation() == TurningRound && TrackKey() < IsRound);
	}

	FClassicBrigand::FPoint FClassicBrigand::PlaceOf(int32 Piece) const
	{
		const FPoint& At = PlacesOfPieces[static_cast<std::size_t>(LooksRight() ? Piece : (Piece + 2) % AllPieces)];
		return {At[0] * Side + Place[0], At[1] + Place[1]};
	}

	int32 FClassicBrigand::AsksForPiece()
	{
		const uint32 Taken = Pieces | Brought;
		const auto Free = [Taken](int32 Piece) { return (Taken >> Piece & 1) != 0 ? 0 : 1; };
		if (Taken == BitOf(AllPieces) - 1u) { return NoPiece; }
		const int32 Piece = static_cast<int32>(Pick({Free(0), Free(1), Free(2), Free(3)}));
		Brought |= BitOf(Piece);
		return Piece;
	}

	FClassicFoe& FClassicBrigand::LetsFly(EClassicBrigandThing Which, const FPoint& At, int32 Delay)
	{
		std::unique_ptr<FClassicFoe> Thing = MakeClassicBrigandThing(World, Flags, Which, Delay);
		FClassicFoe& It = *Thing;
		It.Face(Side);
		It.Place = {Side * At[0] + Place[0], Place[1] + At[1]};
		World.Add(std::move(Thing));
		return It;
	}

	void FClassicBrigand::Choose()
	{
		constexpr float Close = 600.0f, NotFar = 1500.0f;
		constexpr int32 LeapsSeldom = 10;
		if (LastPlan != DoesNothing) { ReadyAt[LastPlan - 1u] = ComesAgain[LastPlan - 1u] + OwnSteps; }
		const auto May = [this](uint8 Plan) { return ReadyAt[Plan - 1u] <= OwnSteps ? ComesAgain[Plan - 1u] : 0; };
		const auto Next = [&]() -> uint8
		{
			if (const std::size_t Calls = Pick({0, May(CallsWithPieces), May(CallsWithDrink)}); Calls != 0) { return Calls == 1 ? CallsWithPieces : CallsWithDrink; }
			if (bDrinkWaits) { return HasJugFilled; }
			const float Off = OffHer();
			if (Off < Close)
			{
				static constexpr std::array<uint8, 4> Plans{FightsNear, BreathesThenCatches, Tackles, LeapsAbout};
				return Plans[Pick({May(FightsNear), May(BreathesThenCatches), May(Tackles), May(LeapsAbout) / LeapsSeldom})];
			}
			if (Off < NotFar)
			{
				static constexpr std::array<uint8, 4> Plans{GoesBreathing, LeapsAbout, ThrowsHammers, ThrowsOneHammer};
				return Plans[Pick({May(GoesBreathing), May(LeapsAbout), May(ThrowsHammers), May(ThrowsOneHammer)})];
			}
			return Pick({0, May(LeapsAbout)}) == 1 ? LeapsAbout : HasJugFilled;
		};
		LastPlan = Next();
		SetState(LastPlan);
	}

	void FClassicBrigand::Struck(FClassicCharacter* By)
	{
		constexpr int32 SobersByBlow = 100, SobersByPiece = 1000, SobersByFall = 3000;
		Missed = 0;
		if (Pieces == 0) { LoseLife(By, Collapses); }
		else
		{
			bGuards = true;
			WearsOnGuard(By);
			Hurt(By, NoState, LosesPiece);
			if (IsDead()) { SetState(Collapses); }
		}
		Sobers(State() == Collapses ? SobersByFall : State() == LosesPiece ? SobersByPiece : SobersByBlow);
	}

	bool FClassicBrigand::Carry(uint8 Number)
	{
		switch (Number)
		{
			case HasJugFilled: return HaveJugFilled();
			case FightsNear: return FightNear();
			case BreathesThenCatches: return BreatheThenCatch();
			case Tackles: return TackleHer();
			case ThrowsHammers:
			case ThrowsOneHammer:
			{
				static constexpr uint8 Moves[]{Turns, Hurls, Idles};
				constexpr int32 AllHammers = 4;
				TurnsToHer(0);
				if (Number == ThrowsHammers && Part() == 1)
				{
					if (Begins()) { Hold(Strikes | GoesUp); }
					else if (Holds() && Count == AllHammers) { Hold(0); }
				}
				return (Part() == 2 && HasRested()) || Row(Moves);
			}
			case GoesBreathing: return GoBreathing();
			case LeapsAbout:
			{
				static constexpr uint8 Moves[]{Turns, Leaps, Idles};
				TurnsToHer(0);
				if (Part() == 1)
				{
					if (Begins()) { Hold(Strikes); }
					Press(WayTo(HerX()));
				}
				return (Part() == 2 && HasRested()) || Row(Moves);
			}
			case CallsWithPieces:
			case CallsWithDrink: return Call(Number);
			case Idles: return Idle();
			case Turns:
			{
				const bool bOver = TurnsAbout(TurningRound);
				MoveBy(BrigandMoves);
				return bOver;
			}
			case Walks: return Walk();
			case Punches: return PunchHer();
			case Hurls: return Throw();
			case Rams: return Run();
			case Stamps: return StampGround();
			case HopsBack: return HopBack();
			case Catches: return CatchHer();
			case Breathes: return Breathe();
			case Leaps: return LeapAbout();
			case OffersJug: return OfferJug();
			case LosesPiece: return LosePiece();
			case Collapses: return FallDown();
			default: return false;
		}
	}

	bool FClassicBrigand::HaveJugFilled()
	{
		enum : uint8 { Waits = 1, HasWaited, HasItFilled, Rests };
		static constexpr uint8 Moves[]{Turns, Idles, DoesNothing, OffersJug, Idles};
		constexpr int32 WaitsFor = 0xB4;
		TurnsToHer(0);
		if (Part() == Waits)
		{
			if (Begins()) { Until = WaitsFor; }
			if (Until < Steps()) { Enter(Rests); }
			else if (bDrinkWaits) { Enter(HasItFilled); }
		}
		if (Part() == HasWaited) { Enter(Rests); }
		if (Part() == HasItFilled)
		{
			if (Begins()) { Hold(Strikes); }
			if (!bDrinkWaits) { Hold(0); }
		}
		if (Part() == Rests && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicBrigand::FightNear()
	{
		enum : uint8 { Chooses = 1, Hops, GoesToHer, HasGone, TurnsAgain, PunchesHer, HasPunched, StampsAtHer, Rests };
		static constexpr uint8 Moves[]{Turns, DoesNothing, HopsBack, Walks, DoesNothing, Turns, Punches, DoesNothing, Stamps, Idles};
		static constexpr FByWhere ToStampHer{0, 5, 3, 3, 3, 3, 5}, ToPunchHer{0, 1, 4, 6, 8, 3, 1}, ToGo{0, 15, 6, 4, 2, 0, 0}, ToPunchGoing{0, 0, 10, 50, 90, 100, 100};
		constexpr int32 LooksEvery = 10, GoesFor = 300, InAll = 100;
		TurnsToHer(0);
		if (Part() == Chooses)
		{
			static constexpr std::array<uint8, 4> Parts{StampsAtHer, PunchesHer, GoesToHer, Hops};
			const int32 ToHop = ToPunch == Nearest ? Missed : ToPunch == TooNear ? 3 : 0;
			Enter(Parts[Pick({ToStampHer[ToStamp], ToPunchHer[ToPunch], ToGo[ToPunch], ToHop})]);
		}
		if (Part() == Hops && Begins()) { Hold(WayBack()); }
		if (Part() == GoesToHer)
		{
			if (Begins()) { Hold(WayAhead()); }
			else if (Holds() && Steps() % LooksEvery == 0 && Pick({ToPunchGoing[ToPunch], InAll - ToPunchGoing[ToPunch]}) == 0) { Enter(TurnsAgain); }
			if (Holds() && GoesFor < Steps()) { Hold(0); }
		}
		if (Part() == HasGone) { Enter(Rests); }
		TurnsToHer(TurnsAgain);
		if (Part() == StampsAtHer) { Press(Strikes); }
		if (Part() == HasPunched) { Enter(Rests); }
		if (Part() == Rests && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicBrigand::BreatheThenCatch()
	{
		enum : uint8 { BreathesFire = 1, Waits, TurnsAgain, Grabs, Rests };
		static constexpr uint8 Moves[]{Turns, Breathes, Idles, Turns, Catches, Idles};
		constexpr int32 BreathesFor = 0x3C, WaitsFor = 0x1E;
		TurnsToHer(0);
		if (Part() == BreathesFire && Steps() < BreathesFor) { Press(Strikes); }
		if (Part() == Waits)
		{
			if (Begins()) { Until = WaitsFor; }
			if (Until < Steps()) { Enter(TurnsAgain); }
		}
		TurnsToHer(TurnsAgain);
		if (Part() == Grabs)
		{
			if (Begins() && Beyond <= ToCatch && ToCatch <= Far) { Hold(WayAhead()); }
			Press(Strikes);
		}
		if (Part() == Rests && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicBrigand::TackleHer()
	{
		enum : uint8 { Waits = 1, TurnsAgain, Hops, RunsAtHer, Rests };
		static constexpr uint8 Moves[]{Turns, Idles, Turns, HopsBack, Rams, Idles};
		constexpr int32 WaitsFor = 0x5A, RunsFor = 0x5A, RunsLonger = 0x1E;
		TurnsToHer(0);
		if (Part() == Waits)
		{
			if (Begins()) { Until = WaitsFor; }
			if (Until < Steps()) { Enter(TurnsAgain); }
		}
		TurnsToHer(TurnsAgain);
		if (Part() == Hops && Begins()) { Hold(WayBack()); }
		if (Part() == RunsAtHer)
		{
			if (Begins()) { Until = Draw() % 2 * RunsLonger + RunsFor; }
			if (Steps() <= Until) { Press(Strikes); }
		}
		if (Part() == Rests && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicBrigand::GoBreathing()
	{
		static constexpr uint8 Moves[]{Turns, Breathes, Idles};
		static constexpr FByWhere ToGoOn{0, 7, 2, 0, 0, 0, 0}, ToEnd{0, 0, 0, 0, 0, 2, 6};
		constexpr int32 LooksEvery = 10, GoesFor = 300;
		constexpr uint8 HasBegun = 1, Rests = 2;
		TurnsToHer(0);
		if (Part() == 1)
		{
			if (Begins()) { Hold(Strikes); }
			if (HasBegun < Beat() && Holds() && Steps() % LooksEvery == 0)
			{
				if (ToGoOn[ToBreath] == 0) { LetGoOf(WayAhead()); }
				else if (Pick({ToGoOn[ToBreath], 1}) == 0) { HoldToo(WayAhead()); }
				if (Pick({ToEnd[ToBreath], 3}) == 0) { Hold(0); }
				if (GoesFor < Steps()) { Hold(0); }
			}
		}
		if (Part() == Rests && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicBrigand::Call(uint8 Which)
	{
		static constexpr uint8 Moves[]{DoesNothing, Idles};
		static constexpr FPoint Come[]{{-200.0f, -300.0f}, {200.0f, -150.0f}, {-600.0f, -300.0f}, {600.0f, -150.0f}};
		enum : int32 { WithDrink = 2, WithAPiece = 3 };
		constexpr int32 WaitsFor = 0x3C;
		if (Part() == 0)
		{
			const bool bDrink = Which == CallsWithDrink;
			if (bDrink || Pieces == 0)
			{
				for (const FPoint& At : std::span(Come).first(bDrink ? 1 : std::size(Come)))
				{
					FClassicActor& She = World.Add(MakeClassicBrigandValkyrie(World, Flags, bDrink ? WithDrink : WithAPiece));
					She.Face(Side);
					She.Place = {Side * At[0] + Place[0], Place[1] + At[1]};
				}
			}
			Enter(1);
		}
		if (Part() == 1)
		{
			if (Begins()) { Until = WaitsFor; }
			if (Until < Steps()) { return true; }
		}
		return Row(Moves);
	}

	bool FClassicBrigand::Idle()
	{
		constexpr int32 SobersIdling = 29;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Play(Standing); }
			else { bOver = AnimationOver(); }
		}
		if (!bOver)
		{
			Sobers(SobersIdling);
			bBusy = true;
		}
		MoveBy(BrigandMoves);
		return bOver;
	}

	bool FClassicBrigand::Walk()
	{
		enum : uint8 { Stands, SetsOut, Goes, Stops };
		constexpr int32 IsOff = 6, FirstFoot = 6, SecondFoot = 10;
		const bool bAhead = (Presses() & AnyWay) == WayAhead();
		bool bOver = false;
		if (Beat() == Stands)
		{
			if (bAhead) { EnterBeat(SetsOut); }
			else { bOver = true; }
		}
		if (Beat() == SetsOut)
		{
			if (BeatBegins()) { Restart(Walking); }
			if (IsOff <= TrackKey()) { EnterBeat(Goes); }
		}
		if (Beat() == Goes && !bAhead && (KeyBegins(FirstFoot) || KeyBegins(SecondFoot)))
		{
			Restart(KeyBegins(FirstFoot) ? StopsFirst : StopsSecond);
			EnterBeat(Stops);
		}
		if (Animation() == Walking) { Stride(BrigandSteps); }
		if (Beat() == Stops && AnimationOver()) { bOver = true; }
		MoveBy(BrigandMoves);
		return bOver;
	}

	bool FClassicBrigand::PunchHer()
	{
		constexpr int32 AtHer = 4;
		bool bOver = false;
		if (BeatBegins()) { Restart(Punching); }
		else { bOver = AnimationOver(); }
		if (KeyBegins(AtHer)) { ++Missed; }
		if (!bOver)
		{
			StrikeWith(BrigandBlows[Punch]);
			bBusy = true;
		}
		MoveBy(BrigandMoves);
		return bOver;
	}

	bool FClassicBrigand::Throw()
	{
		enum : uint8 { Decides, ThrowsIt, WaitsForIt, CatchesIt, ThrowsOne, ThrowsOn, Ends };
		constexpr int32 LetsItGo = 10, HasThrown = 14, FirstGoes = 4, SecondGoes = 12, InARow = 4;
		constexpr FPoint FromBehind{250.0f, -300.0f}, FromOver{45.0f, -400.0f};
		bool bOver = false;
		if (Beat() == Decides) { EnterBeat(Presses(GoesUp) ? ThrowsOne : ThrowsIt); }
		if (Beat() == ThrowsIt)
		{
			if (BeatBegins())
			{
				Restart(ThrowsBack);
				bHammerOut = true;
			}
			else if (KeyBegins(HasThrown)) { EnterBeat(WaitsForIt); }
		}
		if ((Beat() == ThrowsIt || Beat() == WaitsForIt) && KeyBegins(LetsItGo)) { LetsFly(EClassicBrigandThing::HammerBack, FromBehind).Owner = this; }
		if (Beat() == WaitsForIt && !bHammerOut) { EnterBeat(CatchesIt); }
		if (Beat() == CatchesIt)
		{
			if (BeatBegins()) { Restart(CatchesBack); }
			else { bOver = AnimationOver(); }
		}
		if (Beat() == ThrowsOne)
		{
			if (BeatBegins())
			{
				Restart(ThrowsAhead);
				Count = 0;
			}
			if (AnimationOver()) { EnterBeat(ThrowsOn); }
		}
		if (Beat() == ThrowsOn && AnimationOver() && !Presses(Strikes)) { EnterBeat(Ends); }
		if ((Beat() == ThrowsOne || Beat() == ThrowsOn) && Animation() == ThrowsAhead && (KeyBegins(FirstGoes) || KeyBegins(SecondGoes)))
		{
			LetsFly(EClassicBrigandThing::Hammer, FromOver).Throw(static_cast<float>(Count % InARow * 2 + 5), -5.0f);
			++Count;
		}
		if (Beat() == ThrowsIt || Beat() == WaitsForIt) { Stance.bStandsThrough = true; }
		if (Beat() == Ends)
		{
			if (BeatBegins()) { Restart(ThrowEnds); }
			else if (AnimationOver()) { bOver = true; }
		}
		if (!bOver) { bBusy = true; }
		MoveBy(BrigandMoves);
		return bOver;
	}

	bool FClassicBrigand::Run()
	{
		enum : uint8 { SetsOff, IsOff, ComesToRest };
		constexpr int32 AtHer = 5, SmokesEvery = 5;
		bool bOver = false;
		if (Beat() == SetsOff)
		{
			if (BeatBegins()) { Restart(RunBegins); }
			else if (AnimationOver()) { EnterBeat(IsOff); }
			if (KeyBegins(AtHer)) { ++Missed; }
		}
		if (Beat() == IsOff)
		{
			if (BeatBegins()) { Restart(Running); }
			if (!Presses(Strikes)) { EnterBeat(ComesToRest); }
			Push(BrigandTackles.Gain, BrigandTackles.Most);
			if (BeatSteps() % SmokesEvery == 0) { LetsPuff(World, *this, Smoke); }
		}
		if (Beat() == ComesToRest)
		{
			if (BeatBegins()) { Restart(RunEnds); }
			else { bOver = AnimationOver(); }
		}
		if (!bOver) { StrikeWith(BrigandBlows[Tackle]); }
		MoveBy(BrigandTackles);
		return bOver;
	}

	bool FClassicBrigand::StampGround()
	{
		enum : uint8 { Rises, Waits, ComesDown };
		constexpr int32 IsRaised = 3, MostHeld = 0x31, OnGround = 2, Thud = 0x10A;
		constexpr int32 FewHeld = 20, ManyHeld = 69, MostWaves = 6, ForAWave = 10, After = 8;
		constexpr float Ahead = 190.0f, Apart = 100.0f;
		bool bOver = false;
		if (Beat() == Rises)
		{
			if (BeatBegins())
			{
				Restart(StampRises);
				Count = 0;
			}
			if (IsRaised <= TrackKey()) { EnterBeat(Waits); }
		}
		if (Beat() == Waits)
		{
			if (!Presses(Strikes) || MostHeld < Count) { EnterBeat(ComesDown); }
			else { ++Count; }
		}
		if (Beat() == ComesDown)
		{
			if (BeatBegins())
			{
				Restart(StampFalls);
				++Missed;
			}
			else { bOver = AnimationOver(); }
			if (KeyBegins(OnGround))
			{
				Sounds(Thud);
				const int32 Waves = Count < FewHeld ? 1 : ManyHeld < Count ? MostWaves : Count / ForAWave;
				for (int32 Wave = 0; Wave < Waves; ++Wave)
				{
					const float Off = static_cast<float>(Wave) * Apart;
					LetsFly(EClassicBrigandThing::Wave, {Ahead + Off, 0.0f}, Wave * After);
					if (0 < Wave) { LetsFly(EClassicBrigandThing::Wave, {Ahead - Off, 0.0f}, Wave * After); }
				}
			}
		}
		if (!bOver)
		{
			StrikeWith(BrigandBlows[Stamp]);
			bBusy = true;
		}
		MoveBy(BrigandMoves);
		return bOver;
	}

	bool FClassicBrigand::HopBack()
	{
		enum : uint8 { Rises = 1, Lands = 3 };
		static constexpr int16 InTurn[]{HopBegins, HopRises, HopRises, HopLands};
		if (Beat() == Rises && BeatBegins())
		{
			Lift(BrigandLeaps.Lifts, BrigandLeaps.MostLift);
			GoBy(BrigandLeaps);
		}
		if (Beat() == Lands && BeatBegins()) { ShakeView(Quake); }
		const bool bOver = Blown(InTurn);
		if (Rises <= Beat() && Beat() < Lands) { Press(KeepsFlying); }
		MoveBy(BrigandLeaps);
		return bOver;
	}

	bool FClassicBrigand::CatchHer()
	{
		enum : uint8 { Reaches, Closes, Raises, HasHer, Opens, Misses };
		constexpr int32 Lunges = 5, HoldsAtFirst = 300, TightFrom = 0x18, StrugglesEvery = 6, StrugglesFrom = 30, IsOpen = 4;
		constexpr float LungesBy = 25.0f, LessByStruggle = -0.3f;
		bool bOver = false, bHasHer = false;
		if (Beat() == Reaches)
		{
			StrikeWith(BrigandBlows[Catch]);
			if (BeatBegins())
			{
				Restart(CatchBegins);
				bHoldsHer = false;
				HeldFor = 0;
				HoldsFor = HoldsAtFirst;
			}
			else if (Her() != nullptr && MeetsBody(*Her()))
			{
				if (0 < Her()->Ailment(EClassicAilment::Freeze)) { Her()->Worsen(EClassicAilment::Freeze, -3); }
				if (FClassicPlayer* const She = Her()->AsPlayer()) { She->LosesIt(this); }
				EnterBeat(Closes);
			}
			else if (AnimationOver())
			{
				EnterBeat(Misses);
				++Missed;
			}
			if (KeyBegins(Lunges) && Presses(WayAhead())) { Push(LungesBy); }
		}
		if (Beat() == Closes)
		{
			bHasHer = true;
			if (BeatBegins()) { Restart(CatchCloses); }
			else if (AnimationOver()) { EnterBeat(Raises); }
		}
		if (Beat() == Raises)
		{
			bHasHer = true;
			if (BeatBegins()) { Restart(SqueezesHer); }
			if (AnimationOver()) { EnterBeat(HasHer); }
			else if (TightFrom < BeatSteps()) { ++HeldFor; }
		}
		if (Beat() == HasHer)
		{
			const FClassicPlayer* const She = Her() != nullptr ? Her()->AsPlayer() : nullptr;
			const int32 Struggles = She != nullptr ? She->Struggles() : 0;
			if (StrugglesFrom < Struggles && BeatSteps() % StrugglesEvery == 0)
			{
				HoldsFor = TruncateToInt32(static_cast<float>(HoldsFor) + static_cast<float>(Struggles - StrugglesFrom) * LessByStruggle);
			}
			bHasHer = HeldFor <= HoldsFor && Presses(Strikes);
			if (bHasHer) { ++HeldFor; }
			else
			{
				EnterBeat(Opens);
				HeldFor = 0;
			}
		}
		if (Beat() == Opens)
		{
			if (BeatBegins()) { Restart(LetsGo); }
			else { bOver = AnimationOver(); }
			bHasHer = TrackKey() < IsOpen;
		}
		if (Beat() == Misses)
		{
			if (BeatBegins()) { Restart(CatchMisses); }
			else if (AnimationOver()) { bOver = true; }
		}
		if (bHasHer) { HoldHer(); }
		else if (std::exchange(bHoldsHer, false) && Her() != nullptr)
		{
			constexpr int32 MakesDizzy = 2;
			StrikeNow(BrigandBlows[LettingGo], *Her());
			Her()->Worsen(EClassicAilment::Dizzy, MakesDizzy);
			Her()->bHidden = false;
		}
		MoveBy(BrigandMoves);
		return bOver;
	}

	void FClassicBrigand::HoldHer()
	{
		constexpr int32 SqueezesEvery = 60;
		Stance.bHarmless = true;
		const bool bFirst = !std::exchange(bHoldsHer, true);
		if (Her() == nullptr) { return; }
		const bool bSqueezes = 0 < HeldFor && (HeldFor - 1) % SqueezesEvery == 0;
		HoldInHand(*Her(), bFirst ? &BrigandBlows[Catch] : bSqueezes ? &BrigandBlows[Squeeze] : nullptr, bFirst);
	}

	bool FClassicBrigand::Drink(bool bThenLeaps)
	{
		enum : uint8 { Tips, Lowers = 2, IsReady };
		constexpr int32 Mouth = 6, Draught = 1200, MostDrunk = 5000;
		bool bOver = false;
		if (Beat() == Tips)
		{
			if (BeatBegins()) { Restart(DrinkBegins); }
			else if (AnimationOver()) { EnterBeat(Lowers); }
			if (Beat() == Tips && KeyBegins(1, Mouth)) { Drunk = std::min(Drunk + Draught, MostDrunk); }
		}
		if (Beat() == Lowers)
		{
			if (BeatBegins()) { Restart(DrinkEnds); }
			else if (AnimationOver())
			{
				if (bThenLeaps) { EnterBeat(IsReady); }
				else { bOver = true; }
			}
		}
		if (Beat() == IsReady)
		{
			if (BeatBegins()) { Restart(LeapsAfterDrink); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(BrigandMoves);
		if (bOver) { bHasDrunk = true; }
		else { bBusy = true; }
		return bOver;
	}

	bool FClassicBrigand::Breathe()
	{
		enum : uint8 { DrawsIn, Kindles, Stands, SetsOut, Goes, Stops, Ends };
		constexpr int32 BeginsFor = 0x1E, FlameEvery = 4, SobersByFlame = 80;
		if (!bHasDrunk)
		{
			if (Drink(false)) { EnterBeat(DrawsIn); }
			else { MoveBy(BrigandMoves); }
			return false;
		}
		const bool bAhead = (Presses() & AnyWay) == WayAhead();
		bool bOver = false;
		if (Beat() == DrawsIn)
		{
			if (BeatBegins())
			{
				Restart(BreathBegins);
				Count = 0;
			}
			else if (AnimationOver()) { EnterBeat(Kindles); }
		}
		if (Beat() == Kindles)
		{
			Play(Breathing);
			if (BeginsFor <= BeatSteps()) { EnterBeat(Stands); }
		}
		if (Beat() == Stands)
		{
			Play(Breathing);
			if (bAhead) { EnterBeat(SetsOut); }
			if (!Presses(Strikes)) { EnterBeat(Ends); }
		}
		if (Beat() == SetsOut)
		{
			if (BeatBegins()) { Restart(WalksBreathing); }
			else if (AnimationOver()) { EnterBeat(Goes); }
		}
		if (Beat() == Goes && (!bAhead || !Presses(Strikes)) && AnimationOver()) { EnterBeat(Stops); }
		if (Animation() == WalksBreathing) { Stride(BrigandStepsAflame); }
		if (Beat() == Stops)
		{
			if (BeatBegins()) { Restart(StopsBreathing); }
			else if (AnimationOver())
			{
				EnterBeat(Stands);
				return false;
			}
		}
		if (Beat() == Ends)
		{
			if (BeatBegins()) { Restart(BreathEnds); }
			else { bOver = AnimationOver(); }
		}
		if ((Animation() == Breathing || Animation() == WalksBreathing || Animation() == StopsBreathing) && Count % FlameEvery == 0)
		{
			constexpr float Highest = -0.17453292f, Lowest = 0.08726646f, Smallest = 0.75f;
			FClassicFoe& Flame = LetsFly(EClassicBrigandThing::Flame, {});
			Flame.Place = MarkedPoint().value_or(FPoint{});
			Flame.Turn = Between(Highest, Lowest);
			Flame.Scale[0] = Flame.Scale[1] = Between(Smallest, 1.0f);
			Sobers(SobersByFlame);
		}
		++Count;
		if (bOver) { bHasDrunk = false; }
		MoveBy(BrigandMoves);
		return bOver;
	}

	void FClassicBrigand::BeginLeap()
	{
		struct FLeap { float Across, Up, Down; int32 Steps; };
		static constexpr std::array<FLeap, 4> InTurn{{{130.0f, -1200.0f, 1200.0f, 45}, {-130.0f, -1200.0f, 1200.0f, 45}, {350.0f, -1800.0f, 1800.0f, 50},
			{-350.0f, -1800.0f, 1800.0f, 50}}};
		constexpr float MostAcross = 750.0f;
		const FLeap& Goes = InTurn[static_cast<std::size_t>(Count) % InTurn.size()];
		const bool bLast = Count == LastLeap;
		const float Off = OffTo(HerX()) * SideOf(HerX());
		float Across = Off <= MostAcross ? -MostAcross : MostAcross;
		if (-MostAcross <= Off && Off <= MostAcross)
		{
			Across = World.Around(HerX()) - Place[0];
			if (!bLast) { Across += Side * Goes.Across; }
			Across += static_cast<float>(Goes.Steps) * (Her() != nullptr ? Her()->Speed[0] : 0.0f) * 0.5f;
		}
		Bends = {{{{}, {Across, Goes.Up}, Goes.Steps}, {{Across, 0.0f}, {0.0f, Goes.Down}, 0}}};
		if (bLast)
		{
			Bends[0].Steps = TruncateToInt32(static_cast<float>(Goes.Steps) * 2.5f);
			Bends[0].Goes[1] = Goes.Up * 2.5f;
			Bends[1].Goes[1] = Goes.Down * 4.5f;
		}
		LastOnCurve = {};
	}

	bool FClassicBrigand::LeapAbout()
	{
		enum : uint8 { Crouches, IsUp, Lands, LandsLast };
		constexpr int32 OnGround = 1;
		if (!bHasDrunk)
		{
			if (Drink(true)) { EnterBeat(Crouches); }
			else { StrikeWith(BrigandBlows[Leap]); }
			return false;
		}
		bool bOver = false;
		if (Beat() == Crouches)
		{
			if (BeatBegins())
			{
				Restart(LeapBegins);
				Count = 0;
			}
			else if (AnimationOver()) { EnterBeat(IsUp); }
		}
		if (Beat() == IsUp)
		{
			bNear = true;
			if (BeatBegins())
			{
				Restart(Leaping);
				BeginLeap();
			}
			if (BeatSteps() < Bends[0].Steps)
			{
				const FPoint At = PlaceOnCurve(Bends, BeatSteps() + 1);
				Place = {At[0] - LastOnCurve[0] + Place[0], At[1] - LastOnCurve[1] + Place[1]};
				LastOnCurve = At;
			}
			else
			{
				if (Count < LastLeap)
				{
					++Count;
					EnterBeat(Lands);
				}
				else { EnterBeat(LandsLast); }
				if (Her() != nullptr && !Her()->IsOffGround()) { Her()->Speed[0] *= 0.0f; }
			}
		}
		if (Beat() == Lands || Beat() == LandsLast)
		{
			if (BeatBegins()) { Restart(Beat() == Lands ? LeapLands : LeapsEnd); }
			else if (AnimationOver())
			{
				if (Beat() == Lands)
				{
					EnterBeat(IsUp);
					return false;
				}
				bOver = true;
			}
			if (KeyBegins(OnGround)) { LetsFly(EClassicBrigandThing::Landing, {}); }
		}
		if (bOver) { bHasDrunk = false; }
		else { StrikeWith(BrigandBlows[Leap]); }
		return bOver;
	}

	bool FClassicBrigand::OfferJug()
	{
		enum : uint8 { TakesItOut, HoldsItOut, PutsItBack };
		bool bOver = false;
		if (Beat() == TakesItOut)
		{
			if (BeatBegins()) { Restart(JugComesOut); }
			else if (AnimationOver()) { EnterBeat(HoldsItOut); }
		}
		if (Beat() == HoldsItOut)
		{
			if (Presses(Strikes)) { bJugOut = true; }
			else { EnterBeat(PutsItBack); }
		}
		if (Beat() == PutsItBack)
		{
			if (BeatBegins()) { Play(JugGoesBack); }
			else { bOver = AnimationOver(); }
		}
		if (!bOver) { bBusy = true; }
		MoveBy(BrigandMoves);
		return bOver;
	}

	void FClassicBrigand::BeginsStruck(int16 Index)
	{
		FaceStriker();
		Restart(Index);
		bJugOut = bBusy = bHasDrunk = bHoldsHer = bHammerOut = false;
	}

	bool FClassicBrigand::LosePiece()
	{
		constexpr int32 ItFalls = 1;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { BeginsStruck(Reeling); }
			else { bOver = AnimationOver(); }
			if (KeyBegins(ItFalls) && Pieces != 0) { DropPiece(); }
		}
		MoveBy(BrigandMoves);
		return bOver;
	}

	void FClassicBrigand::DropPiece()
	{
		const auto Has = [this](int32 Piece) { return (Pieces & BitOf(Piece)) != 0 ? 1 : 0; };
		const int32 Piece = static_cast<int32>(Pick({Has(0), Has(1), Has(2), Has(3)}));
		Pieces &= static_cast<uint8>(~BitOf(Piece));
		FClassicFoe& Shield = LetsFly(EClassicBrigandThing::Shield, {});
		Shield.Place = PlaceOf(Piece);
		const float Ahead = Between(2.0f, 5.0f);
		Shield.Throw(Ahead, -Between(8.0f, 12.0f));
	}

	bool FClassicBrigand::FallDown()
	{
		enum : uint8 { Topples, Lies, Ends };
		constexpr int32 LiesFor = 0x3C;
		bool bOver = false;
		if (Beat() == Topples)
		{
			if (BeatBegins())
			{
				BeginsStruck(Toppling);
				while (IsDead() && Pieces != 0) { DropPiece(); }
			}
			else if (AnimationOver()) { EnterBeat(Lies); }
		}
		if (Beat() == Lies)
		{
			if (BeatBegins()) { Play(LiesDown); }
			if (LiesFor <= BeatSteps()) { EnterBeat(Ends); }
		}
		if (Beat() == Ends)
		{
			if (BeatBegins()) { Play(IsDead() ? SinksDown : GetsUp); }
			else if (AnimationOver())
			{
				bOver = true;
				if (IsDead()) { SetState(StaysDead); }
			}
		}
		MoveBy(BrigandMoves);
		return bOver;
	}

	void FClassicBrigand::ShowUnder(bool)
	{
		constexpr int32 LastOver = 3;
		const int16 Is = Animation();
		const int16 Behind = Is == CatchCloses ? CatchBehind : Is == SqueezesHer ? SqueezesBehind : Is == LetsGo && TrackKey() <= LastOver ? LetsGoBehind : int16{0};
		bShowsBehind = Behind != 0;
		if (bShowsBehind) { Second.Change(Behind); }

		// The tracks that show its pieces, four in a row: how far before the fourth the first is in each animation that has them.
		static constexpr std::array<uint8, IsFrozen + 1> Before{2, 2, 2, 2, 2, 3, 2, 2, 2, 3, 2, 2, 3, 2, 3, 2, 2, 2, 3, 3, 3, 3, 2, 2, 2, 1, 2, 3, 2, 2, 1, 1, 2, 3,
			2, 3, 2, 2, 3, 2, 3, 3, 3, 3, 2, 3};
		constexpr uint64 ShowPieces = 0x2F5BFFFFFFFF;
		if (Is < 0 || IsFrozen < Is || (ShowPieces >> Is & 1) == 0) { return; }
		const uint32 Seen = LooksRight() ? Pieces : Pieces >> 2 | (Pieces & 3u) << 2;
		for (int32 Piece = 0; Piece < AllPieces; ++Piece)
		{
			Picture.Sprite.ShowTrack(AllPieces - Before[static_cast<std::size_t>(Is)] + Piece, (Seen >> Piece & 1) != 0);
		}
	}

	void FClassicBrigand::ShowOver(bool bHeld)
	{
		struct FInHand { int32 Whose; FPoint At; };
		static constexpr FInHand InHand[]{{6, {-20.0f, 80.0f}}, {0x16, {-15.0f, 30.0f}}, {0x1F, {-20.0f, 50.0f}}, {0x37, {-40.0f, 80.0f}}, {0x42, {-25.0f, 90.0f}}};
		constexpr float ViewOver = 120.0f, ShareOfWay = 0.05f;
		if (bShowsBehind)
		{
			ShowWith(Second, {}, bHeld);
			if (Her() != nullptr) { Second.Sprite.DisplayList = Her()->LayerShown(); }
		}
		if (!bHoldsHer || Her() == nullptr) { return; }
		std::optional<FPoint> Hand = MarkedPoint();
		if (Hand)
		{
			const auto Off = std::ranges::find(InHand, Her()->Character(), &FInHand::Whose);
			if (Off != std::end(InHand)) { Hand = FPoint{Off->At[0] * Side + (*Hand)[0], Off->At[1] + (*Hand)[1]}; }
		}
		Hers = ShownInHand(*Her(), -Side, Hand, bHeld);
		if (World.Fight != nullptr) { World.Fight->LookTo({.At = {Place[0], Place[1] - ViewOver}, .Share = ShareOfWay}); }
	}

	FClassicBrigand* FindClassicBrigand(const FClassicWorld& World)
	{
		for (const auto& Actor : World.Listed())
		{
			const FClassicCharacter* const Each = Actor->AsCharacter();
			const FClassicFoe* const Foe = Each != nullptr ? Each->AsFoe() : nullptr;
			if (Foe != nullptr && Foe->Kind() == ClassicFoeKinds::Brigand) { return static_cast<FClassicBrigand*>(Actor); }
		}
		return nullptr;
	}

	std::unique_ptr<FClassicFoe> MakeClassicBrigand(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicBrigand>(World, Flags);
	}
}

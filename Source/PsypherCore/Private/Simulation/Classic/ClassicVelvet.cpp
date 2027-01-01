#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicSwing.h"
#include "Simulation/Classic/ClassicLinkChain.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles Art{"VELBET.MBP", "VELBET.FTP"}, ChainArt{"VELBET.MBP", "VELBET_CHAIN.FTP"},
			UnarmedArt{"VELBET_NOARMSPLAYER.MBS", "VELBET_NOARMSPLAYER.FTX"};
		constexpr FClassicIconFiles SignFiles{{"VELBET_ICON.MBS", "VELBET_ICON.FTX"}, -14};

		constexpr FClassicPace VelvetPace{{2.0f, 2.0f}, {10.0f, 12.0f}, 2.0f, 0.7f, 32.0f, 0.5f};

		constexpr FClassicKind VelvetKind{.Life = 60, .Firmness = 100, .Unrest = 3, .Halt = 60, .Nature = 5, .Character = 0x42};

		using FSkill = FClassicSkill;
		constexpr FSkill First{8, 4, 0, 4, 4, 0, 100.0f, {-5.0f, 0.0f}, {-10.0f, -10.0f}, 2, 0x15};
		constexpr FSkill Second{10, 4, 0, 4, 4, 0, 100.0f, {-5.0f, 0.0f}, {-10.0f, -10.0f}, 5, 0x15};
		/** The third blow strikes thrice, and takes its power once. */
		constexpr FSkill Third[]{{6, 4, 0, 4, 4, 0, 100.0f, {-3.0f, 0.0f}, {-10.0f, -10.0f}, 8, 0x15},
			{6, 4, 0, 4, 4, 0, 100.0f, {-3.0f, 0.0f}, {-10.0f, -10.0f}, 0, 0x15}, {10, 4, 0, 4, 4, 0, 100.0f, {-3.0f, 0.0f}, {-10.0f, -10.0f}, 0, 0x15}};
		/** The last with a way held, and without: each strikes on after its first. */
		constexpr FSkill Onward[]{{6, 0, 0, 4, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -15.0f}, 13, 0x15, 0x21},
			{10, 0, 90, 8, 20, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -15.0f}, 0, 0x15, 0x1}};
		constexpr FSkill Standing[]{{15, 0, 90, 15, 15, 0, 100.0f, {0.0f, 0.0f}, {-5.0f, -20.0f}, 13, 0x15, 0x21},
			{15, 0, 90, 15, 15, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x15, 0x21}};
		constexpr FSkill AirFirst{8, 4, 0, 8, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 2, 0x15};
		constexpr FSkill AirSecond{10, 4, 0, 8, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 5, 0x15};
		constexpr FSkill AirThird{10, 0, 0, 10, 10, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 13, 0x15, 0x21};
		constexpr FSkill LowFirst{8, 12, 0, 8, 8, 0, 100.0f, {0.0f, 0.0f}, {-10.0f, -20.0f}, 30, 0x15};
		constexpr FSkill LowSecond{10, 12, 120, 8, 8, 0, 100.0f, {0.0f, 0.0f}, {-10.0f, -20.0f}, 0, 0x15, 0x81};
		constexpr FSkill Upward{5, 0, 20, 4, 4, 0, 100.0f, {0.0f, 0.0f}, {0.0f, 0.0f}, 10, 0x15};
		constexpr FSkill ChainBlow{40, 4, 180, 20, 20, 0, 100.0f, {0.0f, 0.0f}, {-10.0f, -20.0f}, 50, 0x1A, 0x21};

		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		constexpr float Leap = 16.0f;
		/** The way that is asked as she springs, and as she is in the air. */
		constexpr float SpringPush = 2.0f, SpringMost = 10.0f, AirPush = 0.2f, AirMost = 12.0f, StrikingMost = 4.0f, AirSlows = 0.3f;
		/** Swinging by her chain she keeps so much of her speed each step, and flings herself off it with so much. */
		constexpr float KeepsAcross = 0.925f, KeepsDown = 0.875f, FlingsOff = 10.0f;
		constexpr uint16 SwingsFor = 0x14;
		constexpr float StrikeSlows = 0.2f, LowSlows = 0.5f;
		/** So many of the third blow in the air meet someone, and she is through with it. */
		constexpr int32 AirThirdMeets = 5;
		/** With the quicker blows: the step from which each may be broken off whatever it met. */
		constexpr int32 UpBreaksFrom = 99, LowBreaksFrom = 0x3C;
		/** The strike held so long lets her chain out, while it is the guard's too. */
		constexpr int32 HeldLong = 0x14;
		/** She winds it so long, and it leaves her hand at a step of the throw; unseen she only shows it for so long. */
		constexpr uint16 WindsFor = 0x2B, ThrownAt = 0x10, ShowsFor = 0x59;
		constexpr int32 AuraShows = 0x2B, AuraSound = 0xC4;
		constexpr uint8 AuraGains = 8;
	}

	/**
	 * Velvet: quick on her feet, she leaps twice and swings herself on by her chain, strikes three blows and one of two last ones,
	 * and has no guard: her strike held lets the chain out, which finds foe after foe before her.
	 */
	class FClassicVelvet : public FClassicPlayer
	{
	public:
		FClassicVelvet(FClassicWorld& InWorld, FClassicPad& InPad, const FClassicFlags& InFlags, const FClassicArtFiles& Body = Art)
			: FClassicPlayer(InWorld, InPad, InFlags, VelvetPace, VelvetKind, SignFiles)
		{
			const FClassicArt Mine = World.FindArt(Art);
			UseArt(World.FindArt(Body));
			for (FClassicPicture* Each : Beneath) { Each->Use(Mine); }
			Aura.Set(AuraShows);
		}

		std::span<FClassicPicture* const> Under() override { return Beneath; }

	private:
		/** The animations of her art. */
		enum EShows : int16
		{
			Stands = 0x02, LooksUp = 0x03, SeesUp = 0x04, LooksBack = 0x05, TurnsRound = 0x06, TurnEnds = 0x07,
			Staggers = 0x08, FliesBack = 0x09, FallsBack = 0x0A, LandsBack = 0x0B, LiesBack = 0x0C, RisesAgain = 0x0D, IsFrozen = 0x0E,
			SpentOut = 0x0F, SpentEnds = 0x10, Springs = 0x11, GoesUp = 0x13, Sinks = 0x14, ComesDown = 0x15, LandsOn = 0x16, LandsLow = 0x17,
			SpringsAgain = 0x18, Swings = 0x19, SwingHook = 0x1A, FlingsHerself = 0x1B,
			AirStrikesFirst = 0x1C, AirEndsFirst = 0x1D, AirStrikesSecond = 0x1E, AirEndsSecond = 0x1F, AirStrikesThird = 0x20,
			StrikesFirst = 0x21, EndsFirst = 0x22, StrikesSecond = 0x23, EndsSecond = 0x24, StrikesThird = 0x25, EndsThird = 0x26,
			StrikesOnward = 0x27, StrikesStanding = 0x28, StrikesUp = 0x29, WindsChain = 0x2A, LetsWindingBe = 0x2C, ThrowsChain = 0x2D, DrawsChainIn = 0x2E,
			SetsOut = 0x2F, SetsOutTurned = 0x30, Walking = 0x31, Running = 0x32, StopsWalk = 0x33, StopsRun = 0x34,
			RaisesStone = 0x35, HoldsStone = 0x36, HoldsStoneUp = 0x37, LowersStone = 0x38, CastsSpell = 0x39,
			GoesDown = 0x3A, GetsUp = 0x3B, GetsUpEarly = 0x3C, Crouched = 0x3D, StrikesLow = 0x3E, TurnsLow = 0x3F,
			OpensHerBag = 0x40, LooksIntoBag = 0x41, TakesThing = 0x42, HoldsThing = 0x43, ClosesBag = 0x44, PutsItDown = 0x46, PlantsSeed = 0x47,
			ThrowsIt = 0x48, Bites = 0x49, Chews = 0x4A, IsDone = 0x4B, Pours = 0x4C, PoursOut = 0x4D, Drinks = 0x4E, DrinksOn = 0x4F, HasDrunk = 0x50,
			StepsBack = 0x68
		};
		static constexpr uint8 ThrowsHerChain = FClassicLinkChain::WhileShe;

		const FMoves& OwnMoves() const override
		{
			static constexpr FMoves Mine{EShows::Stands, ComesDown, LandsOn, LandsLow, {RaisesStone, HoldsStone, LowersStone}, {SpentOut, SpentEnds},
				EShows::Staggers, {FliesBack, FallsBack, LandsBack, LiesBack, RisesAgain}, IsFrozen,
				{OpensHerBag, LooksIntoBag, ClosesBag, TakesThing, HoldsThing}, {Bites, Chews, IsDone}, ThrowsIt, PutsItDown, PutsItDown, PlantsSeed, ClosesBag,
				{EShows::Drinks, EShows::DrinksOn, HasDrunk}, {EShows::Pours, PoursOut}, 12, 9, 9,
				{41.0f, -164.0f}, {41.0f, -164.0f}, {RaisesStone, HoldsStoneUp, LowersStone}, CastsSpell, 0x21,
				{GoesDown, Crouched, GetsUp, GetsUpEarly, TurnsLow}, 8};
			return Mine;
		}
		FPoint PhozonsGoTo() const override { return MarkedPoint().value_or(Place); }
		int32 StoneLooks(int32 Level) const override
		{
			static constexpr std::array<int32, 6> From{0, 11, 16, 21, 27, 34};
			return static_cast<int32>(std::ranges::upper_bound(From, Level) - From.begin());
		}
		int32 HoldsFor(int32 Animation) const override;
		const FDining* Dining() const override
		{
			static constexpr FDining Mine{{0x53, 0x52, 0x53, 0x55, 0x58}, 0x59, 0x5A, {{{0x5E, 0x5F, 0x60}, {0x61, 0x62, 0x63}, {0x64, 0x65, 0x66}}},
				{0x57, -1, 0x54, -1, 0x52, 0x53}};
			return &Mine;
		}
		const FTalking& Talking() const override
		{
			static constexpr FMood Listens{EShows::Stands, EShows::Stands, 0x6A, 0x69, -1};
			static constexpr FTalking Mine{.Moods{{Listens, {0x6D, 0x6B, 0x6C, 0x6B, 0x6E}, {0x71, 0x6F, 0x70, 0x6F, 0x72}, Listens, Listens}},
				.StepsBack = EShows::StepsBack, .TurnsRound = -1, .TurnsOnly = -1, .bAnew = true, .bLeavesTalking = true};
			return Mine;
		}
		int32 StopsBy(int32 Now) const override { return Now == Running ? StopsRun : Now == Walking ? StopsWalk : -1; }

		std::optional<FThrownOut> ThrownOut() const override
		{
			if (State() != ThrowsHerChain) { return std::nullopt; }
			return FThrownOut{Chain != nullptr ? Chain->Tip() : std::nullopt};
		}
		EClassicButton GuardsBy() const override { return EClassicButton::VelvetHolds; }
		bool GuardsFromCrouch() const override { return false; }
		bool WalksOut() override
		{
			const bool bWalks = FClassicPlayer::WalksOut();
			if (!bWalks && OnGround()) { Slow(1.0f); }
			return bWalks;
		}

		void Does() override;
		void Move() override
		{
			FClassicPlayer::Move();
			Swing.Carry(*this);
		}
		/** Swinging she is stopped by a floor she meets, but stays as high as she was. */
		void MeetsFloor(const FPoint& At) override
		{
			if (State() != ClassicDoes::Leaps || Part() != SwingsOn) { return FClassicPlayer::MeetsFloor(At); }
			Swing.bOn = false;
			Place[0] = LastPlace[0];
			Speed[0] = 0.0f;
		}
		void Prepare(bool bHeld) override
		{
			FClassicPlayer::Prepare(bHeld);
			if (Swing.bOn) { ShowAlone(Swing.Ready(), Swing.Hook, Side < 0.0f, bHeld); }
		}
		void ShowUnder(bool bHeld) override;
		void ShowOver(bool bHeld) override
		{
			FClassicPlayer::ShowOver(bHeld);
			const std::optional<FPoint> Holds = Chain != nullptr ? MarkedPoint() : std::nullopt;
			if (Holds) { Chain->MovesWith(*Holds); }
		}

		void StandsOrGoes();
		void StandsStill();
		void Turns();
		void Goes();
		/** What she turns to, by the state or the blow upward; false when it is nothing (or to walk, unless that counts too). */
		bool TurnsAway(uint8 Bars, bool bWalkToo = false);
		void Leaps();
		void SpringsUp();
		void InTheAir();
		void SwingsHerself();
		void StrikesInAir();
		void StrikesOnGround();
		/** What a blow of her row comes to, and the parts that follow it; false when it goes on. */
		bool Takes(EBlow Comes, uint8 Over, uint8 Follows);
		/** A blow of the row has ended: she may turn to anything. */
		void EndsBlow(int32 Shows);
		void TurnsOrSlows()
		{
			if (!TurnTo(TurnsTo(0))) { Slow(1.0f); }
		}
		void StrikesLast(int32 Shows, const FSkill (&Skills)[2], int32 From, bool bFollows, int32 Lesson);
		void StrikesFromLow();
		void WaitsForStrike();
		void LetsChainOut();
		void ThrowsChainOut();

		void StrikesUpward()
		{
			SetState(ClassicDoes::Strikes);
			Enter(PartUpward);
		}
		/** The way ahead held she is faster that way, the way back slower. */
		void SteersInAir(float By, float Most)
		{
			if (AsksAhead()) { Push(By, Most); }
			if (AsksBack()) { Slow(AirSlows); }
		}
		/** Turned to the way back when that is asked, her speed with her. */
		void WheelsInAir()
		{
			if (AsksBack())
			{
				Face(-Side);
				Speed[0] = Side * std::fabs(Speed[0]);
			}
			if (AsksAhead()) { Push(AirPush, AirMost); }
		}

		enum EStandPart : uint8 { Stays, IsTurning, IsSettingOut, GoesOn, Stops };
		enum ELeapPart : uint8 { Readies, SpringsOff, Airborne, TouchesDown, StrikesAloft, SwingsOn };
		enum ELeaps : uint8 { FirstLeap, SecondLeap, HasSwung };
		enum EStrikePart : uint8 { Chooses, PartUpward, PartFirst, AfterFirst, PartSecond, AfterSecond, PartThird, AfterThird, PartOnward, PartStanding };
		enum EChainPart : uint8 { Winds, LetsBe, PartThrows, PartShows, PartDrawsIn };
		enum ECrouchPart : uint8 { StaysLow = 1, RisesUp = 2 };

		uint8 LeapNow = FirstLeap;
		int32 ThirdMet = 0;
		bool bShowsAura = false;
		uint8 AuraLight = 0;
		FClassicLinkChain* Chain = nullptr;
		/** What tells her chain that she is there still. */
		const std::shared_ptr<const void> Presence = std::make_shared<int32>(0);
		FClassicSwing Swing;
		FClassicPicture Aura;
		std::array<FClassicPicture*, 2> Beneath{&Aura, &Swing.Picture};
	};

	int32 FClassicVelvet::HoldsFor(int32 Animation) const
	{
		struct FHold { int16 Of; int16 Steps; };
		static constexpr FHold Holds[] = {{EShows::Staggers, 0xF}, {RisesAgain, 0x2C}, {LandsOn, 0xC}, {LandsLow, 0xA}, {EndsFirst, 8}, {EndsSecond, 8},
			{EndsThird, 8}, {EShows::StrikesOnward, 0x45}, {EShows::StrikesStanding, 0x38}, {StrikesUp, 0x59}, {LetsWindingBe, 0x10}, {DrawsChainIn, 0x19},
			{LowersStone, 0x14}, {GoesDown, 8}, {GetsUp, 8}, {GetsUpEarly, 6}, {StrikesLow, 0x2A}, {TurnsLow, 8}, {ClosesBag, 0xD}, {0x45, 4},
			{PutsItDown, 0x19}, {PlantsSeed, 0x1D}, {ThrowsIt, 0x2E}, {IsDone, 0x2D}, {PoursOut, 0x17}, {HasDrunk, 0x24}};
		const FHold* const Found = std::ranges::find(Holds, Animation, [](const FHold& Each) { return static_cast<int32>(Each.Of); });
		return Found != std::end(Holds) ? Found->Steps : 0;
	}

	void FClassicVelvet::Does()
	{
		switch (State())
		{
			case ClassicDoes::Stands:
				if (IsSpent() || 0 < Ailment(EClassicAilment::Dizzy)) { break; }
				return StandsOrGoes();
			case ClassicDoes::Leaps: return Leaps();
			case ClassicDoes::Crouches: return CrouchesAsMost();
			case ClassicDoes::StrikesLow: return StrikesFromLow();
			case ClassicDoes::Guards: return WaitsForStrike();
			case ClassicDoes::Strikes: return StrikesOnGround();
			case ThrowsHerChain: return LetsChainOut();
			default: break;
		}
		FClassicPlayer::Does();
	}

	void FClassicVelvet::ShowUnder(bool bHeld)
	{
		FClassicPlayer::ShowUnder(bHeld);
		if (!bShowsAura) { EndsSound(AuraSound); }
		AuraLight = static_cast<uint8>(std::exchange(bShowsAura, false) ? AuraLight + AuraGains : AuraLight - AuraGains);
		if (AuraLight == 0) { return; }
		Aura.Sprite.Colours[0].A = Aura.Sprite.ColourTargets[0].A = AuraLight;
		ShowAlone(Aura, Place, Side < 0.0f, bHeld);
	}

	bool FClassicVelvet::TurnsAway(uint8 Bars, bool bWalkToo)
	{
		const ETurn To = TurnsTo(Bars);
		if (To == ETurn::Strikes && TapsUpward())
		{
			StrikesUpward();
			return true;
		}
		return (To != ETurn::Walks || bWalkToo) && TurnTo(To);
	}

	void FClassicVelvet::StandsStill()
	{
		enum : uint8 { Ahead, Raises, SeesAbove, Lowers };
		if (Beat() == Ahead)
		{
			Play(EShows::Stands);
			if (Asks(AskUp)) { EnterBeat(Raises); }
		}
		if (Beat() == Raises)
		{
			Play(LooksUp);
			if (AnimationOver()) { EnterBeat(SeesAbove); }
		}
		if (Beat() == SeesAbove)
		{
			Play(SeesUp);
			if (!Asks(AskUp)) { EnterBeat(Lowers); }
		}
		if (Beat() == Lowers)
		{
			Play(LooksBack);
			if (AnimationOver()) { EnterBeat(Ahead); }
		}
		Gait = 0;
		if (!OnGround()) { return SetState(ClassicDoes::Falls); }
		if (TurnsAway(0)) { return; }
		if (AsksAhead()) { Enter(IsSettingOut); }
		if (AsksBack()) { Enter(IsTurning); }
		Slow(1.0f);
	}

	void FClassicVelvet::Turns()
	{
		enum : uint8 { ComesRound, SetsOff, Ends };
		if (Beat() == ComesRound)
		{
			if (Begins()) { Face(-Side); }
			Play(TurnsRound);
			if (AnimationOver()) { EnterBeat(AsksAhead() ? SetsOff : Ends); }
		}
		if (Beat() == SetsOff)
		{
			Play(SetsOutTurned);
			if (AnimationOver()) { Enter(GoesOn); }
		}
		else if (Beat() == Ends)
		{
			Play(TurnEnds);
			if (AnimationOver())
			{
				ComesToRest();
				Enter(Stays);
			}
		}
		if (!TurnsAway(0)) { Slow(1.0f); }
		if (!OnGround()) { SetState(ClassicDoes::Falls); }
	}

	void FClassicVelvet::Goes()
	{
		constexpr uint8 Barred = BarBags;
		const auto IsOnHerWay = [this] { return TurnsAway(Barred) || AsksAhead(); };
		if (Part() == IsSettingOut)
		{
			Play(SetsOut);
			if (AnimationOver()) { Enter(GoesOn); }
			else if (!IsOnHerWay())
			{
				Sounds(0);
				Enter(Stops);
			}
			if (!OnGround()) { SetState(ClassicDoes::Falls); }
		}
		if (Part() == GoesOn)
		{
			if (Beat() == 0)
			{
				if (BeatBegins()) { Restart(Gait == 0 ? Walking : Running); }
				if (Gait == 0 && MostSpeed(0) <= std::fabs(Speed[0]))
				{
					Gait = 1;
					EnterBeat(0);
					Again();
				}
				if (!IsOnHerWay()) { Enter(Stops); }
			}
			if (!OnGround()) { SetState(ClassicDoes::Falls); }
		}
		if (Part() != Stops) { return; }
		ComesToRest();
		Play(Gait == 0 ? StopsWalk : StopsRun);
		if (AnimationOver()) { Enter(Stays); }
		if (!TurnsAway(Barred, true)) { Slow(1.0f); }
		if (!OnGround()) { SetState(ClassicDoes::Falls); }
	}

	void FClassicVelvet::StandsOrGoes()
	{
		Rest();
		if (Part() == Stays) { StandsStill(); }
		if (Part() == IsTurning) { Turns(); }
		Goes();
		if (OnGround() && Speaks()) { SetState(ClassicDoes::Speaks); }
	}

	void FClassicVelvet::SpringsUp()
	{
		if (LeapNow == SecondLeap)
		{
			Play(SpringsAgain);
			Speed = {std::fabs(Speed[0]) * Side, 0.0f};
			Lift(-Leap, Leap);
			Enter(Airborne);
		}
		else if (LeapNow == FirstLeap)
		{
			Play(Springs);
			if (AnimationOver())
			{
				Speed[1] = 0.0f;
				Lift(-Leap, Leap);
				Enter(Airborne);
			}
			else { bMeetsFloors = false; }
		}
		SteersInAir(SpringPush, SpringMost);
	}

	void FClassicVelvet::InTheAir()
	{
		enum : uint8 { Rises, ComesOver };
		const auto StrikesOrFalls = [this]
		{
			if (Asks(AskStrike) && !IsSpent()) { Enter(StrikesAloft); }
			else if (Fall(Gravity, MostFall)) { Enter(TouchesDown); }
		};
		if (LeapNow == FirstLeap)
		{
			if (Beat() == Rises)
			{
				if (BeatBegins()) { Restart(Animation() == Springs || Animation() == SpringsAgain ? GoesUp : EShows::Sinks); }
				if (0.0f < Speed[1]) { EnterBeat(ComesOver); }
			}
			if (Beat() == ComesOver) { Play(EShows::Sinks); }
			if (Asks(AskJump))
			{
				LeapNow = SecondLeap;
				Enter(SpringsOff);
			}
			else { StrikesOrFalls(); }
			return WheelsInAir();
		}
		WheelsInAir();
		if (Beat() == Rises)
		{
			if (0.0f < Speed[1]) { EnterBeat(ComesOver); }
			else if (AnimationOver()) { Play(GoesUp); }
		}
		if (Beat() == ComesOver)
		{
			Play(ComesDown);
			if (LeapNow == SecondLeap && !bMayNotSwing && Asks(AskJump))
			{
				LeapNow = HasSwung;
				Enter(SwingsOn);
			}
		}
		StrikesOrFalls();
	}

	void FClassicVelvet::SwingsHerself()
	{
		enum : uint8 { Hangs, LetsGo };
		if (Beat() == Hangs)
		{
			if (BeatBegins())
			{
				PassLesson(ClassicLesson::Swings);
				Play(EShows::Swings);
				Swing.Begin(*this, SwingHook);
			}
			SetAcross(std::fabs(Speed[0]) * KeepsAcross);
			SetDown(std::fabs(Speed[1]) * KeepsDown);
			bCaughtRising = bMeetsAll = true;
			if (bMetFloor)
			{
				Swing.bOn = false;
				Enter(Airborne);
			}
			else if (SwingsFor < Steps() && Asks(AskJump)) { EnterBeat(LetsGo); }
			if (AnimationOver()) { EnterBeat(LetsGo); }
		}
		if (Beat() != LetsGo) { return; }
		bCaughtRising = bMeetsAll = true;
		if (BeatBegins())
		{
			Swing.bOn = false;
			Speed = {};
			Push(FlingsOff);
			Play(FlingsHerself);
		}
		if (AnimationOver() || bMetFloor)
		{
			Swing.bOn = false;
			SetAcross(0.0f);
			Enter(Airborne);
		}
		else if (Fall(Gravity, MostFall)) { Enter(TouchesDown); }
	}

	void FClassicVelvet::StrikesInAir()
	{
		enum : uint8 { BeginsRow, StrikesOne, EndsOne, StrikesTwo, EndsTwo, StrikesThree };
		constexpr int32 SecondWithin = 5, ThirdWithin = 8;
		SteersInAir(AirPush, StrikingMost);
		if (Beat() == BeginsRow)
		{
			BeginsAirBlows();
			EnterBeat(StrikesOne);
		}
		const auto Ends = [this](int32 Shows)
		{
			Play(Shows);
			if (AnimationOver()) { Enter(Airborne); }
		};
		const auto GoesTo = [this](EBlow Comes, uint8 Over, uint8 Follows)
		{
			if (Comes == EBlow::Over) { EnterBeat(Over); }
			else if (Comes == EBlow::Next) { EnterBeat(Follows); }
		};
		if (Beat() == StrikesOne) { GoesTo(BlowInAir(AirStrikesFirst, AirFirst, SecondWithin), EndsOne, StrikesTwo); }
		if (Beat() == EndsOne) { Ends(AirEndsFirst); }
		if (Beat() == StrikesTwo)
		{
			GoesTo(BlowInAir(AirStrikesSecond, AirSecond, ThirdWithin), EndsTwo, StrikesThree);
			if (Beat() == StrikesThree) { ThirdMet = 0; }
		}
		if (Beat() == EndsTwo) { Ends(AirEndsSecond); }
		if (Beat() == StrikesThree)
		{
			if (BlowInAir(AirStrikesThird, AirThird, -1) == EBlow::Over) { Enter(Airborne); }
			if (bHit && AirThirdMeets <= ++ThirdMet) { Enter(Airborne); }
		}
		if (OnGround()) { Enter(TouchesDown); }
	}

	void FClassicVelvet::Leaps()
	{
		bMeetsFloors = true;
		if (Part() == Readies)
		{
			LeapNow = FirstLeap;
			Enter(SpringsOff);
		}
		if (Part() == SpringsOff) { SpringsUp(); }
		if (Part() == Airborne) { InTheAir(); }
		if (Part() == SwingsOn) { SwingsHerself(); }
		if (Part() == StrikesAloft) { return StrikesInAir(); }
		if (Part() == TouchesDown) { SetState(ClassicDoes::Lands); }
	}

	bool FClassicVelvet::Takes(EBlow Comes, uint8 Over, uint8 Follows)
	{
		switch (Comes)
		{
			case EBlow::GoesOn: return false;
			case EBlow::Over: Enter(Over); break;
			case EBlow::Next: Enter(Follows); break;
			case EBlow::Guard: SetState(ClassicDoes::Guards); break;
			case EBlow::Leap: SetState(ClassicDoes::Leaps); break;
			case EBlow::Crouch: SetState(ClassicDoes::Crouches); break;
			case EBlow::Up: Enter(PartUpward); break;
		}
		return true;
	}

	void FClassicVelvet::EndsBlow(int32 Shows)
	{
		Play(Shows);
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
		TurnsOrSlows();
	}

	void FClassicVelvet::StrikesLast(int32 Shows, const FSkill (&Skills)[2], int32 From, bool bFollows, int32 Lesson)
	{
		const FSkill& Skill = Skills[Animation() == Shows && From < TrackKey() ? 1 : 0];
		StrikeWith(Skill);
		if (bFollows && Begins()) { SetAcross(0.0f); }
		FBlow Last{Shows, &Skill};
		Last.bFollowsFoe = bFollows;
		const EBlow Comes = Blow(Last);
		if (Comes == EBlow::GoesOn) { TurnsOrSlows(); }
		else if (Comes == EBlow::Over || Comes == EBlow::Next || Comes == EBlow::Guard) { SetState(ClassicDoes::Stands); }
		else { Takes(Comes, PartUpward, PartUpward); }
		if (Comes != EBlow::GoesOn || StateGiven()) { PassLesson(Lesson); }
	}

	void FClassicVelvet::StrikesOnGround()
	{
		Fall(Gravity, MostFall);
		Slow(StrikeSlows);
		if (Part() == Chooses) { Enter(Pad.Held(EClassicButton::Up) ? PartUpward : PartFirst); }
		if (Part() == PartUpward)
		{
			Slow(1.0f);
			StrikeWith(Upward);
			const EBlow Comes = Blow({StrikesUp, &Upward, true, false, IsQuick() ? UpBreaksFrom : -1, true});
			if (Comes == EBlow::GoesOn) { TurnsOrSlows(); }
			else if (Comes == EBlow::Over || Comes == EBlow::Next) { SetState(ClassicDoes::Stands); }
			else if (Comes != EBlow::Up) { Takes(Comes, PartUpward, PartUpward); }
			return;
		}
		if (Part() == PartFirst)
		{
			StrikeWith(First);
			FBlow Struck{StrikesFirst, &First, true, true};
			Struck.bFollowsFoe = true;
			Takes(Blow(Struck), AfterFirst, PartSecond);
		}
		if (Part() == AfterFirst) { EndsBlow(EndsFirst); }
		if (Part() == PartSecond)
		{
			StrikeWith(Second);
			Takes(Blow({StrikesSecond, &Second, true, true}), AfterSecond, PartThird);
		}
		if (Part() == AfterSecond) { EndsBlow(EndsSecond); }
		if (Part() == PartThird)
		{
			constexpr std::size_t HandTrack = 1;
			const int32 Now = Animation() == StrikesThird ? TrackKey(HandTrack) : 0;
			const FSkill& Skill = Third[Now < 2 ? 0 : Now < 4 ? 1 : 2];
			StrikeWith(Skill);
			Takes(Blow({StrikesThird, &Skill, true}), AfterThird, Asks(AskLeft | AskRight) ? PartOnward : PartStanding);
		}
		if (Part() == AfterThird) { EndsBlow(EndsThird); }
		if (Part() == PartOnward) { StrikesLast(EShows::StrikesOnward, Onward, 0xB, false, ClassicLesson::StrikesOnward); }
		if (Part() == PartStanding) { StrikesLast(EShows::StrikesStanding, Standing, 6, true, ClassicLesson::StrikesStanding); }
	}

	void FClassicVelvet::StrikesFromLow()
	{
		constexpr std::size_t HandTrack = 1;
		constexpr int32 FirstGoneAt = 2;
		Stance.bHeavy = Stance.bStrikesLow = true;
		Slow(LowSlows);
		Fall(Gravity, MostFall);
		const FSkill& Skill = Animation() == StrikesLow && FirstGoneAt < TrackKey(HandTrack) ? LowSecond : LowFirst;
		StrikeWith(Skill);
		const bool bQuick = IsQuick();
		FBlow Low{StrikesLow, &Skill, true, false, bQuick ? LowBreaksFrom : -1};
		Low.bLow = true;
		switch (Blow(Low))
		{
			case EBlow::GoesOn: break;
			case EBlow::Over: CrouchesAgain(RisesUp); break;
			case EBlow::Next:
			case EBlow::Guard:
				if (bQuick) { CrouchesAgain(RisesUp); }
				else { SetState(ClassicDoes::Guards); }
				break;
			case EBlow::Leap: SetState(ClassicDoes::Leaps); break;
			case EBlow::Crouch: CrouchesAgain(StaysLow); break;
			case EBlow::Up: StrikesUpward(); break;
		}
	}

	void FClassicVelvet::WaitsForStrike()
	{
		if (Begins()) { Play(Animation() == Running ? StopsRun : Animation() == Walking ? StopsWalk : EShows::Stands); }
		else if (AnimationOver()) { Play(EShows::Stands); }
		Fall(Gravity, MostFall);
		Slow(1.0f);
		const bool bHolds = Pad.Held(GuardsBy());
		if (!SharesStrike()) { SetState(bHolds ? ThrowsHerChain : ClassicDoes::Strikes); }
		else if (Pad.Held(GuardsBy(), HeldLong)) { SetState(ThrowsHerChain); }
		else if (!bHolds) { SetState(ClassicDoes::Strikes); }
	}

	void FClassicVelvet::ThrowsChainOut()
	{
		enum : uint8 { Throws, GoesOut, ComesBack };
		StrikeWith(ChainBlow);
		Stance.bNeverHalts = true;
		if (Begins())
		{
			Play(ThrowsChain);
			Spend(static_cast<float>(ChainBlow.Pow));
			if (Chain == nullptr)
			{
				Chain = static_cast<FClassicLinkChain*>(&World.AddTo(*this, std::make_unique<FClassicLinkChain>(World, *this, Presence, World.FindArt(ChainArt))));
			}
		}
		if (Steps() < ThrownAt)
		{
			bShowsAura = true;
			return;
		}
		Chain->Face(Side);
		if (Beat() == Throws && MarkedPoint()) { EnterBeat(GoesOut); }
		if (Beat() == GoesOut)
		{
			if (BeatBegins() && Chain->State() != FClassicLinkChain::GoesOut) { Chain->SetState(FClassicLinkChain::GoesOut); }
			if (!Asks(AskStrikeHeld) || Chain->IsFull()) { EnterBeat(ComesBack); }
		}
		if (Beat() != ComesBack) { return; }
		if (Chain->State() != FClassicLinkChain::ComesBack) { Chain->SetState(FClassicLinkChain::ComesBack); }
		if (Chain->IsIn()) { Enter(PartDrawsIn); }
	}

	void FClassicVelvet::LetsChainOut()
	{
		Fall(Gravity, MostFall);
		Slow(1.0f);
		Stance.bPassesThrough = true;
		if (Part() == Winds)
		{
			bShowsAura = true;
			Play(WindsChain);
			if (WindsFor < Steps()) { Enter(IsUnder(ClassicCharm::Unseen) ? PartShows : PartThrows); }
			if (!Asks(AskStrikeHeld)) { Enter(LetsBe); }
		}
		if (Part() == LetsBe)
		{
			Play(LetsWindingBe);
			if (AnimationOver()) { return SetState(ClassicDoes::Stands); }
		}
		if (Part() == PartThrows) { ThrowsChainOut(); }
		else if (Part() == PartShows)
		{
			Stance.bNeverHalts = true;
			if (Begins()) { Play(ThrowsChain); }
			if (!Asks(AskStrikeHeld) || ShowsFor < Steps()) { Enter(PartDrawsIn); }
		}
		if (Part() != PartDrawsIn) { return; }
		Play(DrawsChainIn);
		if (!AnimationOver()) { return; }
		PassLesson(ClassicLesson::LetsChainOut);
		SetState(ClassicDoes::Stands);
	}

	/** Velvet as she goes about at home, without her chains: her art is another's, and so are its numbers. */
	class FClassicVelvetUnarmed final : public FClassicVelvet
	{
	public:
		FClassicVelvetUnarmed(FClassicWorld& InWorld, FClassicPad& InPad, const FClassicFlags& InFlags)
			: FClassicVelvet(InWorld, InPad, InFlags, UnarmedArt)
		{
		}

	private:
		int32 Shown(int32 Index) const override
		{
			struct FRun { int16 From, To, First; };
			static constexpr FRun Runs[] = {{0x02, 0x02, 0x52}, {0x03, 0x03, 0x57}, {0x04, 0x04, 0x55}, {0x05, 0x05, 0x58}, {0x11, 0x18, 0x0F},
				{0x2F, 0x34, 0x2D}, {0x3A, 0x50, 0x36}, {0x68, 0x68, 0x51}, {0x69, 0x72, 0x53}};
			const auto* const Found = IsFrog() ? std::end(Runs) : std::ranges::find_if(Runs, [Index](const FRun& Each) { return Each.From <= Index && Index <= Each.To; });
			return Found != std::end(Runs) ? Index - Found->From + Found->First : Index;
		}
		int32 HoldsFor(int32 Animation) const override
		{
			struct FHold { int16 Of, Steps; };
			static constexpr FHold Holds[] = {{0x08, 0xF}, {0x0D, 0x2C}, {0x14, 0xC}, {0x15, 0xA}, {0x20, 8}, {0x22, 8}, {0x24, 8}, {0x25, 0x45}, {0x26, 0x38},
				{0x27, 0x59}, {0x2A, 0x10}, {0x2C, 0x19}, {0x35, 0x14}, {0x36, 8}, {0x37, 8}, {0x38, 6}, {0x3A, 0x2A}, {0x3B, 8}, {0x40, 0xD}, {0x41, 4},
				{0x42, 0x19}, {0x43, 0x1D}, {0x44, 0x2E}, {0x47, 0x2D}, {0x49, 0x17}, {0x4C, 0x24}};
			const FHold* const Found = std::ranges::find(Holds, Animation, [](const FHold& Each) { return static_cast<int32>(Each.Of); });
			return Found != std::end(Holds) ? Found->Steps : 0;
		}
		/** Hers are told by her own numbers, which are not to be turned into them again. */
		int32 HoldsNow() const override { return HoldsFor(Animation()); }
	};

	FClassicPlayed ClassicVelvetUnarmedPlayed()
	{
		return {{Art, UnarmedArt, SignFiles.Art}, 0, [](FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags) -> std::unique_ptr<FClassicPlayer>
		{ return std::make_unique<FClassicVelvetUnarmed>(World, Pad, Flags); }};
	}

	std::unique_ptr<FClassicPlayer> MakeClassicVelvet(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicVelvet>(World, Pad, Flags);
	}

	FClassicPlayed ClassicVelvetPlayed()
	{
		constexpr int16 WalksOn = 0x31;
		return {{Art, SignFiles.Art, ChainArt}, WalksOn, MakeClassicVelvet};
	}
}

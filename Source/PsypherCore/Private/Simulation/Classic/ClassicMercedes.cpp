#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicTurning.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles Art{"MERCEDES.MBP", "MERCEDES.FTP"}, BowArt{"MERCEDES.MBS", "MERCEDES.FTX"};
		constexpr FClassicIconFiles SignFiles{{"MERCEDES_ICON.MBS", "MERCEDES_ICON.FTX"}, -13}, ShotSign{{"MERCEDES_ICON.MBS", "MERCEDES_ICON.FTX"}};

		constexpr FClassicPace MercedesPace{{2.0f, 2.0f}, {8.0f, 8.0f}, 6.0f, 0.7f, 32.0f, 1.0f};
		constexpr FClassicKind MercedesKind{.Life = 45, .Firmness = 100, .Unrest = 3, .Halt = 60, .Nature = 5, .Character = 0x1F};
		constexpr FClassicKind ShotKind{.Life = 100, .Unrest = 0, .Character = 0x20};

		/** How her shots leave her: straight, down, the five of a bow fully drawn, up, and the round one. */
		enum EShot : uint8 { Straight, Down, Five, Up, Round };

		using FSkill = FClassicSkill;
		constexpr FSkill ShotSkills[]{{15, 4, 12, 1, 1, 0, 100.0f, {-8.0f, 0.0f}, {-5.0f, -15.0f}, 0, 0x16},
			{8, 12, 120, 4, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -15.0f}, 0, 0x17, 0x81},
			{20, 68, 40, 0, 0, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -15.0f}, 0, 0x17, 0x21},
			{8, 12, 120, 4, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -15.0f}, 0, 0x17, 0x81},
			{100, 4, 150, 4, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -15.0f}, 0, 0x17, 0x21}};

		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		constexpr float Radian = 0.017453292f;

		/** Her shots, all there are of them; what each way of shooting takes, and what a phozon gives. */
		constexpr int32 MostShots = 25;
		constexpr std::array<int32, 4> Takes{1, 3, 10, 3};
		constexpr int32 ShotsOfPhozon = 5;
		/** The bow drawn so long shows its light, and so long is drawn fully. */
		constexpr int32 LightsAt = 0xF, FullyDrawn = 0x5A;
		constexpr int32 BowLit = 0x54, BowFull = 0x55, BowLoaded = 0x56, FlashOfShot = 0x52, FlashOfWide = 0x53;
		constexpr FCameraShakeWave ShakesOfFive{0.0f, 8.0f, 8.0f, 0.9f, 20};
		/** So many shots follow each other while the strike is pressed; the haste that lets the next go by itself, and the steps let go that end it. */
		constexpr int32 MostInRow = 10, HasteOfRow = 13, ForgottenAfter = 10;

		/** She may fly so far over the ground. */
		constexpr float FliesOver = 300.0f;
		constexpr int32 SoundOfNoShots = 0x89;
	}

	/**
	 * Mercedes: she shoots with a bow that takes shots, not power: straight, down as she crouches or flies, up, or five at once when
	 * it was drawn long enough, and these go after whom she aims at. Out of shots she must load it anew. Leaping twice she flies.
	 */
	class FClassicMercedes final : public FClassicPlayer
	{
	public:
		FClassicMercedes(FClassicWorld& InWorld, FClassicPad& InPad, const FClassicFlags& InFlags)
			: FClassicPlayer(InWorld, InPad, InFlags, MercedesPace, MercedesKind, SignFiles)
		{
			UseArt(World.FindArt(Art));
			BowLight.Use(World.FindArt(BowArt));
			// Her art looks left.
			bOtherWay = true;
		}

		std::span<FClassicPicture* const> Over() override { return AllOver; }
		bool HasShots() const override { return true; }
		FPowLeft PowToShow() const override { return {bHasShots ? Shots : 0, MostShots, !bHasShots, Released == FullyDrawn}; }
		void Forget(const FClassicCharacter& Gone) override
		{
			FClassicPlayer::Forget(Gone);
			if (Aim == &Gone) { Aim = nullptr; }
			for (FAim& Each : Aims)
			{
				if (Each.At == &Gone) { Each.At = nullptr; }
			}
		}
		/** Whom she aims at (nobody: null); and one of her shots has met somebody. */
		FClassicCharacter* AimsAt() const { return Aim; }
		void ShotMeets(FClassicCharacter& Whom) { HasMet(Whom); }

	private:
		/** The animations of her art. */
		enum EShows : int16
		{
			Stands = 0x02, Walking = 0x03, Running = 0x04, SetsOut = 0x05, TurnsRound = 0x06, StopsWalk = 0x07,
			LoadsAnew = 0x09, GoesDown = 0x0A, Crouched = 0x0B, GetsUp = 0x0C, SpringsLow = 0x0D, TurnsLow = 0x0E,
			RaisesStone = 0x0F, HoldsStone = 0x10, HoldsStoneUp = 0x11, LowersStone = 0x12, CastsSpell = 0x13,
			OpensHerBag = 0x14, ClosesBag = 0x15, LooksIntoBag = 0x16, TakesThing = 0x17, HoldsThing = 0x18, Drinks = 0x19, DrinksOn = 0x1A, HasDrunk = 0x1B,
			Bites = 0x1C, Chews = 0x1D, IsDone = 0x1E, ThrowsIt = 0x1F, PutsItDown = 0x20, Pours = 0x21, PoursOut = 0x22, PlantsSeed = 0x23,
			Staggers = 0x24, FliesBack = 0x25, FallsBack = 0x27, LandsBack = 0x28, LiesBack = 0x29, RisesAgain = 0x2A, IsFrozen = 0x2B,
			SpentOut = 0x2C, SpentEnds = 0x2D, Springs = 0x30, GoesUp = 0x31, Sinks = 0x32, LandsOn = 0x33, LandsLow = 0x34,
			Hovers = 0x35, FliesAlong = 0x36, SetsOff = 0x37, StopsFlight = 0x38, StopsFastFlight = 0x39, TurnsInFlight = 0x3A,
			EndsShot = 0x3B, EndsShotAloft = 0x3D, ShootsAhead = 0x40, ShootsRound = 0x41, ShootsDownward = 0x42, ShootsUpward = 0x44, ShootsLow = 0x46,
			StepsBack = 0x73
		};
		/** She flies; she loads her bow; the round shot goes off. */
		static constexpr uint8 Flies = 0x08, Loads = 0x0A, LetsRoundGo = 0x0C;

		const FMoves& OwnMoves() const override
		{
			static constexpr FMoves Mine{EShows::Stands, Sinks, LandsOn, LandsLow, {RaisesStone, HoldsStone, LowersStone}, {SpentOut, SpentEnds},
				EShows::Staggers, {FliesBack, FallsBack, LandsBack, LiesBack, RisesAgain}, IsFrozen,
				{OpensHerBag, LooksIntoBag, ClosesBag, TakesThing, HoldsThing}, {Bites, Chews, IsDone}, ThrowsIt, PutsItDown, PutsItDown, PlantsSeed, ClosesBag,
				{EShows::Drinks, EShows::DrinksOn, HasDrunk}, {EShows::Pours, PoursOut}, 12, 31, 31,
				{54.0f, -165.0f}, {54.0f, -165.0f}, {RaisesStone, HoldsStoneUp, LowersStone}, CastsSpell, 39,
				{GoesDown, Crouched, GetsUp, GetsUp, TurnsLow}};
			return Mine;
		}
		FPoint PhozonsGoTo() const override
		{
			constexpr float Ahead = 50.0f, Above = 60.0f;
			return {Ahead * Side + Place[0], Place[1] - Above};
		}
		int32 StoneLooks(int32 Level) const override
		{
			static constexpr std::array<int32, 6> From{0, 9, 14, 18, 24, 29};
			return static_cast<int32>(std::ranges::upper_bound(From, Level) - From.begin());
		}
		int32 HoldsFor(int32 Animation) const override;
		/** She springs from a crouch otherwise. */
		int32 Shown(int32 Animation) const override
		{
			const int32 Now = this->Animation();
			const bool bLow = (GoesDown <= Now && Now <= TurnsLow) || (ShootsLow <= Now && Now < ShootsLow + 4);
			return Animation == Springs && bLow && !IsFrog() ? static_cast<int32>(SpringsLow) : Animation;
		}
		const FDining* Dining() const override
		{
			static constexpr FDining Mine{{EShows::Stands, 0x5C, 0x5D, 0x5E, 0x61}, 0x62, 0x63, {{{0x64, 0x65, 0x66}, {0x67, 0x68, 0x69}, {0x6A, 0x6B, 0x6C}}},
				{0x60, 0x5A, 0x5B, -1, 0x5C, EShows::Stands}};
			return &Mine;
		}
		const FTalking& Talking() const override
		{
			static constexpr FMood Listens{EShows::Stands, EShows::Stands, 0x75, 0x74, -1};
			static constexpr FTalking Mine{.Moods{{Listens, {0x7C, 0x7A, 0x7B, 0x7A, 0x7D}, {0x80, 0x7E, 0x7F, 0x7E, 0x81}, Listens, Listens}},
				.StepsBack = EShows::StepsBack, .TurnsRound = EShows::TurnsRound, .TurnsOnly = -1, .bAnew = true};
			return Mine;
		}
		int32 StopsBy(int32 Now) const override { return Now == Walking ? StopsWalk : -1; }

		EClassicButton GuardsBy() const override { return EClassicButton::MercedesHolds; }

		void WillDo() override;
		void Does() override;
		void HasDone() override
		{
			if (IsFirstRound()) { DrawsOn(); }
			TakesAim();
		}
		void ShowOver(bool bHeld) override;
		void HasLanded() override { PassLesson(ClassicLesson::LandsFromFlight); }
		void HasTakenPhozon() override
		{
			AddShots(ShotsOfPhozon);
			bHasShots = true;
		}
		void CastsHerOwn() override { SetState(LetsRoundGo); }
		void WarnOfPow() const override
		{
			constexpr uint32 Often = 60;
			if (!bHasShots) { Heard(SoundOfNoShots, Often); }
		}
		/** She shoots at once, by the state that is set as this is asked. */
		bool AsksToStrike() override
		{
			if (AsksOfBow() != EBow::LetsGo) { return false; }
			SetState(Shots == 0 ? Loads : ClassicDoes::Strikes);
			return true;
		}
		void BeginsStrike() override {}

		void AddShots(int32 More)
		{
			Shots = std::clamp(Shots + More, 0, MostShots);
			if (Shots == 0) { bHasShots = false; }
		}

		/** What is asked of her bow: nothing, to be drawn on, or to let go. */
		enum class EBow : uint8 { Nothing, Draws, LetsGo };
		EBow AsksOfBow();
		void LetsBowBe()
		{
			Drawn = Released = 0;
			bLit = false;
		}
		/** Drawn on for a step, where that was asked. */
		void DrawsOn();
		void ShowsAtHand(int32 Drawing);

		/** Where she shoots: ahead, down, up. */
		enum EWay : uint8 { WayAhead, WayDown, WayUp, Ways };
		/** Shot after shot, ended by an animation (none: -1): it goes on, is over, or she leaps instead. */
		EBlow Shoots(int32 Ends, EWay Way);
		void LetsShotGo(float Degrees, EShot Shot);
		void SendsShot(float Degrees, EShot Shot, const FPoint& From);
		/** Those she may aim at looked over, the worthiest of them her aim; and one of all there are weighed in each step. */
		void TakesAim();
		int32 Weighs(FClassicCharacter& Whom) const;
		float NearerX(float X) const { return World.bGoesRound ? GoRound(X, Place[0], World.Width) : X; }

		void StandsOrGoes();
		void SteersInAir(float By);
		void Leaps();
		void FliesAbout();
		void SteersInFlight();
		void Crouches();
		void StaysLow();
		void LoadsBow();
		void ShootsRoundOne();
		void ShootsStanding();

		enum EStandPart : uint8 { Stays, GetsGoing, GoesOn, Stops, IsFalling };
		enum ELeapPart : uint8 { Readies, Airborne, TouchesDown, ShootsAloft };
		enum EFlyPart : uint8 { Hangs, Leaves, Wheels, Glides, SlowsToRest, Drops, Arrives, ShootsFlying };
		enum ECrouchPart : uint8 { Lowers, IsLow, IsLowAgain, Rises, ShootsCrouched, RisesToLoad, RisesToDraw, RisesForBag, RisesForBoard, RisesForSpell };

		int32 Shots = MostShots;
		bool bHasShots = true;
		/** The steps the bow has been drawn, and those it had been as it was let go; it is drawn on in this step. */
		int32 Drawn = 0, Released = 0;
		bool bDraws = false;
		/** The shots yet that may follow each other, and the steps until the next one may each way. */
		int32 Row = 0;
		std::array<int32, Ways> Waits{};
		/** How fast she may go in a leap. */
		float LeapMost = 0.0f;

		/** Those she may aim at, and what each is worth to her; how many places are taken; and whose turn it is to be weighed. */
		struct FAim
		{
			FClassicCharacter* At = nullptr;
			int32 Worth = 0;
		};
		std::array<FAim, 16> Aims{};
		int32 AimsTaken = 0;
		std::size_t WeighedNext = 0;
		FClassicCharacter* Aim = nullptr;

		FClassicPicture BowLight;
		bool bLit = false;
		std::array<FClassicPicture*, 3> AllOver{OverHer[0], OverHer[1], &BowLight};
	};

	/** What she shoots: it flies until it has met enough, was gone too long or is too far from her, and bursts. */
	class FClassicBowShot final : public FClassicCharacter
	{
	public:
		FClassicBowShot(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicMercedes& InHer, EShot InKind, float Degrees, const FPoint& From)
			: FClassicCharacter(InWorld, InFlags, ShotKind), Her(InHer), Kind(InKind), bUnseen(InKind != Round && InHer.IsUnder(ClassicCharm::Unseen)),
			  bAims(InKind == Five && InHer.AimsAt() != nullptr), Aim(bAims ? InHer.AimsAt() : nullptr)
		{
			constexpr float Fast = 20.0f;
			constexpr uint8 LayerOfShots = 5;
			UseArt(World.FindArt(BowArt));
			SetIcon(ShotSign);
			// Her art looks left; and a shot throws no shadow but a light.
			bOtherWay = bHidesLife = true;
			ShadowOf = {{0xFB, 0x00, 0x3C}, 0x10, true};
			Owner = &Her;
			SetLayer(LayerOfShots);
			SetTeam(Her.WhoseSide());
			Place = From;
			Face(Her.Side);
			const float Angle = Degrees * ClassicTurning::Pi / 180.0f;
			Tilt = Angle * Side;
			Speed = {Cosf(Angle) * Fast * Side + Her.Speed[0], Sinf(Angle) * Fast};
			SetLevels(LifeLevel(), Her.StrengthLevel());
			SetState(IsLetGoOf);
		}

		void Forget(const FClassicCharacter& Gone) override
		{
			FClassicCharacter::Forget(Gone);
			if (Aim == &Gone) { Aim = nullptr; }
		}

	private:
		enum EDoes : uint8 { IsLetGoOf, FliesAhead, FliesUp, FliesDown, SeeksFoe, GoesRound, Bursts };

		void Do() override;
		void HasMet(FClassicCharacter& Whom) override
		{
			Her.ShotMeets(Whom);
			if (Kind == Round || LifeLeft < 1 || 0 < --LifeLeft) { return; }
			Stop();
			SetState(Bursts);
		}
		FClassicCharacter* StrikesFor() const override { return Owner; }

		void Sets();
		void Seeks();
		void SteersTo(const FClassicCharacter& Goal);
		/** The nearest foe there is so near (none: null). */
		FClassicCharacter* Nearest(float Within) const;
		bool IsTooFar() const
		{
			constexpr float Reach = 600.0f;
			const float X = World.bGoesRound ? GoRound(Her.Place[0], Place[0], World.Width) : Her.Place[0];
			return Reach < std::fabs(X - Place[0]);
		}

		static constexpr uint16 FliesFor = 0xB4;

		FClassicMercedes& Her;
		EShot Kind;
		bool bUnseen;
		/** Whether it goes after somebody, and whom; by how much it turns there at most. */
		bool bAims;
		FClassicCharacter* Aim;
		float TurnsBy = 5.0f;
		float AtFirst = 1.0f;
	};

	int32 FClassicMercedes::HoldsFor(int32 Animation) const
	{
		constexpr int32 Always = 0x7FFFFFFF;
		struct FHold { int16 Of; int32 Steps; };
		static constexpr FHold Holds[] = {{GoesDown, 8}, {GetsUp, 8}, {TurnsLow, 6}, {ClosesBag, 0x28}, {HasDrunk, 0x37}, {IsDone, 0x59}, {ThrowsIt, 0x51},
			{PutsItDown, 0x54}, {PoursOut, 0x28}, {PlantsSeed, 0x36}, {EShows::Staggers, 0xE}, {FliesBack, Always}, {0x26, Always}, {FallsBack, Always},
			{LandsBack, Always}, {LiesBack, Always}, {RisesAgain, 0x20}, {LandsOn, 8}, {StopsFastFlight, 0x12}, {TurnsInFlight, 6}};
		const FHold* const Found = std::ranges::find(Holds, Animation, [](const FHold& Each) { return static_cast<int32>(Each.Of); });
		return Found != std::end(Holds) ? Found->Steps : 0;
	}

	void FClassicMercedes::WillDo()
	{
		if (IsUnder(ClassicCharm::FillsPow)) { AddShots(1); }
		if (!IsFirstRound()) { return; }
		for (int32& Wait : Waits) { Wait = std::max(Wait - 1, 0); }
	}

	void FClassicMercedes::Does()
	{
		switch (State())
		{
			case ClassicDoes::Stands:
				if (IsSpent() || 0 < Ailment(EClassicAilment::Dizzy)) { break; }
				return StandsOrGoes();
			case ClassicDoes::Leaps: return Leaps();
			case ClassicDoes::Crouches: return Crouches();
			case ClassicDoes::Strikes: return ShootsStanding();
			case Flies: return FliesAbout();
			case Loads: return LoadsBow();
			case LetsRoundGo: return ShootsRoundOne();
			default: break;
		}
		FClassicPlayer::Does();
	}

	void FClassicMercedes::ShowsAtHand(int32 Drawing)
	{
		FClassicEffect Shows;
		Shows.Of = this;
		Shows.Place = MarkedPoint().value_or(Place);
		Shows.bEndsAtMark = true;
		Shows.Picture.Use(World.FindArt(BowArt));
		Shows.Picture.Set(Drawing);
		Shows.Picture.Sprite.DisplayList = Layer;
		World.Effects.push_back(std::move(Shows));
	}

	void FClassicMercedes::DrawsOn()
	{
		if (!std::exchange(bDraws, false)) { return; }
		if (Drawn == LightsAt)
		{
			BowLight.Set(BowLit);
			bLit = true;
		}
		if (Drawn < FullyDrawn && ++Drawn == FullyDrawn) { ShowsAtHand(BowFull); }
	}

	void FClassicMercedes::ShowOver(bool bHeld)
	{
		constexpr uint8 HandsTaken = 0x90;
		FClassicPlayer::ShowOver(bHeld);
		const std::optional<FPoint> HandAt = MarkedPoint();
		if (HandAt && bLit) { ShowAlone(BowLight, *HandAt, Side < 0.0f, bHeld); }
		if (!HandAt || HandsTaken <= State()) { LetsBowBe(); }
		if (!HandAt) { return; }
		for (FClassicEffect& Each : World.Effects)
		{
			const int32 Drawing = Each.Picture.Sprite.Animation;
			if (Each.Of == this && Each.Picture.Sprite.Set == BowLight.Sprite.Set && (Drawing == BowFull || Drawing == BowLoaded)) { Each.Place = *HandAt; }
		}
	}

	FClassicMercedes::EBow FClassicMercedes::AsksOfBow()
	{
		// While a battle's results are told whatever is pressed is a shot.
		if (World.Fight != nullptr && World.Fight->TellsResults())
		{
			if (0 < Drawn) { LetsBowBe(); }
			if (Pad.Haste(EClassicButton::Strike) < 1) { return EBow::Nothing; }
			Drawn = Released = 1;
			return EBow::LetsGo;
		}
		EBow Asks = EBow::Nothing;
		const bool bHolds = Pad.Held(SharesStrike() ? EClassicButton::Strike : GuardsBy());
		if (!SharesStrike() && !bHolds && Pad.Pressed(EClassicButton::Strike))
		{
			LetsBowBe();
			Asks = EBow::LetsGo;
		}
		if (bHolds)
		{
			bDraws = Shots != 0;
			if (!bDraws) { bLit = false; }
			return bDraws ? EBow::Draws : EBow::LetsGo;
		}
		if (Waits[WayAhead] != 0) { return Asks; }
		bLit = false;
		if (Drawn < 1) { return Asks; }
		Released = std::exchange(Drawn, 0);
		return EBow::LetsGo;
	}

	FClassicPlayer::EBlow FClassicMercedes::Shoots(int32 Ends, EWay Way)
	{
		enum : uint8 { Begins, Follows, IsWide, IsOver };
		constexpr float Aslant = 45.0f;
		constexpr std::array<int32, Ways> WaitsFor{7, 0x78, 0x78};
		float Degrees = 0.0f;
		if (Pad.Held(EClassicButton::Up))
		{
			Way = WayUp;
			Degrees = -Aslant;
		}
		if (OnGround())
		{
			if (IsQuick() && State() == ClassicDoes::Strikes && Asks(AskDown))
			{
				Row = MostInRow;
				SetState(ClassicDoes::Crouches);
				return EBlow::GoesOn;
			}
		}
		else if (Pad.Held(EClassicButton::Down))
		{
			Way = WayDown;
			Degrees = Aslant;
		}
		const bool bFull = Released == FullyDrawn;
		const EShot Shot = bFull ? Five : Way == WayDown ? Down : Way == WayUp ? Up : Straight;
		if (Beat() == Begins)
		{
			if (Asks(AskRight)) { Face(1.0f); }
			if (Asks(AskLeft)) { Face(-1.0f); }
			const int32 Shows = Degrees < 0.0f ? ShootsUpward : 0.0f < Degrees ? ShootsDownward : Way == WayDown && OnGround() ? ShootsLow : ShootsAhead;
			Restart(Shows + (bFull ? 1 : 0));
			const bool bLeaves = 0 < Shots;
			if (bLeaves)
			{
				LetsShotGo(Degrees, Shot);
				AddShots(-Takes[Shot]);
			}
			Released = 0;
			--Row;
			Waits[Way] = WaitsFor[Way];
			if (bLeaves && bFull)
			{
				Row = MostInRow;
				EnterBeat(IsWide);
			}
			else { EnterBeat(Follows); }
		}
		const auto LeapsInstead = [this]
		{
			Row = MostInRow;
			return EBlow::Leap;
		};
		if (Beat() == Follows)
		{
			if (Asks(AskJump)) { return LeapsInstead(); }
			if (AnimationOver()) { EnterBeat(IsOver); }
			else
			{
				if (0 < Row && Waits[Way] == 0)
				{
					const bool bHasty = HasteOfRow <= Pad.Haste(EClassicButton::Strike);
					const bool bByItself = bHasty && ((!IsQuick() && SharesStrike()) || !Pad.Held(EClassicButton::Strike));
					if (bByItself) { EnterBeat(Begins); }
					else if ((IsQuick() || !SharesStrike()) && Pad.Pressed(EClassicButton::Strike))
					{
						Row = MostInRow;
						EnterBeat(Begins);
					}
				}
				if (Pad.Released(EClassicButton::Strike, ForgottenAfter)) { Pad.ForgetPresses(EClassicButton::Strike); }
			}
		}
		else if (Beat() == IsWide)
		{
			if (AnimationOver()) { EnterBeat(IsOver); }
			if (Asks(AskJump)) { return LeapsInstead(); }
		}
		if (Beat() != IsOver) { return EBlow::GoesOn; }
		Play(Ends);
		if (AnimationOver())
		{
			Row = MostInRow;
			return EBlow::Over;
		}
		if (Asks(AskJump)) { return LeapsInstead(); }
		if (IsQuick() && Pad.Pressed(EClassicButton::Strike))
		{
			if (!OnGround() || Shots != 0)
			{
				Row = MostInRow;
				EnterBeat(Begins);
			}
			else { SetState(Loads); }
		}
		return EBlow::GoesOn;
	}

	void FClassicMercedes::SendsShot(float Degrees, EShot Shot, const FPoint& From)
	{
		World.AddTo(*this, std::make_unique<FClassicBowShot>(World, Flags, *this, Shot, Degrees, From));
	}

	void FClassicMercedes::LetsShotGo(float Degrees, EShot Shot)
	{
		constexpr int32 Wide = 5;
		constexpr float Widest = 45.0f, Between = 18.0f;
		const std::optional<FPoint> HandAt = MarkedPoint();
		if (!HandAt || (Shot != Round && IsUnder(ClassicCharm::Unseen))) { return; }
		if (Shot == Straight) { PassLesson(ClassicLesson::Shoots); }
		else if (Shot == Down) { PassLesson(ClassicLesson::ShootsDown); }
		else if (Shot == Five)
		{
			if (World.Fight != nullptr) { World.Fight->ShakeView(ShakesOfFive); }
			PassLesson(ClassicLesson::ShootsFive);
		}
		ShowsAtHand(Shot == Down || Shot == Up ? FlashOfWide : FlashOfShot);
		World.Effects.back().Turn = Side * (Degrees * Radian);
		World.Effects.back().bMirrored = Side < 0.0f;
		if (Shot != Five) { return SendsShot(Degrees, Shot, *HandAt); }
		for (int32 Each = 0; Each < Wide; ++Each) { SendsShot(Degrees - Widest + Between * static_cast<float>(Each), Shot, *HandAt); }
	}

	int32 FClassicMercedes::Weighs(FClassicCharacter& Whom) const
	{
		constexpr float Ahead = 800.0f, Behind = 40.0f;
		constexpr int32 OfFoe = 1000, OfStriker = 200, Failing = 11, OfFailing = 1000, ByLife = 10, Near = 600;
		const float X = NearerX(Whom.Place[0]);
		const bool bLeft = Side < 0.0f;
		if (!(Place[0] - (bLeft ? Ahead : Behind) < X && X < Place[0] + (bLeft ? Behind : Ahead))) { return 0; }
		int32 Worth = Whom.IsFoes() ? OfFoe : Whom.StrikesPlayers() ? OfStriker : 0;
		// The five are for whom has most to lose, a single one for whom it may end.
		if (Drawn == FullyDrawn || Released == FullyDrawn) { Worth += Whom.MostLife() * ByLife; }
		else if (Whom.Life() < Failing) { Worth += OfFailing; }
		const int32 Off = TruncateToInt32(std::fabs(X - Place[0]));
		return Off < Near ? Worth + Near - Off : Worth;
	}

	void FClassicMercedes::TakesAim()
	{
		const auto DropAt = [this](std::size_t At)
		{
			std::move(Aims.begin() + static_cast<std::ptrdiff_t>(At) + 1, Aims.end(), Aims.begin() + static_cast<std::ptrdiff_t>(At));
			Aims.back() = {};
			--AimsTaken;
		};
		Aim = nullptr;
		int32 Best = 0;
		const bool bDigs = Word(ClassicWord::BlowsDig) != 0;
		const auto IsLeftOut = [bDigs](const FClassicCharacter& Whom)
		{
			const bool bHides = bDigs && Whom.AsFoe() != nullptr && Whom.AsFoe()->Kind() == ClassicFoeKinds::Mandragora;
			return !bHides && Whom.IsLetAlone();
		};
		for (std::size_t At = 0; At < static_cast<std::size_t>(std::max(AimsTaken, 0));)
		{
			const FAim Each = Aims[At];
			const FClassicCharacter* const Whom = Each.At;
			if (Whom == nullptr || IsLeftOut(*Whom) || !Whom->MiddleOfBoxes(ClassicBox::Body) || Whom->IsUnstruck() || !Whom->IsFoes() || Whom->IsDead() || Whom->bGone)
			{
				DropAt(At);
				continue;
			}
			if (Best <= Each.Worth)
			{
				Aim = Each.At;
				Best = Each.Worth;
			}
			++At;
		}

		const auto& Actors = World.Listed();
		FClassicCharacter* const Next = WeighedNext < Actors.size() ? Actors[WeighedNext]->AsCharacter() : nullptr;
		if (Next != nullptr && Next != this && !Next->bGone && !Next->IsUnstruck())
		{
			const int32 Worth = Weighs(*Next);
			const auto Has = std::ranges::find(Aims, Next, &FAim::At);
			if (Has != Aims.end())
			{
				if (Worth == 0) { DropAt(static_cast<std::size_t>(Has - Aims.begin())); }
				else { Has->Worth = Worth; }
			}
			else if (0 < Worth)
			{
				const auto Less = std::ranges::find_if(Aims, [Worth](const FAim& Each) { return Each.Worth < Worth; });
				if (Less != Aims.end())
				{
					if (Less->At == nullptr) { ++AimsTaken; }
					*Less = {Next, Worth};
				}
			}
		}
		if (Actors.size() <= ++WeighedNext) { WeighedNext = 0; }
	}

	void FClassicMercedes::StandsOrGoes()
	{
		constexpr uint8 Going = BarBags;
		const float Way = Asks(AskLeft) ? -1.0f : Asks(AskRight) ? 1.0f : Side;
		uint8 Bars = 0;
		const auto LosesGround = [this]
		{
			Enter(IsFalling);
			SetState(ClassicDoes::Falls);
		};
		if (Part() == Stays)
		{
			Gait = 0;
			if (0 < Shots) { bHasShots = true; }
			Play(EShows::Stands);
			if (!OnGround()) { LosesGround(); }
			else if (AsksAhead())
			{
				Enter(GetsGoing);
				SetAcross(0.0f);
			}
			else if (AsksBack()) { Enter(GetsGoing); }
		}
		if (State() == ClassicDoes::Stands && Part() == GetsGoing)
		{
			Bars = Going;
			if (Begins())
			{
				Restart(Way != Side ? TurnsRound : EShows::SetsOut);
				Face(Way);
			}
			if (!OnGround()) { LosesGround(); }
			else if (AnimationOver()) { Enter(GoesOn); }
			else if (AsksBack()) { Enter(GetsGoing); }
		}
		if (State() == ClassicDoes::Stands && Part() == GoesOn)
		{
			Bars = Going;
			if (!OnGround()) { LosesGround(); }
			else
			{
				if (Gait == 1) { Play(Running); }
				else
				{
					Play(Walking);
					if (AnimationOver() && MostSpeed(0) <= std::fabs(Speed[0])) { Gait = 1; }
				}
				if (!AsksAhead())
				{
					Gait = 0;
					Enter(Stops);
				}
			}
		}
		if (State() == ClassicDoes::Stands && Part() == Stops)
		{
			Bars = Going;
			ComesToRest();
			if (!OnGround()) { LosesGround(); }
			else
			{
				Play(StopsWalk);
				if (AnimationOver()) { SetState(ClassicDoes::Stands); }
				else if (AsksBack()) { Enter(GetsGoing); }
			}
		}
		if (OnGround() && Speaks()) { return SetState(ClassicDoes::Speaks); }
		const ETurn To = TurnsTo(Bars);
		if (To == ETurn::Walks || To == ETurn::Strikes || TurnTo(To)) { return; }
		Slow(1.0f);
		Fall(Gravity, MostFall);
	}

	void FClassicMercedes::SteersInAir(float By)
	{
		for (const auto& [Which, Way] : {std::pair(AskRight, 1.0f), std::pair(AskLeft, -1.0f)})
		{
			if (!Asks(Which)) { continue; }
			Face(Way);
			Push(By, LeapMost);
		}
	}

	void FClassicMercedes::Leaps()
	{
		constexpr float Leap = 14.0f, Faster = 2.0f, AirPush = 0.1f, Falls = 0.4f, FallsMost = 8.0f, FallsShooting = 0.1f, MostShooting = 4.0f;
		bMeetsFloors = true;
		if (Part() == Readies)
		{
			if (Begins())
			{
				LeapMost = std::fabs(Speed[0]) + Faster;
				Restart(Springs);
			}
			if (!AnimationOver()) { bMeetsFloors = false; }
			else
			{
				SteersInAir(Faster);
				SetDown(0.0f);
				Lift(-Leap, Leap);
				Enter(Airborne);
			}
		}
		if (Part() == Airborne)
		{
			if (!Begins() && Fall(Falls, FallsMost)) { Enter(TouchesDown); }
			Play(Speed[1] <= 0.0f ? GoesUp : Sinks);
			SteersInAir(AirPush);
			if (Asks(AskJump)) { SetState(Flies); }
			if (AsksOfBow() == EBow::LetsGo) { Enter(ShootsAloft); }
		}
		if (Part() == ShootsAloft)
		{
			if (Fall(Speed[1] <= 0.0f ? Falls : FallsShooting, MostShooting)) { Enter(TouchesDown); }
			else
			{
				const EBlow Comes = Shoots(EndsShotAloft, WayAhead);
				if (Comes == EBlow::Over) { return Enter(Airborne); }
				if (Comes == EBlow::Leap) { SetState(Flies); }
			}
		}
		if (Part() == TouchesDown) { SetState(ClassicDoes::Lands); }
	}

	void FClassicMercedes::SteersInFlight()
	{
		constexpr float Fast = 10.0f, FastDown = 4.0f, Slows = 0.1f, SlowsDown = 0.3f;
		if (Asks(AskLeft)) { Speed[0] = -Fast; }
		else if (Asks(AskRight)) { Speed[0] = Fast; }
		else { Slow(Slows); }
		if (Asks(AskUp) && Ground - FliesOver < Place[1]) { Speed[1] = -FastDown; }
		else if (Asks(AskDown)) { Speed[1] = FastDown; }
		else { Hover(SlowsDown); }
		if (OnGround()) { Enter(Arrives); }
	}

	void FClassicMercedes::FliesAbout()
	{
		constexpr float Slows = 0.1f, SlowsDown = 0.3f, SinksBy = 0.05f, SinksMost = 4.0f, WheelsBy = 0.8f, FliesMost = 10.0f, StopsFast = 8.0f;
		constexpr float DropsBy = 0.8f, DropsMost = 16.0f, BackBy = 3.0f, BackWithin = 30.0f;
		const float Way = Asks(AskLeft) ? -1.0f : Asks(AskRight) ? 1.0f : Side;
		const bool bAsksWay = Asks(AskLeft | AskRight | AskUp | AskDown);
		const auto Eases = [this]
		{
			Slow(Slows);
			Hover(SlowsDown);
		};
		const auto ShootsIfAsked = [this]
		{
			if (AsksOfBow() == EBow::LetsGo) { Enter(ShootsFlying); }
			return Part() == ShootsFlying;
		};
		bMeetsFloors = true;
		if (Part() == Hangs)
		{
			if (Begins()) { PassLesson(ClassicLesson::Flies); }
			else if (Asks(AskJump)) { Enter(Drops); }
			if (bAsksWay) { Enter(Leaves); }
			else
			{
				Fall(SinksBy, SinksMost);
				Play(Hovers);
			}
			Eases();
			ShootsIfAsked();
		}
		if (Part() == Leaves)
		{
			if (Begins())
			{
				if (Side == Way) { Restart(SetsOff); }
				else { Enter(Wheels); }
			}
			else if (AnimationOver() || WalksOut()) { Enter(Glides); }
		}
		bool bWheelsAgain = false;
		if (Part() == Wheels)
		{
			if (Begins())
			{
				SetAcross(0.0f);
				SetDown(0.0f);
				Face(-Side);
				Restart(TurnsInFlight);
			}
			if (AnimationOver()) { Enter(Glides); }
			else if (!ShootsIfAsked())
			{
				if (AsksAhead()) { Push(WheelsBy, FliesMost); }
				else if (AsksBack())
				{
					Enter(Wheels);
					bWheelsAgain = true;
				}
			}
		}
		if (Part() == Glides)
		{
			if (!Begins() && Asks(AskJump)) { Enter(Drops); }
			Play(FliesAlong);
			if (!bAsksWay) { Enter(SlowsToRest); }
			else if (AsksBack()) { Enter(Leaves); }
			ShootsIfAsked();
		}
		if (Part() == SlowsToRest)
		{
			if (Begins()) { Play(StopsFast <= std::fabs(Speed[0]) ? StopsFastFlight : StopsFlight); }
			else if (Asks(AskJump)) { Enter(Drops); }
			if (AnimationOver()) { SetState(Flies); }
			Eases();
			if (AsksAhead()) { Enter(Leaves); }
			else if (AsksBack())
			{
				Enter(Wheels);
				bWheelsAgain = true;
			}
		}
		if (Part() == Leaves || Part() == Glides || Part() == SlowsToRest)
		{
			SteersInFlight();
			ShootsIfAsked();
		}
		if (!bWheelsAgain && Part() == ShootsFlying)
		{
			Eases();
			const EBlow Comes = Shoots(EndsShotAloft, WayAhead);
			if (Comes == EBlow::Over) { SetState(Flies); }
			else if (Comes == EBlow::Leap) { Enter(Drops); }
		}
		if (Part() == Drops)
		{
			if (!bStands) { Play(Sinks); }
			if (Fall(DropsBy, DropsMost)) { Enter(Arrives); }
		}
		if (Part() == Arrives) { return SetState(ClassicDoes::Lands); }
		const float Off = Ground - FliesOver - Place[1];
		if (0.0f < Off) { Place[1] += BackWithin <= Off ? BackBy : Off * BackBy / BackWithin; }
	}

	void FClassicMercedes::StaysLow()
	{
		enum : uint8 { Looks, Turns };
		if (Beat() == Looks)
		{
			Play(Crouched);
			if (AsksBack()) { EnterBeat(Turns); }
		}
		if (Beat() == Turns && TurnsRoundTo(Asks(AskRight) ? 1.0f : Asks(AskLeft) ? -1.0f : Side, TurnsLow))
		{
			Play(Crouched);
			EnterBeat(Looks);
		}
		if (!Asks(AskDown)) { Enter(Rises); }
		if (AsksOfBow() == EBow::LetsGo) { Enter(Shots == 0 ? RisesToLoad : ShootsCrouched); }
		if (Asks(AskJump)) { SetState(ClassicDoes::Leaps); }
		if (Asks(AskStone)) { Enter(RisesToDraw); }
		if (!IsQuick()) { return; }
		switch (TurnsTo(0))
		{
			case ETurn::OpensBag: Enter(RisesForBag); break;
			case ETurn::SortsBags: Enter(RisesForBoard); break;
			case ETurn::ChoosesSpell: Enter(RisesForSpell); break;
			default: break;
		}
	}

	void FClassicMercedes::Crouches()
	{
		constexpr uint16 TakesUpFrom = 0xC, HeldAtLeast = 0x14;
		Slow(1.0f);
		if (!OnGround()) { return SetState(ClassicDoes::Falls); }
		if (Part() == Lowers)
		{
			Play(GoesDown);
			if (AnimationOver()) { Enter(IsLow); }
			else
			{
				if (Steps() == TakesUpFrom)
				{
					TakesUp();
					if (State() != ClassicDoes::Crouches) { return; }
				}
				if (WalksOut()) { SetState(ClassicDoes::Stands); }
				if (AsksOfBow() == EBow::LetsGo) { Enter(Shots == 0 ? RisesToLoad : ShootsCrouched); }
				if (!Asks(AskDown)) { SetState(ClassicDoes::Stands); }
				if (Asks(AskJump)) { SetState(ClassicDoes::Leaps); }
				if (Asks(AskStone)) { SetState(ClassicDoes::DrawsIn); }
			}
		}
		if (Part() == IsLow) { StaysLow(); }
		if (Part() == IsLowAgain)
		{
			Play(Crouched);
			if (AnimationOver()) { return Enter(IsLow); }
		}
		if (Part() == Rises)
		{
			if (Asks(AskJump)) { SetState(ClassicDoes::Leaps); }
			if (AsksOfBow() == EBow::LetsGo) { SetState(Shots == 0 ? Loads : ClassicDoes::Strikes); }
			if (Asks(AskStone)) { SetState(ClassicDoes::DrawsIn); }
			Play(GetsUp);
			if (AnimationOver()) { SetState(ClassicDoes::Stands); }
			if (IsQuick())
			{
				const ETurn To = TurnsTo(0);
				if (To == ETurn::OpensBag || To == ETurn::SortsBags || To == ETurn::ChoosesSpell) { TurnTo(To); }
			}
		}
		if (Part() == ShootsCrouched)
		{
			Stance.bHeavy = true;
			if (Asks(AskJump)) { SetState(ClassicDoes::Leaps); }
			else if (Asks(AskStone)) { SetState(ClassicDoes::DrawsIn); }
			else if (HeldAtLeast < Steps() && !Asks(AskDown)) { return Enter(Rises); }
			else if (Shoots(-1, WayDown) == EBlow::Over) { return Enter(IsLow); }
		}
		static constexpr std::pair<uint8, uint8> GetsUpTo[]{{RisesToLoad, Loads}, {RisesToDraw, ClassicDoes::DrawsIn}, {RisesForBag, ClassicDoes::OpensBag},
			{RisesForBoard, ClassicDoes::SortsBags}, {RisesForSpell, ClassicDoes::ChoosesSpell}};
		for (const auto& [From, To] : GetsUpTo)
		{
			if (Part() != From) { continue; }
			Play(GetsUp);
			if (AnimationOver()) { SetState(To); }
		}
	}

	void FClassicMercedes::LoadsBow()
	{
		constexpr uint16 HasLoaded = 0x5A;
		if (Begins())
		{
			Play(LoadsAnew);
			SetAcross(0.0f);
			Shots = MostShots;
		}
		if (Steps() == HasLoaded)
		{
			ShowsAtHand(BowLoaded);
			bHasShots = true;
		}
		if (!AnimationOver()) { return; }
		PassLesson(ClassicLesson::Reloads);
		SetState(ClassicDoes::Stands);
	}

	void FClassicMercedes::ShootsRoundOne()
	{
		enum : uint8 { HoldsStone, Shoots };
		if (Part() == HoldsStone && AnimationOver())
		{
			World.LetOthersGo();
			Enter(Shoots);
		}
		if (Part() != Shoots) { return; }
		Fall(Gravity, MostFall);
		Slow(1.0f);
		if (Begins()) { LetsShotGo(0.0f, Round); }
		Play(ShootsRound);
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicMercedes::ShootsStanding()
	{
		Fall(Gravity, MostFall);
		if (Part() == 0)
		{
			const EBlow Comes = Shoots(EndsShot, WayAhead);
			if (Comes == EBlow::Over) { SetState(ClassicDoes::Stands); }
			else if (Comes == EBlow::Leap && IsQuick()) { SetState(ClassicDoes::Leaps); }
		}
		Slow(1.0f);
	}

	void FClassicBowShot::Sets()
	{
		struct FLook
		{
			int32 Life, Shows;
			uint8 Does;
		};
		static constexpr FLook Looks[]{{20, 0x4C, FliesAhead}, {10, 0x4D, FliesDown}, {10, 0x4E, SeeksFoe}, {10, 0x4C, FliesUp}, {1, 0x50, GoesRound}};
		constexpr FColour AllButUnseen{1.0f, 1.0f, 1.0f, 0x1.010102p-2f};
		AtFirst = HowStrong();
		if (bUnseen) { SetTint(AllButUnseen, 1); }
		const FLook& Look = Looks[Kind];
		HaveLife(Look.Life);
		ChangeAnimation(Look.Shows);
		SetState(Look.Does);
	}

	FClassicCharacter* FClassicBowShot::Nearest(float Within) const
	{
		FClassicCharacter* Found = nullptr;
		float Least = Within;
		for (const auto& Actor : World.Listed())
		{
			FClassicCharacter* const Each = Actor->AsCharacter();
			if (Each == nullptr || Each == this || !Each->IsFoes()) { continue; }
			const float Across = Each->Place[0] - Place[0], Down = Each->Place[1] - Place[1];
			const float Off = std::sqrt(Across * Across + Down * Down);
			if (Least <= Off) { continue; }
			Found = Each;
			Least = Off;
		}
		return Found;
	}

	void FClassicBowShot::SteersTo(const FClassicCharacter& Goal)
	{
		constexpr float Near = 32.0f, MostTurn = 90.0f;
		const FPoint At = Goal.MiddleOfBoxes(ClassicBox::Body).value_or(Goal.Place);
		const FPoint Way{At[0] - Place[0], At[1] - Place[1]};
		if (std::fabs(Way[0]) < Near && std::fabs(Way[1]) < Near) { Enter(1); }
		const float Most = TurnsBy * ClassicTurning::Pi / 180.0f;
		Speed = ClassicTurning::Swung(Speed, std::clamp(ClassicTurning::Between(Speed, Way), -Most, Most));
		TurnsBy = std::min(TurnsBy + 1.0f, MostTurn);
	}

	void FClassicBowShot::Seeks()
	{
		enum : uint8 { Goes, IsThere };
		constexpr uint16 SteersAfter = 5;
		constexpr float LooksWithin = 600.0f;
		if (Part() == Goes)
		{
			if (FliesFor <= Steps() || IsTooFar()) { Enter(IsThere); }
			if (Aim == nullptr) { Aim = bAims ? Her.AimsAt() : nullptr; }
			else if (!bAims || Aim->bGone || Aim->IsUnstruck()) { Aim = nullptr; }
			if (SteersAfter < Steps())
			{
				if (Aim != nullptr) { SteersTo(*Aim); }
				else { Aim = Nearest(LooksWithin); }
			}
			TurnToFlight();
		}
		if (Part() != IsThere) { return; }
		Speed = {};
		SetState(Bursts);
	}

	void FClassicBowShot::Do()
	{
		constexpr uint16 WearsFrom = 4;
		constexpr float DownFast = 14.142136f, AlongFast = 20.0f, RoundFast = 10.0f, SlowsTo = 0.9f, Least = 0.25f;
		bFloats = State() != FliesDown;
		Stance.bUnhurt = FliesAhead <= State() && State() <= GoesRound && State() != FliesDown;
		if (FliesAhead <= State() && State() <= GoesRound) { StrikeWith(ShotSkills[Kind]); }
		switch (State())
		{
			case IsLetGoOf: Sets(); break;
			case FliesAhead:
				if (WearsFrom <= Steps() && 0 < LifeLeft) { --LifeLeft; }
				if (LifeLeft == 0 || FliesFor <= Steps() || IsTooFar() || bHit || bHitGuard) { SetState(Bursts); }
				break;
			case FliesUp:
				if (LifeLeft == 0 || FliesFor <= Steps() || IsTooFar() || bHitGuard) { SetState(Bursts); }
				break;
			case FliesDown:
				if (FliesFor <= Steps() || IsTooFar())
				{
					SetState(Bursts);
					break;
				}
				if (Part() == 0)
				{
					Speed = {Side * DownFast, DownFast};
					if (!bStands) { break; }
					Enter(1);
				}
				Speed = {Side * AlongFast, 0.0f};
				bGrips = true;
				break;
			case SeeksFoe: Seeks(); break;
			case GoesRound:
				if (Begins())
				{
					const float Fast = std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]);
					for (float& Each : Speed) { Each *= RoundFast / Fast; }
				}
				if (FliesFor < Steps()) { SetState(Bursts); }
				break;
			case Bursts:
				if (Begins()) { ChangeAnimation(Kind == Round ? 0x51 : 0x4F); }
				Stance.bUntouched = true;
				for (float& Each : Speed) { Each *= SlowsTo; }
				if (AnimationOver()) { LeaveAtOnce(0, 0); }
				break;
			default: break;
		}
		if (bUnseen) { Stance.bUntouched = true; }
		// The more it has met, the less it does.
		BecomesAsStrong(((static_cast<float>(LifeLeft) + 0.5f) / static_cast<float>(MostLife()) * (1.0f - Least) + Least) * AtFirst);
		if (State() != Bursts) { TurnToFlight(); }
	}

	std::unique_ptr<FClassicPlayer> MakeClassicMercedes(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicMercedes>(World, Pad, Flags);
	}

	FClassicPlayed ClassicMercedesPlayed()
	{
		constexpr int16 WalksOn = 0x03;
		return {{Art, SignFiles.Art, BowArt}, WalksOn, MakeClassicMercedes};
	}
}

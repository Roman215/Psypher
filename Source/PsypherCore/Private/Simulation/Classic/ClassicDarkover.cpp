#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <span>
#include <utility>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr FClassicArtFiles ArtOfDarkover{"DARKOVER.MBS", "DARKOVER.FTX"}, ArtOfGlow{"EFFECT.MBS", "EFFECT.FTX"};
		constexpr std::size_t HowManyHeads = 3, HowManyPillars = 4, HowManyRocks = 4;
		constexpr float Quarter = std::numbers::pi_v<float> / 2.0f, WholeTurn = 2.0f * std::numbers::pi_v<float>;
		/** What a step turns a head at most; and how far it is ever turned from where it is held. */
		constexpr float TurnsBy = 0.05235988f, TurnsFar = 0.34906584f;
		constexpr int32 HeadBreaksOff = 0xF;

		enum EBlow : std::size_t { OfBite, OfLanding, OfRight, OfRightRoared, OfLeft, OfRing, OfFlame, OfBall, OfCube, OfPiece, OfPillar, OfNeedle, OfPoison, OfGas,
			OfClash, OfFireClash, OfPoisonRising, OfPoisonClash };

		/** What his heads breathe. */
		enum EElement : uint8 { Fire, Ice, Poison };

		/** A puff that stays where it is let go, on the layer of whom it is of. */
		FClassicEffect& LetsPuff(FClassicWorld& World, const FClassicActor& Of, int32 Animation, const FClassicActor::FPoint& Off)
		{
			FClassicEffect& Its = World.Effects.emplace_back();
			Its.Of = &Of;
			Its.Picture.Use(World.FindArt(Darkovers[0].Art));
			Its.Picture.Set(Animation);
			Its.Picture.Sprite.DisplayList = Of.Layer;
			Its.Place = {Of.Side * Off[0] + Of.Place[0], Off[1] + Of.Place[1]};
			Its.bMirrored = Of.Side < 0.0f;
			return Its;
		}

		/** The angle between two ways, by the shorter way round: more than nothing when the second is farther down for who looks to the right. */
		float TurnBetween(const FClassicActor::FPoint& From, const FClassicActor::FPoint& To)
		{
			constexpr float HalfTurn = std::numbers::pi_v<float>;
			const auto Down = [](const FClassicActor::FPoint& Way)
			{
				const float Up = Atan2f(-Way[1], Way[0]);
				return (0.0f < Up ? WholeTurn : 0.0f) - Up;
			};
			float Turn = Down(To) - Down(From);
			if (HalfTurn < Turn) { Turn -= WholeTurn; }
			if (Turn < -HalfTurn) { Turn += WholeTurn; }
			return Turn;
		}
	}

	class FClassicDarkover;

	/**
	 * What Darkover is made of and lets go: his three heads, which alone have life to lose; what each breathes, by its element fire, ice or
	 * poison; the storm his middle head calls up with a clash of his; and the rocks that rise from the ground with that, to stand on.
	 */
	class FClassicDarkoverPart final : public FClassicFoe
	{
	public:
		/** What it is, and does. */
		enum EIs : uint8 { FirstHead, MiddleHead, LastHead, Ring = 4, Cube, Stream, EndOfStream, Flame, Pillar, Gas, Ball, Needle, Hand, FireClash, IceClash, PoisonClash,
			PoisonRising, Rock, FallenHead };

		FClassicDarkoverPart(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicDarkover& InOf, uint8 InIs, int32 InNumber);
		~FClassicDarkoverPart() override;

		bool IsHead() const { return Is < HowManyHeads; }
		/** Beside another, and looking the same way. */
		void PutBeside(const FClassicActor& Whom, const FPoint& Off = {})
		{
			Side = Whom.Side;
			PutAt({Whom.Side * Off[0] + Whom.Place[0], Off[1] + Whom.Place[1]});
		}
		void PutAt(const FPoint& At) { Place = {World.Around(At[0]), At[1]}; }
		/** Gone at once; a pillar or a rock that was struck to pieces leaves a phozon, and a head that has fallen. */
		void Ends()
		{
			const int32 Phozons = Is == FallenHead || ((Is == Pillar || Is == Rock) && bStruckOff) ? 1 : 0;
			LeaveAtOnce(Phozons, Phozons);
		}
		/** It is to go, in the way of its own. */
		void IsToldToGo() { bIsTold = true; }
		/** A blow meant for all his heads. */
		void Suffers(FClassicCharacter* By)
		{
			LoseLife(By, NoState);
			if (By != nullptr && BlowTaken() != nullptr && (BlowTaken()->Ways & FClassicSkill::StrikesOnce) != 0) { By->CountAsMet(*this); }
		}
		/** The rest of its life is no more. */
		void LosesAll() { LifeLeft = 0; }
		/** The blow that took it off throws it. */
		void IsThrownFrom(const FClassicCharacter& Whom)
		{
			TakeBlowOf(Whom);
			TakeStrikerOf(Whom);
			ThrowByBlow(1.0f, 1.0f, false, true);
		}
		/** The blow that met another of his is seen on it too. */
		void IsMetToo() { bMetNow = true; }
		void LaysNoFloors() { Stance.bLaysNoFloors = true; }
		using FClassicActor::KeyBegins;
		using FClassicActor::TrackKey;
		using FClassicFoe::Play;
		using FClassicFoe::SharesBlowWith;

		uint8 Is;
		/** A head's element; which of the pieces, the pillars or the calls for a rock it is; or a count of steps. */
		int32 Number;
		/** Of the stream and its end, the other one; of a pillar, the one it grows from. */
		FClassicDarkoverPart* With = nullptr;
		/** He has drawn it with him this time. */
		bool bDrawnByHim = false;

	private:
		enum EBeat : uint8 { Comes, Stays, StaysOn, IsLeaving = 5, Leaves };
		enum EShows : int16
		{
			HeadFalls = 0xD, HeadLies, RingBurns = 0x23, RingBursts, FlameBurns, FlameDies, BallRolls, BallBursts, FireComes, FireGoes, CubeFalls, PieceFalls, OtherPieceFalls,
			PieceBreaks, CubeBreaks, FirstPillar, NeedleGrows = 0x34, NeedleBreaks, IceComes, IceGoes, StreamFlows, StreamDries, EndSplashes, EndDries,
			HandReaches = 0x3D, GasRises, PoisonComes, PoisonGoes, PoisonRises, FirstRock,
		};

		static const FClassicFoeKind& KindOf(uint8 What, bool bLast)
		{
			static constexpr FClassicFoeKind OfOthers{ClassicFoeKinds::DarkoverPart, {100, 100, 10, 60, 13, 0}, ArtOfDarkover, {}};
			switch (What)
			{
				case FirstHead:
				case MiddleHead:
				case LastHead: return Darkovers[bLast ? 0 : 1];
				case Pillar: return Darkovers[2];
				case Rock: return Darkovers[3];
				default: return OfOthers;
			}
		}

		void Reflect() override
		{
			if (Is != Pillar && Is != Rock) { Stance.bPassesThrough = Stance.bHeavy = true; }
		}
		bool Carry(uint8 What) override;
		void Choose() override {}
		int32 Shown(int32 Index) const override;
		void Prepare(bool bHeld) override;
		void ShowOver(bool bHeld) override;
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter&) override { bIsTold = bIsTold || CanBeStruckOff(); }
		int32 SoundOfKey(int32 Sound) const override;

		/** Whatever strikes it, it goes. */
		bool CanBeStruckOff() const { return Is == Ring || Is == Cube || Is == Ball || Is == Needle; }
		/** The first thing it shows, and it is there. */
		void ComesAs(int32 Index)
		{
			Restart(Index);
			EnterBeat(Stays);
		}
		void LeavesAs(int32 Index)
		{
			Restart(Index);
			EnterBeat(Leaves);
		}
		/** Nothing until so many steps are over. */
		void WaitsForNumber()
		{
			if (Number == 0) { return; }
			Stance.bHarmless = true;
			--Number;
		}
		/** One step less until it is told to go of itself. */
		void CountDown()
		{
			if (Lasts == 0 || bIsTold) { return; }
			if (--Left < 1) { bIsTold = true; }
		}

		void BeRing();
		void BeCube();
		void ThrowPiece(int32 Which);
		void BeStream();
		void BeFlame();
		void BePillar();
		void PillarBreaks();
		void BeBall();
		void BeNeedle();
		void BeClash();
		void BeRock();

		FClassicDarkover& Of;
		/** Not expired for as long as he is there. */
		std::weak_ptr<const void> His;
		/** How many steps it is there (0: until something else has it go), and how many it is yet. */
		int32 Lasts = 0, Left = 0;
		bool bIsTold = false, bStruckOff = false;
		/** How long a pillar has been breaking; and how fast she went whom the ice carries along. */
		int32 Breaking = 0;
		float HerSpeed = 0.0f;
	};

	/**
	 * Darkover, the dragon with three heads: he bites and breathes with them whenever she is where they reach, and strikes out, leaps, shakes
	 * her off his back and calls up a storm as his times come. The one of the last book has a head of each element, and lives until he has lost
	 * all of them; the other's three are one, and every blow strikes them all.
	 */
	class FClassicDarkover final : public FClassicFoe
	{
	public:
		using FPart = FClassicDarkoverPart;
		enum EDoes : uint8 { Bites, Breathes };

		FClassicDarkover(FClassicWorld& InWorld, const FClassicFlags& InFlags, int32 Variant)
			: FClassicFoe(InWorld, InFlags, ItsKind), bLast(Variant == 1)
		{
			constexpr uint8 UsualLayer = 2;
			bNoShadow = true;
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetLayer(UsualLayer);
		}

		std::span<FClassicPicture* const> Over() override { return Pictures; }

		bool IsLast() const { return bLast; }
		/** The sound of what burns is another with him. */
		static int32 SoundOf(int32 Sound)
		{
			constexpr int32 Burns = 0x10D, BurnsWithHim = 0x13F;
			return Sound == Burns ? BurnsWithHim : Sound;
		}
		FPart& Makes(uint8 Is, int32 Number = 0) { return static_cast<FPart&>(World.AddTo(*this, std::make_unique<FPart>(World, Flags, *this, Is, Number))); }
		/** One is no more. */
		void Loses(const FPart& Part);

		/** Which place a head has (of none of them: the first). */
		std::size_t SlotOf(const FPart& Head) const
		{
			for (std::size_t Which = 0; Which < Slots.size(); ++Which) { if (Slots[Which].Head == &Head) { return Which; } }
			return 0;
		}
		/** A blow has met one of his heads. */
		void IsStruckAt(const FPart& Head, FClassicCharacter* By);
		bool AreHeadsUnhurt() const { return bHeadsUnhurt; }
		bool IsBiting(const FPart& Head) const { return Slots[SlotOf(Head)].Is == BitesNow; }
		/** A head is drawn with him, in its place's turn. */
		void ShowsHead(const FPart& Head);

		/** What a head has breathed holds it as it is, or no longer. */
		void HoldsHead(const FPart& Thing, bool bHold);
		/** The head that pours poison is turned so far. */
		void TurnsStream(float To)
		{
			Slots[0].Offset = To;
			Slots[0].bToOffset = true;
		}
		/** From the mouth of a head along the way it points to the ground (it shows none: false). */
		bool PointsTo(std::size_t Which, FPoint& From, FPoint& To) const;
		/** Whether a head could reach her now, and it is time for it. */
		bool May(std::size_t Which, EDoes Does) const;
		bool IsSheOnHim() const { return bSheIsOnHim; }
		void Roars() { bRoared = true; }
		void CountsAnother(uint8 Is, int32 More)
		{
			if (const std::size_t Which = CountOf(Is); Which < Counts.size()) { Counts[Which] += More; }
		}
		/** Every pillar of ice that is there. */
		template <typename FDoes>
		void ForPillars(const FDoes& Does) const
		{
			for (FPart* const Each : Pillars) { if (Each != nullptr) { Does(*Each); } }
		}
		using FClassicActor::TrackKey;

	private:
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::Darkover, {100, 100, 10, 60, 13, 0}, ArtOfDarkover, {}};
		enum EMove : uint8 { FightsHer, ClashesNow, UsesHeads, TurnsRound, Leaps, Clashes, ShakesHerOff, StrikesOut, LosesHead, Dies };
		enum EPart : uint8 { LooksAtHer, Waits, DecidesFirst, DecidesNext };
		enum EWant : uint8 { StrikesLeft, StrikesRight, FliesOff = 3, CallsStorm, ShakesOff, OnlyWaits, LeapsAhead, LeapsBack, TurnsToHerNow };
		enum EShows : int16 { Turning, LeapingAhead, LeapingBack, FlyingUp, Landing, Shaking, StrikingLeft, StrikingRight, Gathering, Clashing,
			KnockedBack, Dying = 0xC, Standing = 0x10 };
		/** What a head shows, wherever it is held. */
		enum EHeadShows : int16 { HeadIsStruck = 0x61, HeadIdles, HeadBites, HeadDrawsBreath, HeadBreathes, HeadHasBreathed };
		/** What a head is at. */
		enum EHead : uint8 { Idles, BitesNow, BreathesAgain, DrawsBreath, DrawsLonger, DrawsItsLast, BeginsBreath, BreathesNow, HasBreathed };
		/** How his heads are held: hidden in him while he moves, each by itself while he stands. */
		enum EForm : uint8 { Moves, Stands, Neither };
		struct FSlot
		{
			FPart* Head = nullptr;
			FPart* Thing = nullptr;
			float Angle = 0.0f, Offset = 0.0f;
			uint8 Is = Idles;
			bool bHasThing = false, bToOffset = false, bIsHeld = false, bTurnsNot = false, bGlowsFirst = false, bOnceMore = false;

			/** All but its head, how that is turned, and whether it breathes at once again. */
			void Empty()
			{
				Thing = nullptr;
				Offset = 0.0f;
				Is = Idles;
				bHasThing = bToOffset = bIsHeld = bTurnsNot = bGlowsFirst = false;
			}
			/** The head is busy with something. */
			bool IsBusy() const { return Is != Idles && Is != DrawsLonger && Is != DrawsItsLast; }
		};
		static constexpr uint32 LeftAfter = 1200, RightAfter = 2700, LeapsAfter = 1200, FliesAfter = 3600, ClashesAfter = 2100, ShakesAfter = 600;
		static constexpr std::array<uint32, HowManyHeads> BitesAfter{180, 120, 60};
		static constexpr std::array<std::array<uint32, 3>, HowManyHeads> BreathesAfter{{{180, 180, 300}, {780, 480, 600}, {180, 180, 600}}};
		/** How far a head is turned as it is held, by its place. */
		static constexpr std::array<float, HowManyHeads> HeldAt{0.5934119f, 1.1170107f, 0.9250245f};

		static std::size_t CountOf(uint8 Is)
		{
			constexpr std::array<uint8, 4> Counted{FPart::Ring, FPart::Cube, FPart::Ball, FPart::Needle};
			return static_cast<std::size_t>(std::ranges::find(Counted, Is) - Counted.begin());
		}
		static uint32 Sooner(uint32 Due, uint32 By) { return Due < By ? 0 : Due - By; }

		void Do() override;
		void Reflect() override;
		void Choose() override { SetState(Wants == CallsStorm ? ClashesNow : Wants == ShakesOff ? ShakesHerOff : FightsHer); }
		bool Carry(uint8 Number) override;
		void AnimationSet() override;
		void Prepare(bool bHeld) override;
		void ShowOver(bool bHeld) override;
		void Struck(FClassicCharacter* By) override { SuffersIn(By); }
		int32 SoundOfKey(int32 Sound) const override { return SoundOf(Sound); }

		/** A blow anywhere on him brings some of his times nearer; and it strikes all the heads of the one whose heads are one. */
		void SuffersIn(FClassicCharacter* By);
		void Decide();
		uint8 WantsNow();
		/** As a plan's part begins: toward the place behind her. */
		void GoesBehindHer();
		float BehindHer() const { return Side * -150.0f; }

		bool FightHer();
		bool ChangeAndClash();
		bool UseHeads();
		void UseHead(std::size_t Which);
		FPart* Breathe(std::size_t Which);
		FPart* PourPoison(const FPoint& From, const FPoint& To);
		FPart* GrowPillars(const FPoint& At);
		FPart* GrowNeedles(const FPoint& At);
		bool TurnAround();
		bool LeapAbout();
		bool Clash();
		void CallStorm(uint8 Is);
		void RaiseRocks();
		void HeadsChangePlaces();
		bool StrikeOut();
		bool LoseHead();
		bool FallDown();
		/** What his heads breathe is over at once, and they are at rest. */
		void HeadsStop();
		/** One he has lost falls to the ground. */
		void DropHead(const FPart& Head);

		void SeesWhereSheIs();
		void ShowsHimself();
		void ShowsColours(std::size_t Which);
		void TurnHead(std::size_t Which);
		void GlowsInClash();
		/** Where a head is, as he looks to the right. */
		FPoint PlaceOfHead(std::size_t Which) const;

		int32 HeadsThere() const
		{
			return static_cast<int32>(std::ranges::count_if(Slots, [](const FSlot& Each) { return Each.Head != nullptr; }));
		}
		static uint8 ElementOf(const FSlot& Slot) { return static_cast<uint8>(Slot.Head->Number); }

		bool bLast;
		bool bIsMade = false;
		/** His heads by which they are, and by the places they have now: the middle one is the second. */
		std::array<FPart*, HowManyHeads> Heads{};
		std::array<FSlot, HowManyHeads> Slots{};
		std::size_t Arranged = 0;
		std::array<FPart*, HowManyPillars> Pillars{};
		std::array<FPart*, HowManyRocks> Rocks{};
		FPart* Storm = nullptr;
		/** How many of what may be there but a few times are there. */
		std::array<int32, 4> Counts{};

		uint8 Form = Moves;
		uint8 Wants = OnlyWaits;
		/** The way he looked as his step began. */
		float SideThen = 1.0f;
		bool bShownThisStep = false, bRoared = false, bHeadsUnhurt = false, bNoFloors = false;
		/** She is on the ground; that is his back or one of his heads; or it is at least a rock. */
		bool bSheStands = false, bSheIsOnHim = false, bSheIsBorne = false;
		/** The steps until his heads turn again. */
		uint8 TurnsIn = 0;

		uint32 Clock = 0, LeftDue = LeftAfter, RightDue = RightAfter, LeapsDue = LeapsAfter, FliesDue = FliesAfter, ClashesDue = ClashesAfter, ShakesDue = ShakesAfter;
		uint32 ClockOfBites = 0, ClockOfBreath = 0;
		std::array<uint32, HowManyHeads> BitesDue = BitesAfter, BreathesDue{};

		/** The light over a clash of his: how bright, where it is, and whether it is there. */
		int32 Glows = 0;
		bool bGlows = false, bGlowMirrored = false;
		FPoint GlowAt{};
		FClassicPicture Glow;
		std::array<FClassicPicture, HowManyHeads> Necks;
		std::array<FClassicPicture*, HowManyHeads + 1> Pictures{&Necks[0], &Necks[1], &Necks[2], &Glow};
	};

	FClassicDarkoverPart::FClassicDarkoverPart(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicDarkover& InOf, uint8 InIs, int32 InNumber)
		: FClassicFoe(InWorld, InFlags, KindOf(InIs, InOf.IsLast())), Is(InIs), Number(InNumber), Of(InOf), His(InOf.Presence())
	{
		constexpr std::array<uint8, FallenHead + 1> Layers{2, 2, 2, 2, 5, 5, 2, 2, 7, 3, 7, 5, 5, 7, 7, 0, 7, 7, 3, 4};
		constexpr std::array<int32, 3> OfBalls{540, 356, 178};
		constexpr int32 OfFlames = 300, OfRings = 900, OfPillars = 1800;
		bNoShadow = true;
		bHidesLife = Is != Ring && Is != Cube && Is != Stream;
		bIsFooting = Is == Rock;
		SetLayer(Layers[Is]);
		switch (Is)
		{
			case Ring:
			case Needle: Lasts = OfRings; break;
			case Flame: Lasts = OfFlames; break;
			case Pillar: Lasts = OfPillars; break;
			case Ball: Lasts = OfBalls[Pick({2, 3, 1})]; break;
			default: break;
		}
		Left = Lasts;
		SetState(Is);
		Of.CountsAnother(Is, 1);
		if (World.Fight != nullptr && IsHead())
		{
			if (Of.IsLast()) { World.Fight->ShowLifeOf(*this, static_cast<std::size_t>(Is)); }
			else if (Is == FirstHead) { World.Fight->ShowLifeOf(*this, std::nullopt); }
		}
	}

	FClassicDarkoverPart::~FClassicDarkoverPart()
	{
		if (!His.expired()) { Of.Loses(*this); }
	}

	int32 FClassicDarkoverPart::Shown(int32 Index) const
	{
		constexpr int32 FirstOfAny = 0x61, OfEach = 6, FirstOfFirst = 0x11;
		if (!IsHead() || Index < FirstOfAny || FirstOfAny + OfEach <= Index) { return Index; }
		return Index - FirstOfAny + FirstOfFirst + OfEach * static_cast<int32>(Of.SlotOf(*this));
	}

	int32 FClassicDarkoverPart::SoundOfKey(int32 Sound) const { return FClassicDarkover::SoundOf(Sound); }

	bool FClassicDarkoverPart::Carry(uint8 What)
	{
		constexpr std::size_t OfSmoke = 2;
		constexpr int32 LastThatStrikes = 2, HasReached = 1;
		if (CanBeStruckOff() && bStruckOff) { Stance.bHarmless = true; }
		switch (What)
		{
			case FirstHead:
			case MiddleHead:
			case LastHead:
				Stance.bHeavy = true;
				Stance.bUnhurt = Of.AreHeadsUnhurt();
				return false;
			case Ring:
				BeRing();
				CountDown();
				return false;
			case Cube:
				BeCube();
				CountDown();
				return false;
			case Stream:
				BeStream();
				CountDown();
				return false;
			case EndOfStream:
				if (Beat() == Comes && bIsTold) { EnterBeat(Leaves); }
				break;
			case Flame: BeFlame(); break;
			case Pillar:
				BePillar();
				if (Number == 0) { CountDown(); }
				return false;
			case Gas:
				if (Beat() == Comes) { LeavesAs(GasRises); }
				if (LastThatStrikes < TrackKey(OfSmoke)) { Stance.bHarmless = true; }
				WaitsForNumber();
				StrikeWith(DarkoverBlows[OfGas]);
				break;
			case Ball: BeBall(); break;
			case Needle: BeNeedle(); break;
			case Hand:
				if (Beat() == Comes) { ComesAs(HandReaches); }
				if (Beat() == Stays && KeyBegins(HasReached))
				{
					Of.Roars();
					EnterBeat(Leaves);
				}
				break;
			case FireClash:
			case IceClash:
			case PoisonClash:
				BeClash();
				return false;
			case PoisonRising:
			{
				constexpr int32 HisClash = 9, HasClashed = 6;
				constexpr std::size_t OfClashing = 0x17;
				if (Beat() == Comes) { LeavesAs(PoisonRises); }
				if (LastThatStrikes < TrackKey(OfSmoke) || (Of.Animation() == HisClash && Of.TrackKey(OfClashing) < HasClashed)) { Stance.bHarmless = true; }
				StrikeWith(DarkoverBlows[OfPoisonRising]);
				break;
			}
			case Rock:
				BeRock();
				return false;
			case FallenHead:
				if (Beat() == Comes) { ComesAs(HeadFalls); }
				if (Beat() == Stays)
				{
					if (BeatBegins()) { Press(FallsDown | SlowsDown | SlowsAloft); }
					if (Presses(IsDown)) { LeavesAs(HeadLies); }
				}
				MoveBy(DarkoverHeadFalls);
				break;
			default: return false;
		}
		if (Beat() == Leaves && AnimationOver()) { Ends(); }
		if (Beat() != Comes) { CountDown(); }
		return false;
	}

	void FClassicDarkoverPart::BeRing()
	{
		constexpr float OverHer = -100.0f, LeansBy = 0.5235988f;
		Stance.bHeavy = bFloats = bGroundless = true;
		StrikeWith(DarkoverBlows[OfRing]);
		if (Beat() == Comes && !bIsTold)
		{
			if (BeatBegins()) { Restart(RingBurns); }
			if (const FClassicCharacter* const She = Her())
			{
				const float Up = She->Place[1] + OverHer;
				if (She->Place[0] < Place[0]) { Press(GoesLeft); }
				if (Place[0] < She->Place[0]) { Press(GoesRight); }
				if (Up < Place[1]) { Press(GoesUp); }
				if (Place[1] < Up) { Press(GoesDown); }
			}
			GoBy(DarkoverBallFollows);
			RiseBy(DarkoverBallFollows);
			if (BeatSteps() % 2 == 0) { Tilt = Speed[0] / DarkoverBallFollows.Most * LeansBy; }
			return;
		}
		if (Beat() == Comes) { EnterBeat(Leaves); }
		if (BeatBegins()) { Restart(RingBursts); }
		if (AnimationOver()) { Ends(); }
	}

	void FClassicDarkoverPart::BeCube()
	{
		const bool bIsWhole = Number == 0;
		Stance.bHeavy = true;
		StrikeWith(DarkoverBlows[bIsWhole ? OfCube : OfPiece]);
		if (Beat() == Comes)
		{
			if (bIsTold) { EnterBeat(Leaves); }
			else
			{
				if (BeatBegins())
				{
					Press(FallsDown | SlowsDown | SlowsAloft);
					Restart(CubeFalls + Number);
				}
				if (!Presses(IsDown)) { TurnToFlight(); }
				else
				{
					bIsTold = true;
					Tilt = bIsWhole ? 0.0f : Quarter;
					EnterBeat(Leaves);
					if (bIsWhole)
					{
						ThrowPiece(1);
						ThrowPiece(2);
					}
				}
			}
		}
		if (Beat() == Leaves)
		{
			if (BeatBegins())
			{
				Rest();
				Face(1.0f);
				Restart(bIsWhole ? CubeBreaks : PieceBreaks);
			}
			if (AnimationOver()) { Ends(); }
		}
		MoveBy(bIsWhole ? DarkoverBallFalls : DarkoverPieceFalls);
	}

	void FClassicDarkoverPart::ThrowPiece(int32 Which)
	{
		constexpr std::array<float, 3> Angles{-2.7925267f, -2.6179938f, -2.3561945f}, Speeds{10.0f, 8.0f, 6.0f};
		FClassicDarkoverPart& Made = Of.Makes(Cube, Which);
		Made.PutBeside(*this);
		const float Drawn = Angles[Pick({3, 2, 1})];
		const float Angle = Which == 1 ? Drawn + Quarter : Quarter - Drawn;
		const float Fast = Speeds[Pick({3, 2, 1})];
		Made.Speed = {Cosf(Angle) * Fast, Sinf(Angle) * Fast};
	}

	void FClassicDarkoverPart::BeStream()
	{
		constexpr uint16 SweepsFrom = 60, SweepsUntil = 300, LastOfAll = 0x1A3;
		constexpr float SweepsFor = 240.0f, SweepsBy = 0.4363323f, IsLong = 840.0f;
		StrikeWith(DarkoverBlows[OfPoison]);
		if (Beat() < StaysOn)
		{
			FPoint From = Place, To = Place;
			if (!bIsTold && Beat() == Comes)
			{
				ComesAs(StreamFlows);
				With->Restart(EndSplashes);
			}
			if (bIsTold || !Of.PointsTo(0, From, To)) { EnterBeat(StaysOn); }
			else
			{
				if (SweepsFrom <= BeatSteps())
				{
					if (BeatSteps() < SweepsUntil) { Of.TurnsStream(static_cast<float>(BeatSteps() - SweepsFrom) / -SweepsFor * SweepsBy + TurnsFar); }
					else if (LastOfAll < BeatSteps()) { bIsTold = true; }
					if (Of.IsSheOnHim() && !Of.May(0, FClassicDarkover::Breathes)) { bIsTold = true; }
				}
				const FPoint Way{To[0] - From[0], To[1] - From[1]};
				const float Before = Side, Angle = Atan2f(Way[1], Way[0]);
				PutBeside(Of, {Of.Side * (From[0] - Of.Place[0]), From[1] - Of.Place[1]});
				With->PutBeside(Of, {(To[0] - Of.Place[0]) * Of.Side, To[1] - Of.Place[1]});
				Tilt = Before * (Angle * Before - Quarter) + Quarter;
				Scale[0] = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]) / IsLong;
			}
		}
		if (Beat() != StaysOn) { return; }
		if (BeatBegins())
		{
			Restart(StreamDries);
			With->Restart(EndDries);
			With->IsToldToGo();
			Of.HoldsHead(*this, false);
		}
		if (AnimationOver()) { Ends(); }
	}

	void FClassicDarkoverPart::BeFlame()
	{
		constexpr uint16 AtLeast = 90;
		if (Beat() == Comes) { ComesAs(FlameBurns); }
		if (Beat() == Stays)
		{
			if (BeatBegins()) { Of.HoldsHead(*this, true); }
			if (bIsTold)
			{
				Of.HoldsHead(*this, false);
				LeavesAs(FlameDies);
			}
			else if (AtLeast <= BeatSteps() && Of.IsSheOnHim() && !Of.May(1, FClassicDarkover::Breathes)) { bIsTold = true; }
		}
		WaitsForNumber();
		StrikeWith(DarkoverBlows[OfFlame]);
	}

	void FClassicDarkoverPart::BePillar()
	{
		constexpr int32 LetsGo = 8, BrokeFor = 3;
		constexpr int32 SoundOfBreaking = 0x13F;
		constexpr std::array<int32, HowManyPillars> StillGrows{4, 7, 8, 0xB};
		Stance.bHeavy = true;
		StrikeWith(DarkoverBlows[OfPillar]);
		if (Beat() == Comes)
		{
			if (BeatBegins())
			{
				Play(FirstPillar + Number);
				Of.HoldsHead(*this, true);
			}
			if (Number == 0) { if (KeyBegins(LetsGo)) { Of.HoldsHead(*this, false); } }
			else if (const std::optional<FPoint> At = With != nullptr ? With->MarkedPoint() : std::nullopt) { PutAt(*At); }
			const bool bIsHeldUp = Number == 0 || (With != nullptr && With->Breaking <= BrokeFor);
			if (Life() < 1 || !bIsHeldUp || bIsTold)
			{
				bIsTold = true;
				if (TrackKey() <= StillGrows[static_cast<std::size_t>(Number)]) { Ends(); }
				else
				{
					EnterBeat(Stays);
					Sounds(SoundOfBreaking);
				}
			}
		}
		if (Beat() != Stays) { return; }
		if (BeatBegins())
		{
			Face(1.0f);
			bHidden = true;
			Of.HoldsHead(*this, false);
		}
		PillarBreaks();
	}

	void FClassicDarkoverPart::PillarBreaks()
	{
		constexpr std::array<int32, 3> Shows{0x35, PieceBreaks, CubeBreaks};
		constexpr int32 IsBroken = 0x2E, AllOfIt = 200;
		constexpr float Beside = 50.0f, Leans = 0.34906584f;
		if (const int32 Many = 5 - Number; Breaking < Many)
		{
			const int32 Which = Shows[Pick({3, 5, 4 - Number})];
			const float Way = Tilt - Quarter;
			const float Far = (Between(0.8f, 1.0f) + static_cast<float>(Breaking)) * static_cast<float>(AllOfIt / Many);
			const float X = Between(-Beside, Beside) + Cosf(Way) * Far;
			const float Y = Between(-Beside, Beside) + Sinf(Way) * Far;
			FClassicEffect& Its = LetsPuff(World, *this, Which, {X, Y});
			Its.Turn = Between(-Leans, Leans);
			Its.Larger = Between(static_cast<float>(4 - Number) * 0.1f + 0.8f, 1.2f);
			if (Which == PieceBreaks) { Its.Turn += Quarter; }
		}
		if (Breaking < IsBroken) { ++Breaking; }
		else { Ends(); }
	}

	void FClassicDarkoverPart::BeBall()
	{
		constexpr int32 Half = 6, Whole = 12;
		constexpr float Lower = -0.05f, Higher = 0.05f, Lowest = 0.7f;
		bNear = true;
		Press(WayAhead());
		if (Beat() < IsLeaving && bIsTold)
		{
			EnterBeat(IsLeaving);
			Scale[1] = 1.0f;
			Rest();
		}
		if (Beat() == Comes) { ComesAs(BallRolls); }
		if (Beat() == Stays)
		{
			if (BeatBegins())
			{
				Press(FallsDown | SlowsDown | SlowsAloft);
				if (Her() != nullptr) { Face(SideOf(HerX())); }
				Number = 0;
			}
			if (!Presses(IsDown))
			{
				Scale[1] = 1.0f;
				Number = 0;
			}
			else
			{
				Scale[1] = Number < Half ? static_cast<float>(Number) * Lower + 1.0f : Number < Whole ? static_cast<float>(Number - Half) * Higher + Lowest : 1.0f;
				++Number;
				GoBy(DarkoverBallWalks);
			}
		}
		if (Beat() == IsLeaving) { LeavesAs(BallBursts); }
		MoveBy(DarkoverBallWalks);
		StrikeWith(DarkoverBlows[OfBall]);
	}

	void FClassicDarkoverPart::BeNeedle()
	{
		constexpr int32 LetsGo = 10;
		constexpr std::size_t OfNeedles = 2;
		bGrips = true;
		if (Beat() == Comes)
		{
			if (BeatBegins())
			{
				bHidden = true;
				Of.HoldsHead(*this, true);
			}
			if (Number <= BeatSteps())
			{
				bHidden = false;
				EnterBeat(Stays);
			}
		}
		if (Beat() == Stays)
		{
			if (BeatBegins()) { Restart(NeedleGrows); }
			if (bIsTold)
			{
				EnterBeat(IsLeaving);
				Of.HoldsHead(*this, false);
			}
			else if (KeyBegins(LetsGo, OfNeedles)) { EnterBeat(StaysOn); }
		}
		if (Beat() == StaysOn)
		{
			if (BeatBegins()) { Of.HoldsHead(*this, false); }
			if (bIsTold) { EnterBeat(IsLeaving); }
		}
		if (Beat() == IsLeaving) { LeavesAs(NeedleBreaks); }
		StrikeWith(DarkoverBlows[OfNeedle]);
	}

	void FClassicDarkoverPart::BeClash()
	{
		struct FStorm { int16 Comes, Goes; uint16 For; };
		constexpr std::array<FStorm, 3> Storms{{{FireComes, FireGoes, 360}, {IceComes, IceGoes, 600}, {PoisonComes, PoisonGoes, 600}}};
		constexpr uint8 IsOver = 3;
		constexpr float OverView = -64.0f, Slides = 0.1f, AheadOf = 950.0f, BehindOf = 250.0f, Highest = 550.0f, Lowest = 75.0f;
		constexpr int32 DripsFrom = 2, Drips = 60;
		const FStorm& It = Storms[Is - FireClash];
		FClassicCharacter* const She = Her();
		Stance.bHeavy = true;
		if (Beat() == Comes)
		{
			if (Is == IceClash && She != nullptr) { HerSpeed = She->Speed[0]; }
			ComesAs(It.Comes);
		}
		if (Beat() == Stays && It.For <= BeatSteps()) { EnterBeat(StaysOn); }
		if (Is == PoisonClash) { PutAt({World.Camera[0], OverView}); }
		else { bGrips = true; }
		if (Is == PoisonClash)
		{
			StrikeWith(DarkoverBlows[OfPoisonClash]);
			if (She != nullptr && Animation() == PoisonComes && DripsFrom <= TrackKey())
			{
				const float Middle = She->Middle()[1];
				if (Number == 0 && Place[1] - Highest < Middle && Middle < Place[1] - Lowest)
				{
					StrikeNow(DarkoverBlows[OfPoisonClash], *She);
					Number = Drips;
				}
				if (Number != 0) { --Number; }
			}
		}
		else if (Is == IceClash && She != nullptr)
		{
			if (!She->IsOffGround() && She->Bearer == nullptr && IsWithin(AheadOf, BehindOf)) { She->Speed[0] = HerSpeed + (She->Speed[0] - HerSpeed) * Slides; }
			HerSpeed = She->Speed[0];
		}
		else if (Is == FireClash)
		{
			StrikeWith(DarkoverBlows[OfFireClash]);
			WaitsForNumber();
		}
		if (Beat() == StaysOn && (Is == PoisonClash ? KeyBegins(DripsFrom) : AnimationOver())) { EnterBeat(IsOver); }
		if (Beat() != IsOver) { return; }
		if (BeatBegins()) { Restart(It.Goes); }
		if (AnimationOver()) { Ends(); }
	}

	void FClassicDarkoverPart::BeRock()
	{
		enum EWithin : uint8 { Rises, IsUp, Sinks, HowMany };
		constexpr int32 LastCall = 3;
		bGrips = Stance.bHeavy = true;
		const int32 Height = Beat() / HowMany;
		if (Beat() % HowMany == Rises)
		{
			if (BeatBegins()) { Play(FirstRock + Height * 2); }
			if (Life() < 1) { EnterBeat(static_cast<uint8>(Beat() + Sinks)); }
			else if (AnimationOver()) { EnterBeat(static_cast<uint8>(Beat() + IsUp)); }
		}
		if (Beat() % HowMany == IsUp)
		{
			if (Life() < 1) { EnterBeat(static_cast<uint8>(Beat() + 1)); }
			else if (Height < Number)
			{
				if (Number < LastCall)
				{
					EnterBeat(static_cast<uint8>(Beat() + 2));
					Again();
				}
				else { EnterBeat(static_cast<uint8>(Beat() + 1)); }
			}
		}
		if (Beat() % HowMany != Sinks) { return; }
		Stance.bHeavy = false;
		Stance.bPassesThrough = true;
		if (BeatBegins()) { Restart(Animation() + 1); }
		if (AnimationOver()) { Ends(); }
	}

	void FClassicDarkoverPart::Struck(FClassicCharacter* By)
	{
		if (IsHead())
		{
			LoseLife(By, NoState);
			Of.IsStruckAt(*this, By);
		}
		else if (CanBeStruckOff()) { bIsTold = bStruckOff = true; }
		else if (Is == Pillar || Is == Rock)
		{
			LoseLife(By, NoState);
			if (Is == Pillar)
			{
				Of.ForPillars([this](FClassicDarkoverPart& Each) { if (&Each != this && !Each.bIsTold) { SharesBlowWith(Each); } });
			}
			if (Life() < 1) { bStruckOff = true; }
		}
	}

	void FClassicDarkoverPart::Prepare(bool bHeld)
	{
		constexpr int32 Snaps = 2;
		constexpr std::size_t OfJaws = 5;
		if (IsHead())
		{
			bUndrawn = true;
			const bool bBites = Of.IsBiting(*this);
			if (bBites) { StrikeWith(DarkoverBlows[OfBite]); }
			if (!bBites || !KeyBegins(Snaps, OfJaws)) { Stance.bHarmless = true; }
		}
		else if (Is == Stream) { bUndrawn = std::exchange(bDrawnByHim, false); }
		else if (Is == Pillar && bMetNow) { Of.ForPillars([](FClassicDarkoverPart& Each) { Each.IsMetToo(); }); }
		FClassicFoe::Prepare(bHeld);
	}

	void FClassicDarkoverPart::ShowOver(bool)
	{
		if (!IsHead()) { return; }
		Of.ShowsHead(*this);
		Picture.bShown = false;
	}

	void FClassicDarkover::Loses(const FPart& Part)
	{
		CountsAnother(Part.Is, -1);
		const auto Forgets = [&Part](FPart*& Each) { if (Each == &Part) { Each = nullptr; } };
		for (FSlot& Each : Slots)
		{
			Forgets(Each.Head);
			if (Each.Thing != &Part) { continue; }
			Each.Thing = nullptr;
			Each.bHasThing = false;
		}
		for (FPart*& Each : Heads) { Forgets(Each); }
		for (FPart*& Each : Rocks) { Forgets(Each); }
		for (FPart*& Each : Pillars)
		{
			Forgets(Each);
			if (Each != nullptr) { Forgets(Each->With); }
		}
		Forgets(Storm);
	}

	void FClassicDarkover::HoldsHead(const FPart& Thing, bool bHold)
	{
		for (FSlot& Each : Slots)
		{
			if (Each.Head != nullptr && Each.Thing == &Thing) { Each.bIsHeld = Each.bTurnsNot = bHold; }
		}
	}

	void FClassicDarkover::IsStruckAt(const FPart& Head, FClassicCharacter* By)
	{
		Head.SharesBlowWith(*this);
		for (const FSlot& Each : Slots) { if (Each.Head != nullptr && Each.Head != &Head) { Head.SharesBlowWith(*Each.Head); } }
		TakeStrikerOf(Head);
		SuffersIn(By);
		if (0 < Head.Life()) { return; }
		if (!bLast || HeadsThere() < 2) { return SetState(Dies); }
		TakeBlowOf(Head);
		SetState(LosesHead);
	}

	void FClassicDarkover::SuffersIn(FClassicCharacter* By)
	{
		constexpr uint32 EachBlow = 30;
		if (1 < HeadsThere()) { ClashesDue = Sooner(ClashesDue, EachBlow); }
		ShakesDue = Sooner(ShakesDue, EachBlow);
		if (bLast) { return; }
		for (const FSlot& Each : Slots) { if (Each.Head != nullptr) { Each.Head->Suffers(By); } }
	}

	bool FClassicDarkover::PointsTo(std::size_t Which, FPoint& From, FPoint& To) const
	{
		constexpr std::array<std::size_t, HowManyHeads> Along{3, 3, 1};
		const FPart* const Head = Slots[Which].Head;
		const std::optional<FPoint> First = Head != nullptr ? Head->MarkedPoint() : std::nullopt;
		const std::optional<FPoint> Second = First ? Head->MarkedPoint(Along[Which]) : std::nullopt;
		if (!Second) { return false; }
		const float Angle = Atan2f((*Second)[0] - (*First)[0], (*Second)[1] - (*First)[1]);
		From = *First;
		To[0] = From[0] + Tanf(Angle) * (Ground - From[1]);
		To[1] = World.Floors.At(World.Within(To[0])).value_or(0.0f);
		return true;
	}

	bool FClassicDarkover::May(std::size_t Which, EDoes Does) const
	{
		constexpr float StepsOn = 10.0f;
		constexpr int32 ThreeOfThem = 3, TwoOfThem = 2;
		static constexpr std::array<FZone, HowManyHeads> Reach{{{550.0f, -500.0f, 700.0f, -275.0f}, {300.0f, -350.0f, 550.0f, -100.0f}, {50.0f, -250.0f, 250.0f, -25.0f}}};
		constexpr std::array<std::array<float, 2>, 3> OfMiddle{{{-100.0f, 1220.0f}, {150.0f, 970.0f}, {-50.0f, 1170.0f}}};
		const FSlot& Slot = Slots[Which];
		const FClassicCharacter* const She = Her();
		if (Slot.Head == nullptr || She == nullptr) { return false; }
		if (Does == Bites)
		{
			const FPoint Then{She->Speed[0] * StepsOn + She->Place[0], She->Speed[1] * StepsOn + She->Place[1]};
			return Reach[Which].Holds(Place, Side, Then) && BitesDue[Which] <= ClockOfBites;
		}
		const float Far = std::fabs(She->Place[0] - Place[0]);
		const auto IsThere = [this](uint8 Is) { return Counts[CountOf(Is)]; };
		const auto IsBetween = [Far](float Least, float Most) { return Least <= Far && Far <= Most; };
		const uint8 Element = ElementOf(Slot);
		bool bMay = false;
		if (Which == 0)
		{
			bMay = Element == Fire ? IsThere(FPart::Ring) < ThreeOfThem
				: Element == Ice ? IsBetween(650.0f, 1500.0f) && IsThere(FPart::Cube) < ThreeOfThem : IsBetween(700.0f, 1400.0f);
		}
		else if (Which == 1)
		{
			bMay = IsBetween(OfMiddle[Element][0], OfMiddle[Element][1]) && Slot.Thing == nullptr;
			if (Element == Ice) { bMay = bMay && Pillars[0] == nullptr; }
			if (Element == Fire) { bMay = bMay && (Storm == nullptr || Storm->Is != FPart::FireClash); }
		}
		else { bMay = Element == Fire ? IsThere(FPart::Ball) < ThreeOfThem : Element == Ice ? IsThere(FPart::Needle) < TwoOfThem : !bRoared; }
		return bMay && BreathesDue[Which] <= ClockOfBreath;
	}

	void FClassicDarkover::Do()
	{
		if (!bIsMade)
		{
			for (std::size_t Which = 0; Which < Heads.size(); ++Which)
			{
				Heads[Which] = Slots[Which].Head = &Makes(static_cast<uint8>(Which), bLast ? static_cast<int32>(Which) : 0);
				BreathesDue[Which] = BreathesAfter[Which][ElementOf(Slots[Which])];
			}
			bIsMade = true;
		}
		FClassicFoe::Do();
	}

	void FClassicDarkover::Reflect()
	{
		// A head he let fall is his no more.
		for (const FSlot& Each : Slots)
		{
			if (Each.Head != nullptr && Each.Head->bGone)
			{
				const FPart& Gone = *Each.Head;
				Loses(Gone);
			}
		}
		Stance.bPassesThrough = Stance.bHeavy = true;
		bShownThisStep = bHeadsUnhurt = bNoFloors = false;
		SideThen = Side;
		Decide();
	}

	void FClassicDarkover::Decide()
	{
		if (Form != Stands || Her() == nullptr)
		{
			Wants = OnlyWaits;
			return;
		}
		std::array<std::array<bool, 2>, HowManyHeads> Can{};
		for (std::size_t Which = 0; Which < Slots.size(); ++Which) { Can[Which] = {May(Which, Bites), May(Which, Breathes)}; }
		for (std::size_t Which = 0; Which < Slots.size(); ++Which)
		{
			if (Slots[Which].Is == Idles && (Can[Which][Bites] || Can[Which][Breathes])) { Slots[Which].Is = Can[Which][Bites] ? BitesNow : DrawsBreath; }
		}
		Wants = std::ranges::any_of(Slots, &FSlot::IsBusy) ? static_cast<uint8>(OnlyWaits) : WantsNow();
	}

	uint8 FClassicDarkover::WantsNow()
	{
		constexpr FZone OnTheLeft{-100.0f, -200.0f, 790.0f, 50.0f}, OnTheRight{450.0f, -350.0f, 840.0f, 50.0f};
		constexpr float LeapsFrom = 1100.0f, LeapsTo = 2000.0f;
		if (ClashesDue <= Clock) { return CallsStorm; }
		if (ShakesDue <= Clock && bSheStands && bSheIsOnHim) { return ShakesOff; }
		if (FliesDue <= Clock) { return FliesOff; }
		if (LeftDue <= Clock && HasHerIn(OnTheLeft)) { return StrikesLeft; }
		if (RightDue <= Clock && HasHerIn(OnTheRight)) { return StrikesRight; }
		const bool bLeaps = LeapsDue <= Clock;
		if (0.0f <= SideOf(HerX() + BehindHer()) * Side)
		{
			const float Far = OffHer();
			return bLeaps && 0.0f < SideOf(HerX()) * Side && LeapsFrom <= Far && Far <= LeapsTo ? LeapsAhead : OnlyWaits;
		}
		return Pick({bLeaps ? 3 : 0, 1}) == 0 ? LeapsBack : TurnsToHerNow;
	}

	void FClassicDarkover::AnimationSet()
	{
		FClassicFoe::AnimationSet();
		const uint8 Was = std::exchange(Form, static_cast<uint8>(Animation() == Standing ? Stands : Animation() <= Dying ? Moves : Neither));
		if (Form == Moves) { for (const FSlot& Each : Slots) { if (Each.Head != nullptr) { Each.Head->Play(HeadIsStruck); } } }
		if (Form != Stands || Was == Stands) { return; }
		for (FSlot& Each : Slots)
		{
			Each.Empty();
			Each.Angle = 0.0f;
		}
	}

	bool FClassicDarkover::Carry(uint8 Number)
	{
		bool bOver = false;
		switch (Number)
		{
			case FightsHer: return FightHer();
			case ClashesNow: return ChangeAndClash();
			case UsesHeads: return UseHeads();
			case TurnsRound: return TurnAround();
			case Leaps: return LeapAbout();
			case Clashes: return Clash();
			case ShakesHerOff:
				if (Beat() == 0)
				{
					if (BeatBegins()) { Restart(Shaking); }
					else { bOver = AnimationOver(); }
					if (bOver) { ShakesDue = Clock + ShakesAfter; }
					else { bNoFloors = true; }
				}
				MoveBy(DarkoverMoves);
				return bOver;
			case StrikesOut: return StrikeOut();
			case LosesHead: return LoseHead();
			case Dies: return FallDown();
			default: return false;
		}
	}

	void FClassicDarkover::GoesBehindHer()
	{
		if (Part() == LooksAtHer && Begins() && Her() != nullptr) { Press(WayTo(HerX() + BehindHer())); }
	}

	bool FClassicDarkover::FightHer()
	{
		constexpr std::array<uint8, 4> InOrder{TurnsRound, UsesHeads, StrikesOut, Leaps};
		GoesBehindHer();
		if (Part() == Waits && Wants != OnlyWaits) { Enter(DecidesFirst); }
		if (Part() == DecidesFirst && Begins())
		{
			if (Wants == StrikesRight) { Hold(GoesDown); }
			else if (Wants == StrikesLeft) { Hold(0); }
			else { Enter(DecidesNext); }
		}
		if (Part() == DecidesNext && Begins())
		{
			if (Wants == FliesOff) { Hold(0); }
			else if (Wants == LeapsAhead) { Hold(WayAhead()); }
			else if (Wants == LeapsBack) { Hold(GoesDown); }
			else { Next(); }
		}
		return Row(InOrder);
	}

	bool FClassicDarkover::ChangeAndClash()
	{
		constexpr std::array<uint8, 2> InOrder{TurnsRound, Clashes};
		constexpr int32 IsLastChange = 0x12;
		GoesBehindHer();
		if (Part() == 1)
		{
			if (Begins() && bLast) { Hold(Strikes); }
			if (Holds() && KeyBegins(IsLastChange, 1)) { Hold(0); }
		}
		return Row(InOrder);
	}

	bool FClassicDarkover::UseHeads()
	{
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				Play(Standing);
				for (FSlot& Each : Slots)
				{
					if (Each.Head != nullptr) { Each.Head->Play(HeadIdles); }
					Each.Empty();
					if (std::exchange(Each.bOnceMore, false)) { Each.Is = BreathesAgain; }
				}
			}
			if (Form == Stands) { for (std::size_t Which = 0; Which < Slots.size(); ++Which) { if (Slots[Which].Head != nullptr) { UseHead(Which); } } }
		}
		MoveBy(DarkoverMoves);
		return false;
	}

	void FClassicDarkover::UseHead(std::size_t Which)
	{
		constexpr float TurnsLow = 0.05235988f;
		/** The key at which each breathes, by its element, and the first of the tracks that have it. */
		constexpr std::array<std::array<int32, 3>, HowManyHeads> BreathesAt{{{11, 8, 6}, {10, 8, 8}, {10, 6, 5}}};
		constexpr std::size_t FirstTrack = 2;
		FSlot& Slot = Slots[Which];
		FPart& Head = *Slot.Head;
		const uint8 Element = ElementOf(Slot);
		// What a head breathes only for a moment it breathes twice.
		const bool bTwice = (Which == 0 && Element == Fire) || (Which == 2 && Element != Poison);
		bool bFirst = true;
		uint8 Was = Slot.Is;
		do
		{
			Was = Slot.Is;
			switch (Was)
			{
				case Idles: Head.Play(HeadIdles); break;
				case BitesNow:
					Head.Play(HeadBites);
					if (Head.AnimationOver())
					{
						Slot.Empty();
						BitesDue[Which] = ClockOfBites + BitesAfter[Which];
					}
					break;
				case BreathesAgain:
					Slot.bGlowsFirst = true;
					Slot.Is = BeginsBreath;
					break;
				case DrawsBreath:
					Slot.Is = Which == 1 || Pick({1, 2}) == 0 ? DrawsLonger : DrawsItsLast;
					if (Slot.Is == DrawsItsLast) { Slot.bOnceMore = bTwice; }
					break;
				case DrawsLonger:
				case DrawsItsLast:
					Head.Play(HeadDrawsBreath);
					if (!bFirst || !Head.AnimationOver()) { break; }
					if (Was == DrawsLonger) { Slot.bOnceMore = bTwice; }
					Slot.Is = Was == DrawsLonger ? DrawsItsLast : BeginsBreath;
					break;
				case BeginsBreath:
					if (Element == Poison && (Which != 1 || bSheIsOnHim))
					{
						Slot.Offset = Which == 2 ? TurnsLow : TurnsFar;
						Slot.bToOffset = true;
					}
					Slot.Is = BreathesNow;
					Slot.bOnceMore = false;
					break;
				case BreathesNow:
					Head.Play(HeadBreathes);
					if (!Slot.bHasThing && Head.KeyBegins(BreathesAt[Which][Element], FirstTrack + Element))
					{
						FPart* const Made = Breathe(Which);
						Slot.Thing = Made;
						Slot.bHasThing = Made != nullptr;
						Slot.bTurnsNot = Slot.bTurnsNot || Which == 1;
						Slot.bIsHeld = Slot.bIsHeld || (Which == 0 && Element == Poison);
					}
					if (Head.AnimationOver() && !Slot.bIsHeld)
					{
						Slot.bToOffset = Slot.bTurnsNot = false;
						Slot.Is = HasBreathed;
					}
					break;
				case HasBreathed:
					Head.Play(HeadHasBreathed);
					if (Head.AnimationOver())
					{
						Slot.Empty();
						BreathesDue[Which] = ClockOfBreath + BreathesAfter[Which][Element];
					}
					break;
				default: break;
			}
			bFirst = false;
		}
		while (Was != Slot.Is);
	}

	FClassicDarkoverPart* FClassicDarkover::Breathe(std::size_t Which)
	{
		constexpr float OfFireballs = 12.0f, OfCubes = 10.0f, NoWay = 1.1920929e-07f;
		const uint8 Element = ElementOf(Slots[Which]);
		FPoint From = Place, To = Place;
		const bool bPoints = PointsTo(Which, From, To);
		const auto Shoots = [&](uint8 Is, float Fast)
		{
			FPart& Made = Makes(Is);
			Made.PutBeside(*this, {(From[0] - Place[0]) * SideThen, From[1] - Place[1]});
			const FPoint Way{To[0] - From[0], To[1] - From[1]};
			const float Far = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
			if (NoWay <= Far) { Made.Speed = {Way[0] * (Fast / Far), Way[1] * (Fast / Far)}; }
			return &Made;
		};
		const auto PutsAt = [&](uint8 Is)
		{
			FPart& Made = Makes(Is);
			Made.PutAt(To);
			return &Made;
		};
		if (Which == 0)
		{
			switch (Element)
			{
				case Fire: return Shoots(FPart::Ring, OfFireballs);
				case Ice: return Shoots(FPart::Cube, OfCubes);
				default: return PourPoison(From, To);
			}
		}
		if (Which == 1)
		{
			if (!bPoints) { return nullptr; }
			switch (Element)
			{
				case Fire: return PutsAt(FPart::Flame);
				case Ice: return GrowPillars(To);
				default: return PutsAt(FPart::Gas);
			}
		}
		switch (Element)
		{
			case Fire: return Shoots(FPart::Ball, OfFireballs);
			case Ice: return GrowNeedles(To);
			default:
			{
				FPart& Made = Makes(FPart::Hand);
				Made.PutBeside(*this);
				return &Made;
			}
		}
	}

	FClassicDarkoverPart* FClassicDarkover::PourPoison(const FPoint& From, const FPoint& To)
	{
		FPart& Made = Makes(FPart::Stream);
		FPart& End = Makes(FPart::EndOfStream);
		End.PutBeside(*this, {(To[0] - Place[0]) * SideThen, To[1] - Place[1]});
		Made.PutBeside(*this, {(From[0] - Place[0]) * SideThen, From[1] - Place[1]});
		Made.With = &End;
		End.With = &Made;
		return &Made;
	}

	FClassicDarkoverPart* FClassicDarkover::GrowPillars(const FPoint& At)
	{
		constexpr float OverHer = -100.0f;
		for (FPart*& Each : Pillars) { if (Each != nullptr) { std::exchange(Each, nullptr)->LosesAll(); } }
		for (std::size_t Which = Pillars.size(); Which-- != 0;)
		{
			Pillars[Which] = &Makes(FPart::Pillar);
			Pillars[Which]->Number = static_cast<int32>(Which);
		}
		for (std::size_t Which = 0; Which < Pillars.size(); ++Which)
		{
			FPart& Each = *Pillars[Which];
			Each.With = Which == 0 ? nullptr : Pillars[Which - 1];
			Each.Owner = Each.With;
			Each.PutAt(At);
			Each.Face(static_cast<float>((Draw() & 1) * 2 - 1));
		}
		const FPoint Hers = Her() != nullptr ? Her()->Place : At;
		const float Lies = Quarter - Atan2f(-(Hers[1] + OverHer - At[1]), Hers[0] - At[0]);
		const float Much = std::fabs(Lies);
		const float Most = (Much < 0.5235988f ? 0.17453292f : Much < 1.0471976f ? 0.34906584f : 0.5235988f) * (Lies < 0.0f ? -1.0f : 1.0f);
		float More = 0.0f, Leans = 0.0f;
		for (FPart* const Each : Pillars)
		{
			More = Between(More, Most);
			Leans += More;
			Each->Tilt = Leans;
		}
		return Pillars[0];
	}

	FClassicDarkoverPart* FClassicDarkover::GrowNeedles(const FPoint& At)
	{
		constexpr float Apart = 80.0f, Most = 20.0f, Least = -10.0f;
		constexpr int32 Later = 0x1E;
		FPart& First = Makes(FPart::Needle);
		First.PutAt({SideThen * -Apart + Between(Most, Least) + At[0], At[1]});
		FPart& Second = Makes(FPart::Needle, Later);
		Second.PutAt({SideThen * Apart + Between(Most, Least) + At[0], At[1]});
		return &Second;
	}

	bool FClassicDarkover::TurnAround()
	{
		constexpr int32 FirstStep = 4, LastStep = 5, Every = 3;
		constexpr float Back = -100.0f;
		constexpr uint32 LeftSooner = 360, LeapsSooner = 600;
		const bool bOver = TurnsAbout(Turning);
		if (Animation() == Turning)
		{
			if (const int32 At = TrackKey(1); FirstStep <= At && At <= LastStep && BeatSteps() % Every == 0) { Place[0] += Side * Back; }
			if (bOver)
			{
				LeftDue = Sooner(LeftDue, LeftSooner);
				LeapsDue = Sooner(LeapsDue, LeapsSooner);
			}
		}
		MoveBy(DarkoverMoves);
		return bOver;
	}

	bool FClassicDarkover::LeapAbout()
	{
		enum : uint8 { SeesWhere, GoesAhead, GoesBack, FliesUp, IsAloft, ComesDown, HasLanded };
		constexpr int32 PushesOff = 3, TakesOff = 4;
		constexpr uint16 AloftFor = 0x3D;
		constexpr float FromHer = 400.0f, AtMost = 1200.0f;
		if (Beat() == SeesWhere)
		{
			const uint32 Ways = Presses() & (AnyWay | GoesDown);
			EnterBeat((Ways & WayAhead()) != 0 ? GoesAhead : (Ways & (WayBack() | GoesDown)) != 0 ? GoesBack : FliesUp);
		}
		if (Beat() == GoesAhead || Beat() == GoesBack)
		{
			const bool bAhead = Beat() == GoesAhead;
			if (BeatBegins()) { Restart(bAhead ? LeapingAhead : LeapingBack); }
			if (TrackKey(1) == PushesOff) { Push(bAhead ? DarkoverMoves.Gain : -DarkoverMoves.Gain, DarkoverMoves.Most); }
			if (AnimationOver())
			{
				LeapsDue = Clock + LeapsAfter;
				return true;
			}
		}
		if (Beat() == FliesUp)
		{
			if (BeatBegins()) { Restart(FlyingUp); }
			if (KeyBegins(TakesOff, 1)) { EnterBeat(IsAloft); }
		}
		if (Beat() == IsAloft)
		{
			if (BeatBegins()) { Lift(DarkoverMoves.Lifts, DarkoverMoves.MostLift); }
			if (BeatSteps() < AloftFor) { Press(Aloft); }
			else { EnterBeat(ComesDown); }
		}
		if (Beat() == ComesDown)
		{
			if (BeatBegins() && Her() != nullptr)
			{
				Face(SideOf(HerX()));
				const float X = Her()->SideOf(Place[0]) * FromHer + HerX();
				if (std::fabs(Place[0] - X) <= AtMost) { Place[0] = World.Around(X); }
				else { Place[0] += SideOf(X) * AtMost; }
			}
			if (Presses(IsDown)) { EnterBeat(HasLanded); }
		}
		if (Beat() == HasLanded)
		{
			StrikeWith(DarkoverBlows[OfLanding]);
			if (BeatBegins()) { Restart(Landing); }
			if (AnimationOver())
			{
				FliesDue = Clock + FliesAfter;
				return true;
			}
		}
		MoveBy(DarkoverMoves);
		return false;
	}

	bool FClassicDarkover::Clash()
	{
		enum : uint8 { Gathers, HeadsChange, BringsStorm };
		constexpr int32 StrikesAt = 10, ChangesAt = 0x11, StormAt = 1, FloorsFrom = 0xC;
		constexpr std::size_t OfStorm = 0x17;
		constexpr float LaterInIt = 72.0f;
		constexpr std::array<uint8, 3> Storms{FPart::FireClash, FPart::IceClash, FPart::PoisonRising};
		bHeadsUnhurt = true;
		StrikeWith(DarkoverBlows[OfClash]);
		const bool bAtOnce = !bLast || HeadsThere() < 2;
		if (Beat() == Gathers)
		{
			if (BeatBegins()) { Restart(Gathering); }
			if (KeyBegins(bAtOnce ? StrikesAt : ChangesAt, 1)) { EnterBeat(bAtOnce ? BringsStorm : HeadsChange); }
		}
		if (Beat() == HeadsChange && KeyBegins(ChangesAt, 1))
		{
			if (Presses(Strikes)) { HeadsChangePlaces(); }
			else { EnterBeat(BringsStorm); }
		}
		bool bOver = false;
		if (Beat() == BringsStorm)
		{
			if (BeatBegins()) { Restart(Clashing, bAtOnce ? LaterInIt : 0.0f); }
			if (KeyBegins(StormAt, OfStorm) && Slots[1].Head != nullptr)
			{
				CallStorm(Storms[ElementOf(Slots[1])]);
				if (bLast) { RaiseRocks(); }
			}
			bOver = AnimationOver();
			if (bOver) { ClashesDue = Clock + ClashesAfter; }
		}
		if (!bOver && TrackKey(1) < FloorsFrom) { bNoFloors = true; }
		MoveBy(DarkoverMoves);
		return bOver;
	}

	void FClassicDarkover::CallStorm(uint8 Is)
	{
		if (Storm != nullptr) { Storm->Ends(); }
		Storm = &Makes(Is);
		Storm->PutBeside(*this);
		if (Is == FPart::PoisonRising) { Storm = &Makes(FPart::PoisonClash); }
	}

	void FClassicDarkover::RaiseRocks()
	{
		constexpr std::array<float, HowManyRocks> At{1000.0f, 2500.0f, 4000.0f, 5500.0f};
		constexpr int32 LastCall = 3;
		for (std::size_t Which = 0; Which < Rocks.size(); ++Which)
		{
			if (Rocks[Which] == nullptr)
			{
				Rocks[Which] = &Makes(FPart::Rock);
				Rocks[Which]->Place[0] = World.Around(At[Which]);
			}
			else if (Rocks[Which]->Number < LastCall) { ++Rocks[Which]->Number; }
		}
	}

	void FClassicDarkover::HeadsChangePlaces()
	{
		/** Which head is in the middle, and which are the others; those have the places after it as far as they are there. */
		constexpr std::array<std::array<uint8, HowManyHeads>, 6> Rows{{{1, 0, 2}, {0, 2, 1}, {2, 1, 0}, {1, 2, 0}, {0, 1, 2}, {2, 0, 1}}};
		constexpr std::array<uint8, HowManyHeads> Places{1, 0, 2};
		if (HeadsThere() == 0) { return; }
		do { Arranged = (Arranged + 1) % Rows.size(); }
		while (Heads[Rows[Arranged][0]] == nullptr);
		for (FSlot& Each : Slots) { Each.Head = nullptr; }
		std::size_t Many = 0;
		for (const uint8 Which : Rows[Arranged]) { if (Heads[Which] != nullptr) { Slots[Places[Many++]].Head = Heads[Which]; } }
	}

	bool FClassicDarkover::StrikeOut()
	{
		enum : uint8 { SeesHow, ToTheLeft, ToTheRight };
		constexpr std::size_t OfWind = 0x12;
		constexpr int32 LastOfWind = 4;
		constexpr float Nearest = 50.0f, Farthest = 550.0f, Drives = 12.0f, Over = 1000.0f, AtMost = 12.0f;
		if (Beat() == SeesHow) { EnterBeat(Presses(GoesDown) ? ToTheLeft : ToTheRight); }
		bool bOver = false;
		if (Beat() == ToTheLeft)
		{
			StrikeWith(DarkoverBlows[OfLeft]);
			if (BeatBegins()) { Restart(StrikingLeft); }
			bOver = AnimationOver();
			if (bOver) { RightDue = Clock + RightAfter; }
		}
		if (Beat() == ToTheRight)
		{
			StrikeWith(DarkoverBlows[bRoared ? OfRightRoared : OfRight]);
			if (BeatBegins()) { Restart(StrikingRight); }
			if (const int32 At = TrackKey(OfWind); 1 <= At && At <= LastOfWind && Her() != nullptr)
			{
				const float Ahead = Side * (HerX() - Place[0]);
				if (Nearest < Ahead && Ahead < Farthest) 
				{
					Her()->Speed[0] = std::clamp(Side * Drives * ((Over - (Ahead - Nearest)) / Over) + Her()->Speed[0], -AtMost, AtMost);
				}
			}
			bOver = AnimationOver();
			if (bOver)
			{
				bRoared = false;
				LeftDue = Clock + LeftAfter;
			}
		}
		MoveBy(DarkoverMoves);
		return bOver;
	}

	void FClassicDarkover::HeadsStop()
	{
		for (FSlot& Each : Slots)
		{
			if (Each.Thing != nullptr && (Each.Thing->Is == FPart::Stream || Each.Thing->Is == FPart::Flame)) { Each.Thing->IsToldToGo(); }
			Each.Empty();
		}
	}

	bool FClassicDarkover::LoseHead()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				HeadsStop();
				Restart(KnockedBack);
				int32 Whole = 0;
				for (const FSlot& Each : Slots)
				{
					if (Each.Head == nullptr) { continue; }
					if (0 < Each.Head->Life())
					{
						++Whole;
						continue;
					}
					DropHead(*Each.Head);
					Each.Head->Ends();
				}
				if (Whole == 0)
				{
					SetState(Dies);
					return true;
				}
			}
			bOver = AnimationOver();
		}
		if (bOver) { Wants = CallsStorm; }
		else { bHeadsUnhurt = bNoFloors = true; }
		MoveBy(DarkoverMoves);
		return bOver;
	}

	void FClassicDarkover::DropHead(const FPart& Head)
	{
		const FPoint At = PlaceOfHead(SlotOf(Head));
		LetsPuff(World, *this, HeadBreaksOff, At);
		FPart& Falls = Makes(FPart::FallenHead);
		Falls.PutBeside(*this, At);
		Falls.IsThrownFrom(*this);
	}

	bool FClassicDarkover::FallDown()
	{
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				HeadsStop();
				Restart(Dying);
			}
			if (AnimationOver()) { SetState(StaysDead); }
		}
		bHeadsUnhurt = bNoFloors = true;
		MoveBy(DarkoverMoves);
		return false;
	}

	FClassicActor::FPoint FClassicDarkover::PlaceOfHead(std::size_t Which) const
	{
		constexpr std::array<FPoint, HowManyHeads> AsHeStands{{{384.0f, -560.0f}, {323.0f, -466.0f}, {134.0f, -428.0f}}};
		if (Form == Stands) { return AsHeStands[Which]; }
		if (Form == Moves)
		{
			const FSprite& Sprite = Picture.Sprite;
			for (std::size_t Index = 0, Marks = 0; Index < Sprite.BoxesUsed && Index < Sprite.Boxes.size(); ++Index)
			{
				const FSpriteBoxResult& Box = Sprite.Boxes[Index];
				if (Box.Box.Kind != MarkedPointBox || Sprite.Tracks.size() <= Box.Track || Marks++ != Which) { continue; }
				const FPoint At = TransformPoint(Sprite.Tracks[Box.Track].World, Box.Corners[0].X, Box.Corners[0].Y);
				return {(At[0] - Place[0]) * SideThen, At[1] - Place[1]};
			}
		}
		return Place;
	}

	void FClassicDarkover::Prepare(bool bHeld)
	{
		SeesWhereSheIs();
		if (!std::exchange(bShownThisStep, true)) { ShowsHimself(); }
		GlowsInClash();
		FClassicFoe::Prepare(bHeld);
	}

	void FClassicDarkover::SeesWhereSheIs()
	{
		const FClassicCharacter* const She = Her();
		const FClassicCharacter* const By = She != nullptr ? She->Bearer : nullptr;
		if (She != nullptr) { bSheStands = !She->IsOffGround(); }
		if (!bSheStands) { return; }
		const bool bOnHim = By != nullptr && (By == this || std::ranges::any_of(Slots, [By](const FSlot& Each) { return Each.Head == By; }));
		if (bOnHim && !bSheIsOnHim) { ShakesDue = Clock + ShakesAfter; }
		bSheIsOnHim = bOnHim;
		bSheIsBorne = bOnHim || (By != nullptr && std::ranges::any_of(Rocks, [By](const FPart* Each) { return Each == By; }));
	}

	void FClassicDarkover::ShowsHimself()
	{
		constexpr int32 OfRoar = 2;
		constexpr uint8 TurnsEvery = 3;
		Picture.Sprite.ShowTrack(OfRoar, bRoared);
		if (TurnsIn != 0 || Glows != 0) { --TurnsIn; }
		for (std::size_t Which = 0; Which < Slots.size(); ++Which)
		{
			ShowsColours(Which);
			FPart* const Head = Slots[Which].Head;
			if (Head == nullptr) { continue; }
			Head->PutBeside(*this, PlaceOfHead(Which));
			TurnHead(Which);
			Head->Tilt = Form == Stands ? (Slots[Which].Angle + HeldAt[Which]) * SideThen : 0.0f;
			if (bMetNow) { Head->IsMetToo(); }
		}
		if (TurnsIn == 0) { TurnsIn = TurnsEvery; }
		++Clock;
		++ClockOfBites;
		++ClockOfBreath;
		if (bSheIsBorne && !bNoFloors) { return; }
		Stance.bLaysNoFloors = true;
		for (const FSlot& Each : Slots) { if (Each.Head != nullptr) { Each.Head->LaysNoFloors(); } }
	}

	void FClassicDarkover::ShowsColours(std::size_t Which)
	{
		constexpr int32 Elements = 3, OfBreath = 2, OfHead = 7, HisFirst = 9, HisNecks = 3;
		/** Until which key nothing of a breath is seen that is drawn a second time, by the element. */
		constexpr std::array<std::array<int32, 3>, HowManyHeads> SeenAfter{{{9, 6, 5}, {7, 6, 5}, {9, 6, 5}}};
		const FSlot& Slot = Slots[Which];
		const bool bIsThere = Slot.Head != nullptr;
		const int32 Element = bIsThere ? ElementOf(Slot) : Elements;
		if (Form == Stands && bIsThere)
		{
			FSprite& Its = Slot.Head->Picture.Sprite;
			Slot.Head->bHidden = false;
			const bool bNotYet = Slot.bGlowsFirst && !Slot.bHasThing
				&& Slot.Head->TrackKey(static_cast<std::size_t>(OfBreath + Element)) <= SeenAfter[Which][static_cast<std::size_t>(Element)];
			for (int32 Each = 0; Each < Elements; ++Each)
			{
				Its.ShowTrack(OfBreath + Each, !bNotYet && Element == Each);
				Its.ShowTrack(OfHead + Each, Element == Each);
			}
		}
		for (int32 Each = 0; Form == Moves && Each < Elements; ++Each)
		{
			Picture.Sprite.ShowTrack(HisFirst + static_cast<int32>(Which) * Elements + Each, Element == Each);
		}
		if (Form != Stands && !bIsThere) { Picture.Sprite.ShowTrack(HisNecks + static_cast<int32>(Which), false); }
	}

	void FClassicDarkover::TurnHead(std::size_t Which)
	{
		constexpr float NearEnough = 0.0017453292f, OfWhatIsLeft = 0.1f, OverHer = -100.0f;
		FSlot& Slot = Slots[Which];
		if (Form != Stands || TurnsIn != 0 || Slot.bTurnsNot || Her() == nullptr) { return; }
		const auto Lies = [&](float Angle) { return SideThen * (HeldAt[Which] + Angle - Quarter) + Quarter; };
		const float Is = Lies(Slot.Angle);
		float Goes = 0.0f;
		if (Slot.bToOffset) { Goes = Lies(Slot.Offset) - Is; }
		else
		{
			const FPoint& From = Slot.Head->Place;
			Goes = TurnBetween({Cosf(Is), Sinf(Is)}, {Her()->Place[0] - From[0], Her()->Place[1] + OverHer - From[1]});
		}
		Goes *= SideThen;
		if (std::fabs(Goes) <= NearEnough) { return; }
		float By = std::min(TurnsBy, std::fabs(Goes) * OfWhatIsLeft);
		if (const float Twice = std::fabs(Slot.Angle) + std::fabs(Slot.Angle); 0.0f < Goes * Slot.Angle && TurnsFar < Twice)
		{
			const float Less = TurnsFar / Twice - 0.5f;
			By *= Less + Less;
		}
		Slot.Angle = std::clamp(0.0f < Goes ? By + Slot.Angle : Slot.Angle - By, -TurnsFar, TurnsFar);
	}

	void FClassicDarkover::GlowsInClash()
	{
		constexpr int32 Shows = 7, GlowsAt = 0xC, Brightest = 30;
		constexpr float Before = 400.0f, GlowsFor = 900.0f, Draws = -0.5f, Half = 128.0f;
		const bool bBrighter = Animation() == Clashing && TrackKey(1) == GlowsAt;
		if (bBrighter)
		{
			if (!std::exchange(bGlows, true))
			{
				Glow.Use(World.FindArt(ArtOfGlow));
				Glow.Set(Shows);
				GlowAt = {Side * Before + Place[0], Place[1]};
				bGlowMirrored = Side < 0.0f;
			}
			if (Glows < Brightest) { ++Glows; }
		}
		else if (!bGlows) { return; }
		else if (Glows != 0) { --Glows; }
		bGlows = Glows != 0;
		if (!bGlows) { return; }
		Glow.Sprite.Colours[0] = {255, 255, 255, static_cast<uint8>(TruncateToInt32(static_cast<float>(Glows) * Half / static_cast<float>(Brightest)))};
		Glow.Sprite.ColourTargets[0] = Glow.Sprite.Colours[0];
		FClassicCharacter* const She = Her();
		if (!bBrighter || She == nullptr || !She->IsOffGround()) { return; }
		const float X = World.bGoesRound ? GoRound(GlowAt[0], She->Place[0], World.Width) : GlowAt[0];
		const float Far = std::fabs(She->Place[0] - X);
		if (GlowsFor <= Far) { return; }
		She->Speed[1] += (Far / -GlowsFor + 1.0f) * Draws;
		bSheIsBorne = true;
	}

	void FClassicDarkover::ShowOver(bool bHeld)
	{
		constexpr uint8 OverAll = 7;
		for (const FSlot& Each : Slots) { if (Each.Thing != nullptr && Each.Thing->Is == FPart::Stream) { Each.Thing->bDrawnByHim = !IsOutOfSight(); } }
		if (!bGlows) { return; }
		ShowAlone(Glow, GlowAt, bGlowMirrored, bHeld);
		Glow.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + OverAll);
	}

	void FClassicDarkover::ShowsHead(const FPart& Head)
	{
		if (IsOutOfSight()) { return; }
		FClassicPicture& Neck = Necks[SlotOf(Head)];
		Neck = Head.Picture;
		Neck.bShown = true;
	}

	std::unique_ptr<FClassicFoe> MakeClassicDarkover(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicDarkover>(World, Flags, Variant);
	}
}

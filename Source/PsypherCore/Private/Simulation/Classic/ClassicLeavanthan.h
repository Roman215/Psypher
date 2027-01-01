#pragma once

#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace Psypher::Simulation
{
	class FClassicLeavanthan;

	/** Something that draws the camera to it as long as it is told to, and then lets go of it again little by little. */
	struct FLeavanthanPull
	{
		std::array<float, 2> To{};
		float Zoom = 1.0f;
		bool bAcross = false, bDown = false, bZooms = false;

		FLeavanthanPull() = default;
		FLeavanthanPull(bool bInAcross, bool bInDown, bool bInZooms) : bAcross(bInAcross), bDown(bInDown), bZooms(bInZooms) {}

		void Tell(const std::array<float, 2>& At, float InZoom, int32 InSteps)
		{
			To = At;
			Zoom = InZoom;
			Steps = InSteps;
			bTold = true;
		}
		/** What is seen drawn to it, as far as it has come by now; and one step more, or less. */
		void Draw(const FClassicWorld& World, std::array<float, 2>& At, float& ZoomNow);
		void GoOn();

	private:
		bool bTold = false;
		int32 Gone = 0, Steps = 0;
	};

	/**
	 * What Leavanthan is made of beside his head: the coils of his body about the tower and on the ground, which are all there is to stand on; his
	 * tail and his back, that strike on their own; and the lightning and the bullets of his attacks, with the sign that comes before them. What
	 * strikes is hidden until an attack tells it to.
	 */
	class FClassicLeavanthanPart final : public FClassicFoe
	{
	public:
		enum EIs : uint8 { FirstCoil = 1, LastCoil = 5, FirstBelow = 6, LastBelow = 10, Tail = 0xC, Back, Sign, Bolt, Spark, Bullet };
		/** The beats of what strikes: waiting to be told, just told, and the rest; what came to its place, or met somebody, or goes. */
		enum EBeat : uint8 { Waits, IsTold, Strikes, GoesOut, Swells, Bursts, IsDone };
		static constexpr uint8 Nobody = 0xD;

		FClassicLeavanthanPart(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicLeavanthan& InOf, uint8 InIs);

		bool IsWaiting() const { return Beat() == Waits; }
		bool IsBusyFor(uint8 Attack) const { return ToldBy == Attack && !IsWaiting(); }
		/** An attack has it strike, from its next turn on. */
		void Tell(uint8 Attack)
		{
			EnterBeat(IsTold);
			ToldBy = Attack;
		}
		/** It is to go. */
		void TellToGo()
		{
			EnterBeat(IsDone);
			ToldBy = Nobody;
		}
		void PutAt(const FPoint& At) { Place = {World.Around(At[0]), At[1]}; }
		/** At the middle of what is seen; the game takes how high that is for how far across it is too, unless that is mended. */
		void PutInView(bool bRightly);
		using FClassicActor::Beat;
		using FClassicActor::BeatSteps;
		using FClassicActor::EnterBeat;
		using FClassicFoe::Play;

		uint8 Is;
		/** The attack it strikes for (`Nobody`: none). */
		uint8 ToldBy = Nobody;
		/** Of a bullet, which of the view's places it goes to. */
		int32 Spot = 0;

	private:
		enum EShows : int16
		{
			Winding = 0x11, Lifting = 0x13, LyingAcross, LyingAlong, Ending, Swinging, Signing, Flashing, Sparking, SparkDying, Flying, Dispersing, Bursting,
		};

		void Reflect() override;
		bool Carry(uint8) override;
		void Choose() override {}
		void Prepare(bool bHeld) override;
		void Struck(FClassicCharacter*) override;
		void HasMet(FClassicCharacter& Whom) override;

		/** Nothing tells it to strike: it is hidden. */
		bool IsAtRest();
		/** As it was before it was told. */
		void ComesToRest();
		void Wind();
		void BeTail();
		void BeBack();
		void BeSign();
		void BeBolt();
		void BeSpark();
		void BeBullet();

		FClassicLeavanthan& Of;
	};

	/** What of him can be struck beside his head: the egg on it, and once he is out the crown, whose end is his fall. */
	class FClassicLeavanthanBox final : public FClassicFoe
	{
	public:
		FClassicLeavanthanBox(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicLeavanthan& InOf, bool bInCrown);

		using FClassicFoe::SharesBlowWith;

		/** It is there no more. */
		void Ends() { LeaveAtOnce(0, 0); }

	private:
		static constexpr int32 MendsEvery = 300;

		void Do() override;
		bool Carry(uint8) override { return false; }
		void Struck(FClassicCharacter* By) override;

		FClassicLeavanthan& Of;
		bool bCrown;
		/** The steps until the crown is given some of its life back. */
		int32 MendsIn;
	};

	/**
	 * Leavanthan, the snake of the world's end: he lies about a tower that is climbed on his coils, strikes at whoever does with his attacks, and
	 * comes out to bite and to breathe fire. He leads the camera, which looks for the coils she is near to.
	 */
	class FClassicLeavanthan final : public FClassicFoe, public IClassicGuide
	{
	public:
		using FPart = FClassicLeavanthanPart;
		using FBox = FClassicLeavanthanBox;
		enum EAttack : uint8 { RainsBolts, StrikesHerWay, StrikesARow, RaisesSparks, SpitsBullets, DropsBullets, HoldsBack, SwingsTail, Shakes, ShakesAll,
			SlowsGame, BlindsHer, HowManyAttacks };
		enum EBlow : std::size_t { Catching, Squeezing, LettingGo, OfBreath, OfHotBreath, OfBack, OfTail, OfBolt, OfSpark, OfBurst, OfBullet, OfRoar };
		/** What of him is seen, and is there to stand on. */
		enum EThere : uint8 { IsThere, IsHidden, HasNoFloors };
		static constexpr std::size_t HowManyParts = FPart::LastBelow + 1;

		FClassicLeavanthan(FClassicWorld& InWorld, const FClassicFlags& InFlags);
		~FClassicLeavanthan() override;

		std::span<FClassicPicture* const> Over() override { return Pictures; }

		void LeadsCamera(FPoint& At, float& Zoom) override;
		void AfterTurns(bool bHeld) override;

		EThere IsPartThere(uint8 Part) const { return There[Part]; }
		/** Where a part of him is to be, by its number: he, the coils. */
		static void PutInPlace(FClassicActor& Whom, uint8 Part);
		/** How near what is seen was in the last step. */
		float ZoomSeen() const { return SeenZoom; }
		/** What of an attack's has met her; and whether that attack is there. */
		void HasMetHerBy(uint8 Attack);
		void Begin(EAttack Which, int32 With = 0);
		/** The corner that a mark of his picture has first (it has not so many: none). */
		std::optional<FPoint> Mark(std::size_t Which) const { return PointOfBox(MarkedPointBox, Which); }
		/** One of his boxes has been struck, for the last time or not. */
		void IsStruckAt(FBox& Box, bool bCrown);

	private:
		enum EState : uint8 { LiesInWait, ComesOut, IsThrownBack, Falls, BitesFromBelow, BitesFromAbove, Breathes };
		/** What he shows, whole or come out; and what he shows only then. */
		enum EShows : int32 { Idles = 0x38, IsStruck, Dies, BitesUp = 0xC, BitesDown, BreathesOut, EndsBreath, };
		/** How far he has let her go whom he had caught. */
		enum ECatch : uint8 { Never, HasCaught, HoldsHer, HasLetGo };
		/** The ways he goes, each from where the one before had brought him; and how one stands. */
		enum EPath : uint8 { StaysThere = 1, GoesOut, DrawsBack, BreathesAlong, BreathesAway, Lunges, BitesOn, Retires, Squeezes };
		enum EGoes : uint8 { NotYet, HasBegun, OnItsWay, IsThrough, Still };

		/** One of his attacks, taken step by step. */
		struct FAttack
		{
			uint8 Is = RainsBolts;
			int32 With = 0;
			uint8 Step = 0;
			bool bEnters = true, bOver = false;
			/** The steps it has been in this one. */
			int32 Gone = 0;
			/** How many more it lets go, and how many of them have met her. */
			int32 Left = 0, Met = 0;

			void Enter(uint8 Number)
			{
				Step = Number;
				bEnters = true;
				Gone = 0;
			}
			bool Enters() { return std::exchange(bEnters, false); }
		};
		using FBends = std::array<FClassicBend, 4>;

		void Do() override;
		void Reflect() override;
		bool Carry(uint8 Number) override;
		void Choose() override
		{
			bWhole = true;
			SetState(LiesInWait);
		}
		int32 Shown(int32 Index) const override;
		int32 PictureSteps() override;
		void Prepare(bool bHeld) override;
		void AnimationSet() override;
		void ShowOver(bool bHeld) override;
		void AfterShown() override;
		void Struck(FClassicCharacter* By) override;
		int32 Bears(const FClassicSkill& With, int32 Comes) const override;
		void HasMet(FClassicCharacter&) override;

		void MakeParts();
		/** What his pictures show of his armour, his egg and his wounds. */
		void ShowsTracks();
		void SeesWhereSheIs(const FClassicCharacter& She);
		void SeesWhatIsThere();
		void SeesMarks();
		void ShadesView();
		/** Each of his attacks rests before it comes again; and the next. */
		void RestsAnew();
		void NextAttack();
		void HoldsHerAtEdge(FClassicCharacter& She);
		void ClearsWhatIsBesideView() const;
		void SlidesHer(FClassicCharacter& She) const;

		bool LieInWait();
		bool ComeOut();
		bool Bite(bool bFromAbove);
		bool Breathe();
		bool BeThrownBack(bool bHard);
		/** She is held in his mouth in this step; struck there; and let go of. */
		void KeepsHer();
		void StrikesHer(EBlow Which);
		void LetsHerGo();
		/** She is thrown from before him, and his coils are shaken. */
		void Roars();
		void LosesEgg();
		void LosesCrown();
		void ShowsStruck(bool bHard);
		/** A puff at a mark of his; and one over all that is seen. */
		void LetsPuff(int32 Shows, std::size_t AtMark, float LeansBy);
		void LetsPuffOnView(int32 Shows);
		void TellsBackToGo();

		/** How badly he is hurt: 4 hardly, 0 the worst; and with how much life he comes to the next. */
		int32 LimitOf(int32 Hurt) const;
		int32 HurtAt(int32 LifeOfHis) const;

		void Goes(EPath Which);
		/** Where he is by what is seen, one step on. */
		FPoint NextWay();
		void MovesFrom(const FPoint& From);
		void SwaysAnew();
		void SwaysTo(const FPoint& From, bool bUp);

		/** What draws the camera: the side of the coil she is on, that coil, and the next one. */
		void PullsToSide(const FPoint& Hers);
		void PullsToPart(const FPoint& Hers);
		void PullsToNext(const FPoint& Hers);

		bool HasAttack(uint8 Which) const;
		FAttack* FindAttack(uint8 Which);
		void Run(FAttack& It);
		void RainBolts(FAttack& It);
		void StrikeHerWay(FAttack& It);
		void StrikeARow(FAttack& It);
		void RaiseSparks(FAttack& It);
		void SpitBullets(FAttack& It);
		void DropBullets(FAttack& It);
		void HoldBack(FAttack& It);
		void SwingTail(FAttack& It);
		void Shake(FAttack& It);
		void SlowGame(FAttack& It);
		void BlindHer(FAttack& It);
		/** The sign is given first: true in the step its time has come. */
		bool HasSigned(FAttack& It);
		/** Nothing strikes for it any more, nor is its sign to be seen. */
		template <std::size_t N>
		bool IsSpent(const FAttack& It, const std::array<FPart*, N>& Those) const;
		template <std::size_t N>
		static std::size_t FirstWaiting(const std::array<FPart*, N>& Those);
		void BulletsFly(uint8 For, const FPoint& First, const FPoint& Apart, int32 InARow);
		/** So many of the places whose bits are on, in an order drawn anew. */
		std::vector<int32> ShuffledSpots(uint32 Bits);
		/** One of the four ways askew. */
		float AnyQuarter();
		float EitherSide() { return (Draw() & 1) != 0 ? 1.0f : -1.0f; }

		bool bIsMade = false;
		/** He lies about the tower with his head in the pictures of others; his egg is there; so is what armours his head. */
		bool bWhole = true, bEgg = true, bArmoured = true;
		int32 Wounds = 0;

		std::array<FClassicActor*, HowManyParts> Parts{};
		FClassicActor* Mist = nullptr;
		std::array<FPart*, 3> Bolts{};
		std::array<FPart*, 6> Sparks{};
		std::array<FPart*, 10> Bullets{};
		FPart* BackPart = nullptr;
		FPart* TailPart = nullptr;
		FPart* SignPart = nullptr;
		FBox* Egg = nullptr;
		FBox* Crown = nullptr;
		std::array<EThere, HowManyParts> There{};

		/** The part she stands on, and those before it (none: below 0); her row, by how high she is, and the last she stood in; her column. */
		int32 On = -1, OnBefore = -1, OnLongBefore = -1;
		int32 Row = 0, RowStoodIn = 5, Column = 0;
		/** Where what is seen was in the last step, as he goes by that; and how near. */
		FPoint Seen{};
		float SeenZoom = 1.0f;

		/** By how many steps his attacks are apart: the steps counted, when each may come, and the one that is tried next. */
		int32 Clock = 0;
		std::array<int32, 8> Due{};
		std::size_t Tries = 0;
		std::vector<FAttack> Attacks;
		/** His coils are shaken, those above her or all of them, and nothing stands on them. */
		bool bShakes = false, bShakesAll = false;

		/** How he lags behind what is seen, goes his way there, and sways. */
		struct
		{
			int32 Every = 0, Calls = 0;
			FPoint Middle{}, Off{};
			float Far = 0.0f, From = 0.0f, By = 0.0f;
		} Lag;
		struct
		{
			uint8 Goes = NotYet;
			FPoint At{};
			int32 Calls = 0, Gone = 0;
			std::array<FClassicBend, 3> Bends{};
		} Path;
		struct
		{
			FPoint At{};
			int32 Calls = 0, Gone = 0;
			std::array<FClassicBend, 2> Bends{};
		} Sway;

		uint8 Catch = Never;
		/** The steps since he began to squeeze her (below 0: he has not); how long he waits, come out; and how long she has been where he comes out. */
		int32 Squeezed = -1, ActsIn = 0, SeesHerFor = 0;
		/** His breath has met her with its hottest; how often it has met, and the steps since. */
		bool bScorched = false;
		int32 BreathMet = 0, BreathGone = 0;
		/** How long she pushes against the end of a coil. */
		int32 Pushes = 0;
		FClassicSkill Roar = ClassicFoeData::LeavanthanBlows[OfRoar];

		/** Of the coil whose marks spark: which, its marks, and the mark each spark is at. */
		int32 SparkCoil = -1;
		std::array<FPoint, 8> Marks{};
		std::size_t MarksThere = 0;
		std::array<int32, 6> SparkAt{};
		FPoint RowFrom{};
		float RowWay = 1.0f;
		std::array<FBends, 10> BulletWays{};
		FBends BackWay{};
		int32 BackRow = -1;
		std::vector<int32> Spots;

		FLeavanthanPull AtEdge{true, true, false}, ToHead{true, true, true};
		std::array<FLeavanthanPull, HowManyParts> ToParts{}, ToNext{};

		FClassicPicture Head;
		bool bHeadShown = true;
		std::array<FClassicPicture*, 1> Pictures{&Head};
	};
}

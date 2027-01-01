#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** Galon's actions above the common ones, by the game's own numbers. */
	namespace GalonAction
	{
		constexpr uint16 CallDead = 100, WalkBack = 101, OpenChest = 102, Breathe = 103, Tongue = 104, Necks = 105;
		constexpr uint16 CallWraith = 106, WalkOn = 107;
	}

	/** The shots Galon looses, by the game's own numbers: its breath (two layers of it), its wraith and the two sacrificed
	 * to it, its largest drill's glow, and its lost heads' breath out of its chest. */
	namespace GalonShot
	{
		constexpr int32 Breath = 0xC7, BreathBehind = 0xC8, Wraith = 0xC9, SacrificeFirst = 0xCA, SacrificeSecond = 0xCB;
		constexpr int32 DrillGlow = 0xCC, LostBreath = 0xCD;
	}

	class FGalon;
	class FGalonHead;

	/** One of the bodies Galon is made of: all of one type, drawn out of one file. */
	class FGalonPart : public FRefinedEnemy
	{
	public:
		static constexpr int32 Type = 39;
		/** Its variants: the beast's body, its heads, its necks' ends underground (a chain, two screws, a drill by its
		 * size), and the walls it raises. */
		static constexpr int32 BodyVariant = 0, HeadVariant = 1, ChainVariant = 2, FirstScrewVariant = 3;
		static constexpr int32 SecondScrewVariant = 4, SmallDrillVariant = 5, LargeDrillVariant = 7, WallVariant = 8;
		/** The variant its type's bodies are kept under that its wraith is drawn out of: none of its own. */
		static constexpr int32 WraithSprites = 9;
		static constexpr int32 HeadCount = 3;
		/** The game's file of its animations. */
		static constexpr std::string_view BodyFile = "character/REHD_Galon.mbs";

		FGalonPart(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		bool CastsNoShadow() const override { return true; }
		void LogicPass() override;
		uint32 PlatformsLeftOut() const override;
		void Forget(const FRefinedObject& Gone) override;

	protected:
		/** How its heads are drawn in a pose: as it stands, as it is struck, as it draws them in. */
		enum class ENecks : uint8 { Unchanged, Standing, Struck, DrawnIn };

		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override { return false; }
		void ClassFrameFlags() override;
		void ClassAction(uint16 /*Action*/) override {}
		void DressShot(int32 Kind, FShotLook& Look) override;

		static ENecks NecksIn(int32 Animation);
		/** The tracks of its sprite that draw one of the beast's heads shown: the head, or what is left where it was. */
		void ShowNeck(ENecks Necks, const FGalonHead& Head);
		/** It moves as its pose carries it (up and down as well only as it floats), or stands still. */
		void MoveByPose(bool bStill);
		/** It is done: out of sight of every rule, it takes its final blow. */
		void Depart();

		/** The beast it is a part of (the body: itself), while that is about. */
		FGalon* Beast = nullptr;
		/** The stump of a head lost shows on it. */
		bool bShowsStump = false;
		bool bDeparted = false;

		friend class FGalon;
	};

	/**
	 * A head of Galon's (variant 1): a body of its own that stands in its beast's place and pose, with hit points and a
	 * gauge of its own, so that it is struck on its own. Out of hit points it is lost, until the beast's chest has opened.
	 */
	class FGalonHead final : public FGalonPart
	{
	public:
		using FGalonPart::FGalonPart;

		int32 Number() const { return Which; }
		bool IsLost() const { return bLost; }
		/** It is alive and the beast's. */
		bool IsLeft() const { return HitPoints != 0 && !bLost; }

	protected:
		void AnimationSet() override;
		void ClassSetUp() override;
		void ClassFrameFlags() override;
		void AfterStep() override;
		void AfterHit(FHitRecord& Hit) override;
		bool IdleStep(uint32 /*Level*/) override { return false; }
		bool ChooseHeldBack() override { return false; }
		void FlinchAction() override;
		void DownAction() override;
		void FlashBegun(bool bBlinking) override;

	private:
		friend class FGalon;
		friend class FGalonLimb;

		/** It stands up again, a while before it may be struck down. */
		void StandUp();
		/** Its hit points out for the first time. */
		void BeLost();

		int32 Which = -1;
		bool bLost = false;
	};

	/** What Galon's necks end in underground: struck, they hurt the head they belong to. They last as long as the beast's
	 * necks are down. */
	class FGalonLimb : public FGalonPart
	{
	public:
		FGalonLimb(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

	protected:
		void ClassFrameFlags() override;
		void AfterHit(FHitRecord& Hit) override;
		void FlashBegun(bool bBlinking) override;

		/** The head whose neck it is (none: -1). */
		int32 HeadNumber = -1;

		friend class FGalon;
	};

	/**
	 * A chain, or a screw (variants 2 to 4): it rises from the ground and turns, and another rises further on, a row of
	 * them. Held still when its beast says so, it sinks back once told, the last of the row first.
	 */
	class FGalonChain final : public FGalonLimb
	{
	public:
		using FGalonLimb::FGalonLimb;
		void Forget(const FRefinedObject& Gone) override;

		/** What its beast tells a row: to go on turning, to hold still, to be ready to sink, to sink. */
		enum class ETold : uint8 { Turn, Hold, Ready, Sink };
		/** A row's making: how many follow, the frames between them, how far apart they are, the frames one takes to sink,
		 * and their attack. */
		struct FRow
		{
			int32 Follow = 3;
			uint32 Wait = 30;
			float Apart = 500.0f;
			uint32 Sink = 20;
			int32 Attack = -1;
		};

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassSetUp() override;
		void AfterStep() override;
		void ClassAction(uint16 Action) override;
		void FlashBegun(bool bBlinking) override;

	private:
		friend class FGalon;

		/** The next of its row is at its turns, at a step of them. */
		bool NextAt(uint16 Step) const;
		void RaiseNext();

		FRow Row;
		ETold Told = ETold::Turn;
		bool bDone = false;
		FGalonChain* Next = nullptr;
	};

	/** The drill (variants 5 to 7, the larger the fewer heads are left): it shows where it will rise, strikes up out of the
	 * ground, and goes. */
	class FGalonDrill final : public FGalonLimb
	{
	public:
		using FGalonLimb::FGalonLimb;
		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassSetUp() override;
		void ClassAction(uint16 Action) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void TaskEnding() override;

	private:
		int32 Size() const { return Variant - SmallDrillVariant; }
		FRefinedShot* Glow = nullptr;
	};

	/**
	 * A wall (variant 8) the beast's steps raise, or a puff of dust where none rises: it stands until the beast has gone by
	 * and its target is near it, then falls and burns there.
	 */
	class FGalonWall final : public FGalonPart
	{
	public:
		using FGalonPart::FGalonPart;

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassFrameFlags() override;
		void AfterStep() override { ++Age; }
		bool IdleStep(uint32 Level) override;

	private:
		friend class FGalon;

		enum class EKind : uint8 { Dust, Standing, Fallen };
		/** It is to stand: whether it waits for nothing, and the frames it shows that it will fall. */
		void Stand(bool bAtOnce, uint32 Showing)
		{
			Kind = EKind::Standing;
			bFallsAtOnce = bAtOnce;
			Shows = Showing;
		}
		bool StandStep(uint32 Level);
		void BurnStep(uint32 Level);
		void DustStep(uint32 Level);
		/** How far across the beast is from it. */
		float FromBeast() const;

		EKind Kind = EKind::Dust;
		int32 Age = 0, Burnt = 0;
		/** It falls without waiting for its target; the frames it shows that it will. */
		bool bFallsAtOnce = false;
		uint32 Shows = 90;
	};

	/**
	 * Galon (type 39, the foe of Armageddon's second battle), the Lord of the Netherworld: a beast with three heads, each
	 * struck on its own. A head lost, its dead are called to its side; with fewer heads it chooses quicker, opens its chest
	 * to grow them back, and its necks come out of the ground with fewer chains and a larger drill. Its own body is ground
	 * she may stand on, its chest where it is struck itself.
	 */
	class FGalon final : public FGalonPart
	{
	public:
		PSYPHERCORE_API FGalon(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = BodyVariant);

		/** One of its heads, while it is about. */
		const FGalonHead* Head(int32 Number) const
		{
			return 0 <= Number && Number < HeadCount ? Heads[static_cast<std::size_t>(Number)] : nullptr;
		}
		/** How many heads it has left. */
		PSYPHERCORE_API int32 HeadsLeft() const;
		PSYPHERCORE_API void ThirdPass() override;
		void Forget(const FRefinedObject& Gone) override;

	protected:
		void AnimationSet() override;
		bool ReadiedStep(uint32 Level) override;
		bool WalkStep(uint32 Level) override;
		bool TurnStep(uint32 Level) override;
		bool DeathSequence(uint32 Level) override;
		std::array<float, 4> Ranges() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		bool MayChooseAfter(uint16 Action) const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		void ClassSetUp() override;
		void ClassFrameFlags() override;
		void AfterStep() override;
		void ClassThirdPass() override;
		void FlinchAction() override;
		void AfterHit(FHitRecord& /*Hit*/) override {}
		bool CanGuard() const override { return false; }
		void GaugeBroken() override;
		void FlashBegun(bool bBlinking) override;

	private:
		friend class FGalonPart;
		friend class FGalonHead;
		friend class FGalonLimb;
		friend class FGalonChain;

		/** What it treads on as it walks, and how its tread shakes the view. */
		static constexpr int32 TreadAttack = 0x1F6;
		static constexpr float TreadShake = 7.0f, TreadFade = 0.82f;

		/** A value by how many heads are left: the first of three for one, then two, then three. */
		std::size_t ByHeads(std::size_t First, int32 OfNone) const;
		/** Its pose's foot falls (its sprite's event, taken): the view shakes. */
		void ShakeAsItSteps(float Size, float Decay);
		void ShakeView(float Size, float Decay);
		/** As it steps a wall rises where its pose marks it, or only dust. */
		void RaiseWall();
		FGalonWall* MakeWall(std::array<float, 2> Place);
		/** The dead come up from beyond the view's sides: ghouls of three kinds, or haunts, no more than a most about (its
		 * own without one). */
		void CallGhouls(int32 Count, int32 Most = -1);
		void CallHaunts(int32 Count, int32 Most = -1);
		/** One of a type brought in from beyond a side of the view. */
		void CallIn(int32 CalledType, float Side);
		/** Its wraith comes before its target, unless one is out. */
		void SummonWraith();
		/** Its action of the choices of a table that its state and its target's place make, or none (-1). */
		int32 Choose(const FTargetMeasure& Measure);
		/** Its tongue's pose and wait set for a place its target is in; false with it in none. */
		bool AimTongue();
		/** Its heads, the one with the fewest hit points first. */
		std::array<FGalonHead*, HeadCount> WeakestFirst() const;
		void SteadyHeads();
		/** All its parts are to be felled with it. */
		void FellParts();

		void CallDeadStep(uint32 Level);
		bool WalkAsideStep(uint32 Level);
		void ChestStep(uint32 Level);
		void HealLostHeads(int32 FramesLeft);
		void BreatheStep(uint32 Level);
		void TongueStep(uint32 Level);
		void NecksStep(uint32 Level);
		/** Its necks underground, a step of their turns; true once all of them have sunk. */
		bool NecksUnderground(uint32 Level);
		/** The first of a row of chains or screws, a head's, made of parameters (how many follow first, then the rest). */
		void RaiseRow(int32 RowVariant, std::size_t First, int32 Attack, const FGalonHead& Of);
		void RaiseDrill();
		void TellRows(FGalonChain::ETold Told);
		void CallWraithStep(uint32 Level);

		std::array<FGalonHead*, HeadCount> Heads{};
		/** Its necks' ends underground: the chain, the two screws; the drill. */
		std::array<FGalonChain*, 3> Rows{};
		FGalonDrill* Drill = nullptr;
		FRefinedShot* WraithOut = nullptr;
		/** A head was struck since it last chose: its walk is not cut short. */
		bool bHeadStruck = false;
		/** The frames before its chest may open again (-1: not until a head is lost). */
		int32 ChestShut = -1;
		/** Its long walk's frames, and whether it goes back. */
		uint32 WalkFrames = 0;
		bool bWalksBack = false;
		/** Its gauge broke as its chest stood open: it closes. */
		bool bChestBroken = false;
		/** Its tongue's pose and the frames it waits before it strikes. */
		int32 TonguePose = 0;
		uint32 TongueFrames = 0;
		/** The drills it has yet to raise after the next. */
		int32 DrillsLeft = 0;
	};
}

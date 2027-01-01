#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	class FOoze;

	/** The King Ooze's actions above the common ones, by the game's own numbers. */
	namespace KingOozeAction
	{
		/** A leap onto its target; a run of bounds toward it; a lunge low, a lunge high; a rolling rush that bites. */
		constexpr uint16 Leap = 100, Bounds = 101, Lunge = 102, HighLunge = 103, Bite = 104;
		/** A blow at its feet; a slam that sends a wave out; a flurry of punches; a long rush that swallows; a grab. */
		constexpr uint16 Stamp = 105, Slam = 106, Punches = 107, Swallow = 108, Grab = 109;
		/** Its oozes drawn into it; its rushes one after another; its oozes sent at its target. */
		constexpr uint16 Absorb = 110, Rushes = 111, Send = 112;
		/** Struck, the smallest bounces about the view. */
		constexpr uint16 Rebound = 113;
	}

	/** The shot a King Ooze looses: its slam's wave, one kind for each of its sizes. */
	namespace KingOozeShot
	{
		constexpr int32 Wave = 0xF9, Last = 0xFB;
	}

	/**
	 * The King Ooze (type 46), a middle boss of three sizes: the larger, the slower and heavier. It leaps, bounds,
	 * rolls into bites, punches, slams waves out along the ground, swallows and grabs what it catches, draws the oozes
	 * about into itself to heal and sends them rushing. Struck, it splashes small oozes out; with a bar of its gauge
	 * broken it divides in two of the next size down, the other keeping the gauge's reserve; the smallest, struck as it
	 * leaps, bounces about the view.
	 */
	class FKingOoze final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FKingOoze(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "Character/REHD_Kingooze.mbs";
		static constexpr int32 Type = 46;
		/** The oozes it splashes out: their variant. */
		static constexpr int32 SplashedOoze = 1;

		/** An ooze it called has come into it: it takes the ooze in and heals a share of its hit points. */
		void TakeIn();

		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;
		float MoveWidth() const override;
		void GaugeBroken() override;
		void AfterHit(FHitRecord& Hit) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 FrontMark() const override { return 6; }
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassAction(uint16 Action) override;
		void ClassAfterSequence() override;
		void ClassSetUp() override;
		bool HoldStep(uint32 Level) override;
		void FlinchBegun() override;
		void DownBegun() override;
		void StartReaction(int32 Reaction) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;

	private:
		static constexpr int32 Largest = 0, Smallest = 2;

		/** Its choice by the measure: an action (8 a walk). */
		int32 Choose(const FTargetMeasure& Of);
		/** The oozes of its own splashing about that nothing calls yet and that do not already come into it (or rush). */
		std::vector<FOoze*> OozesNotIn(uint16 Action) const;
		/** Small oozes splashed out behind where it stands: a number drawn between two, while fewer than its most are
		 * about. */
		void SplashOozes(int32 Least, int32 Most);
		/** An attack of its size's: its first, of the three sizes' in a row. */
		int32 BySize(int32 Attack) const { return Attack + Size; }
		/** What its rebound does with a hit. */
		void StartRebound(const FHitRecord& Hit);
		/** An effect of its own at its hand, its pose's kind-3 box just posed. */
		void RaiseAtHand(int32 Animation);

		// Its actions' steps.
		void LeapSteps();
		void BoundsSteps();
		void LungeSteps(int32 WindUp);
		/** Its rolling rush at a level, at its size's attack, then its bite; true once bitten. It rolls on for the
		 * frames given, or (a bite) after the least of them until its target stands in its near zone or none. */
		bool RollSteps(uint32 Level, int32 Attack, bool bSwallow);
		void StampSteps();
		void SlamSteps();
		void PunchesSteps();
		void GrabSteps();
		void AbsorbSteps();
		void RushesSteps();
		void ReboundSteps();
		/** What it holds swallowed and chewed, then spat out; held up in its grab, then thrown. */
		bool ChewSteps(uint32 Level);
		bool ThrowSteps(uint32 Level);

		/** Its size: 0 the largest, 2 the smallest. */
		int32 Size = 0;
		/** Divided from another: the down kind it comes in by (none: -1), and its gauge's reserve (none: -1). */
		int32 DividedBy = -1, DividedReserve = -1;
		/** A bar of its gauge broken, it divides as it goes down. */
		bool bDivides = false;
		/** An ooze has come into it since it last looked. */
		bool bTookOoze = false;
		/** The oozes it may draw in, and those it may send, as it last chose. */
		std::vector<FOoze*> ToAbsorb, ToSend;
		/** Its bounds' speeds (across and up), how many it makes and has made. */
		std::array<float, 2> BoundSpeed{};
		int32 BoundCount = 0, BoundsMade = 0;
		/** Its punches and its rushes: how many it makes and has made. */
		int32 PunchCount = 0, PunchesMade = 0, RushCount = 0, RushesMade = 0;
		/** Its rebound's bounces, the most of them, and the way it was sent. */
		int32 Bounces = 0, MostBounces = 0;
		float ReboundWay = 1.0f;
	};
}

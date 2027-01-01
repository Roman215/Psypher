#pragma once

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** Belial's actions above the common ones, by the game's own numbers. */
	namespace BelialAction
	{
		/** Its bites and tail strikes: across, down, the tail up and down; a bite down then across. */
		constexpr uint16 SideBite = 100, DownBite = 101, UpperTail = 102, DownTail = 103, Bites = 104;
		/** Under the sand: its dive and swim, its vacuum, its dust ball, its tackle, its smash, its burrow to beside its
		 * target, its spewed dust. */
		constexpr uint16 Dive = 105, Vacuum = 106, DustBall = 107, Tackle = 108, Smash = 109, Burrow = 110,
			Spew = 111;
	}

	/** The shots Belial looses, by the game's own numbers. */
	namespace BelialShot
	{
		/** Its dust ball, and the one a strike turns back; its dust, and the dust a strike turns back. */
		constexpr int32 DustBall = 0x1B, StruckBall = 0x1C, Dust = 0x1D, StruckDust = 0x1E;
		/** Its smash's shock and the waves along the ground; its sonic wave; a falling block. */
		constexpr int32 Shock = 0x1F, Sonic = 0x20, Wave = 0x21, Block = 0x22;
	}

	/**
	 * Belial (type 30), the sand worm: a round's boss that bites and strikes with its tail, swims under the sand and
	 * bursts out of it, draws the dust it spewed back into its mouth with whatever else comes near (eating it), and
	 * spews dust, dust balls and sonic waves. Its poses and its sand's effects go by the stage's round.
	 */
	class FBelial final : public FRefinedEnemy
	{
	public:
		/** Of any variant (the boss rush's own is the first): the variant changes nothing of its own. */
		PSYPHERCORE_API FBelial(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "Character/REHD_Belial.mbs";
		static constexpr int32 Type = 30;

		/** Its dust in its belly, and its dust still about the stage. */
		int32 DustEaten = 0, DustOut = 0;
		/** Its dressing of a shot of its kinds, for its dust ball's dust; a shot loosed for one of its grains. */
		void DressOwnShot(int32 Kind, FShotLook& Look) { DressShot(Kind, Look); }
		FRefinedShot* LooseShot(int32 Kind, std::array<float, 2> Place, std::array<float, 2> Direction)
		{
			return LaunchShot(Kind, Place, Direction);
		}

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool MayChooseAfter(uint16 Action) const override;
		void AfterStep() override;
		void ActionChanging(uint16 Next) override;
		void ClassAction(uint16 Action) override;
		bool HoldStep(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void ZoneReached(const FForceZone& Zone, FRefinedObject& Body) override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		float RunFrom() const override;

	private:
		/** Its choice by its target's measure: an action, a walk (8) or a turn (20). */
		int32 ChooseByMeasure(const FTargetMeasure& Of) const;
		/** Its poses' set by the stage's round: Valentine's (0), Elrit's (1), Titania's (2), else none (-1). */
		int32 RoundSet() const;
		/** Whether the stage is Titania's (or the boss rush's stage that takes it), where blocks fall. */
		bool BlocksFall() const;

		/** Its dive into the sand, at a level of its action: the dive played, then down into the sand (dust thrown up
		 * while the stage holds little), held 60 frames. True once done. */
		bool Sink(uint32 Level);
		/** Its swim under the sand, at a level: swimming, attacking as it swims, then bursting out. */
		void Swim(uint32 Level, bool bLong);
		/** Its plain swim at a level: off, along, turning; true once it has swum its least with a target. */
		bool SwimAlong(uint32 Level);
		/** Its attacking swim at a level: off, along, turning, ending; true once ended. */
		bool SwimAttack(uint32 Level, bool bLong);
		/** Its burst out of the sand at a level (into a strike up, when attacking): dust thrown out. True once done. */
		bool BounceOut(uint32 Level, bool bAttack);
		/** Its vacuum at a level: the sand drawn toward its mouth; then what it does next. True once done. */
		bool VacuumSteps(uint32 Level);
		/** Its dust ball's throw (the action's whole). */
		void DustBallAction();
		/** Its tackle at a level; true once done. */
		bool TackleSteps(uint32 Level);
		/** Its smash at a level: its shocks and waves either way (and the blocks falling where they do). */
		void SmashSteps(uint32 Level);
		/** Its burrow (the action's whole): down into the sand, then up beside its target. */
		void BurrowAction();
		bool SinkAway(uint32 Level);
		bool RiseNear(uint32 Level);
		/** Its spews (the action's whole, at most a count in a row while its target stays in its reach). */
		bool SpewSteps(uint32 Level, int32 Most);
		/** One spew at a level: dust and sonic waves from its mouth; true once played. */
		bool SpewOnce(uint32 Level);
		/** The sand's effect of a swim's pose (none in the rounds without one), in place of the last. */
		void SwapSandEffect(int32 Request);
		/** Dust thrown up from about it, a count (each a delay later than the last, from a first delay). */
		void ThrowDust(int32 Count, int32 FirstDelay, int32 Every);

		/** The sand's effect of its swim, and the vacuum's two (either way). */
		FStageEffectLink SandEffect;
		std::array<FStageEffectLink, 2> VacuumEffects;
		/** The frames before it may dive again. */
		int32 DiveWait = 0;
	};
}

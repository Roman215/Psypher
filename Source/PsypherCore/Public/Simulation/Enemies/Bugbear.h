#pragma once

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	class FRefinedShot;

	/** The bugbear's actions above the common ones, by the game's own numbers. */
	namespace BugbearAction
	{
		/** It dives into the ground and rises again beside its target; it calls up elementals; it drains with a circle
		 * that pulls bodies in; it stretches out; it stretches out and runs at its point; its two scratches; it runs on
		 * scratching; it raises an arm out of the ground under its target. */
		constexpr uint16 Dive = 100, Rise = 101, Elementals = 102, Drain = 103, Stretch = 104, StretchMove = 105,
			Scratch = 106, OtherScratch = 107, ScratchMove = 108, LandArm = 109;
	}

	/** The shots a bugbear looses, by the game's own numbers. */
	namespace BugbearShot
	{
		/** The arm out of the ground; the draining circle; the drops of life it draws from what it strikes. */
		constexpr int32 LandArm = 0x42, DrainCircle = 0x43, DrainBullet = 0x44;
	}

	/**
	 * The bugbear (type 50), a middle boss: a hulking shadow that dives into the ground and rises beside its target,
	 * stretches and scratches, runs at its target stretched out or scratching, raises an arm out of the ground under its
	 * target, calls up elementals, and spreads a circle that pulls bodies toward it and drains them, each drop of life
	 * homing back to heal it.
	 */
	class FBugbear final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FBugbear(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "character/REHD_Bugbear.mbs";
		static constexpr int32 Type = 50;

		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		void ActionChanging(uint16 Next) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		bool CastSpell(uint32 Level, int32 Spell) override;
		float ClassDamage(float Value, const FHitRecord& Hit) override;

	private:
		/** Its choice by the measure: an action, 8 a walk, -1 none. */
		int32 Choose(const FTargetMeasure& Of);
		/** It rises beside its target (101): placed at a drawn distance either side of it, then up out of the ground. */
		void RiseAction();
		/** Its drain (103): its circle spread and kept on it while its pull draws bodies in, until the circle is gone. */
		void DrainAction();
		/** The stretch move's steps at a level: stretched out, it runs at a point until near it (turning back once past
		 * it) or until told to stop, then draws back in. True once done. */
		bool StretchMoveSteps(uint32 Level, std::array<float, 2> To, bool bStop);
		/** The scratch move's steps at a level: scratching on the run, one side then the other, until told to stop. True
		 * once done. */
		bool ScratchMoveSteps(uint32 Level, bool bStop);
		/** Its arm out of the ground under its target (the cast's spell): true once the arm is gone. */
		bool LandArmSpell(uint32 Level);

		/** Its draining circle and its arm out of the ground while they last. */
		FRefinedShot* Circle = nullptr;
		FRefinedShot* Arm = nullptr;
		/** The effect it keeps raised at its kind-5 box while it lasts. */
		FStageEffectLink Breath;
	};
}

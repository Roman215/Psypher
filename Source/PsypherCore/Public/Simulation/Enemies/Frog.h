#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The frog's actions above the common ones, by the game's own numbers. */
	namespace FrogAction
	{
		/** Its tongue ahead; its tongue upward; its leap with its tongue at the end; its slide. */
		constexpr uint16 Tongue = 100, UpperTongue = 101, TongueLeap = 102, Slide = 103;
		/** Its leaping slam after a wait, and straight away; spitting water; spitting a seed; spitting out a potion. */
		constexpr uint16 Slam = 104, QuickSlam = 105, SpitWater = 106, SpitSeed = 107, SpitPotion = 108;
	}

	/** The shots a frog looses, by the game's own numbers. */
	namespace FrogShot
	{
		/** The water it spits, lobbed onto its point. */
		constexpr int32 Water = 0xBD;
	}

	/**
	 * The frog (type 85, variants 0-2): a frog of the swamps that keeps to the ground and chooses only while on it. The
	 * common frog (variants 0 and 2, the third a giant that shakes the ground as it leaves and lands on it) lashes its
	 * tongue, leaps at its target with its tongue or slams down on it, slides, hops, spits water, a seed, or a potion it
	 * throws; the other (variant 1) creeps slower and hops and slams by other weights.
	 */
	class FFrog : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FFrog(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's files of its body's animations: the frogs', the giant toad's (variant 2). */
		static constexpr std::string_view BodyFile = "Character/REHD_Frogg.mbs";
		static constexpr std::string_view ToadBodyFile = "Character/REHD_Toad.mbs";
		static constexpr int32 GiantToad = 2;
		static constexpr int32 Type = 85;

		/** It stands for a body changed under a curse: the body's statuses and mark taken as it sets up, every hit it
		 * takes passed on to the body, never felled itself; gone, the body is handed to whatever holds it. */
		void StandFor(FRefinedObject& Cursed)
		{
			StandsFor = &Cursed;
			bStands = true;
		}
		/** The cursed body's own stands by it instead. */
		bool HasSmallGauge() const override { return !bStands && FRefinedEnemy::HasSmallGauge(); }
		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 ChoosePart(int32 StageLevel) const override;
		bool ChooseAttacking() override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		int32 CounterAttack() const override { return 0x1D4; }
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		float RunFrom() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		std::array<float, 2> DashSpeed() const override;
		std::array<float, 2> DashSlowing() const override;
		int32 RepelledReaction() const override;
		void ClassSetUp() override;
		void AfterHit(FHitRecord& Hit) override;
		void TaskEnding() override;

	private:
		/** The common frog (variants 0 and 2) rather than the other. */
		bool Common() const { return (Variant & ~2) == 0; }
		/** The choice by the measure, after the action just over: the common frog's (a table built by its own draws),
		 * the other's. */
		int32 ChooseCommon(const FTargetMeasure& Of, uint16 Ended);
		int32 ChooseOther(const FTargetMeasure& Of);
		/** Its slam at a level of its action: its crouch played until it loops, some frames held, then the roll swing
		 * at a speed under a gravity. True once played. */
		bool PlaySlam(uint32 Level, std::array<float, 2> Speed, uint32 Frames);
		/** Its spit (106-108): its pose, wound up its spit's frames; as its mouth is posed, water lobbed at its point or
		 * its item made there and spat. */
		void Spit(uint16 Action);

		/** The item it spits. */
		int32 SpatItem = 0;
		/** The cursed body it stands for, if any. */
		FRefinedObject* StandsFor = nullptr;
		bool bStands = false;
	};
}

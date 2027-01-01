#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The alraune's and its child's actions above the common ones, by the game's own numbers (the child has the first
	 * three). */
	namespace AlrauneAction
	{
		/** Its swipe at its target's height; its lash; its rush to a point past its target. */
		constexpr uint16 Swipe = 100, Lash = 101, Rush = 102;
		/** Its spores rained down, its hearts, its seeds fired in three fans, its seed gun, its mandragora seeds. */
		constexpr uint16 Spores = 103, Hearts = 104, Seeds = 105, SeedGun = 106, MandragoraSeeds = 107;
	}

	/** The shots the alraune looses, by the game's own numbers. */
	namespace AlrauneShot
	{
		/** A seed of its fans; a seed of its gun; a mandragora's seed; a spore; a heart (one for Cornelius and Oswald);
		 * a seed it drops as it is knocked down. */
		constexpr int32 Seed = 0, GunSeed = 1, MandragoraSeed = 2, Spore = 3, Heart = 4, CharmingHeart = 5, Dropped = 6;
	}

	/**
	 * What the alraune and its child share: their poses, their swipe, lash and rush, their down (a floater's) with the
	 * seed a down drops, their death and their shots' looks.
	 */
	class FAlrauneBase : public FRefinedEnemy
	{
	public:
		FAlrauneBase(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		static constexpr std::string_view BodyFile = "character/REHD_Alrune.mbs";

	protected:
		int32 MapAnimation(int32 Request) override;
		void AnimationSet() override { bSeedDropped = false; }
		const std::array<float, 4>* Zone(int32 Index) const override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool DownPhases(uint32 Level) override;
		bool DeathSequence(uint32 Level) override;
		int32 CounterAttack() const override { return 0; }
		/** Its common actions (100-102); false for one it lacks. */
		bool SharedAction(uint16 Action);
		/** Its rush toward its point at a level: set off, run until a wall or its point, slow to a stop, end; true once
		 * done. */
		bool RushSteps(uint32 Level, std::array<float, 2> To);
		/** A shot of a kind at its kind-3 box's corner (none without it), heading along a direction, its start speed
		 * drawn when asked. */
		void LaunchAtMouth(int32 Kind, std::array<float, 2> Direction, bool bDrawSpeed, int32 Delay = 0);
		/** Its point: where its rush heads. */
		std::array<float, 2> RushPoint{};

	private:
		/** Its downs take two poses by turns: this one while set. */
		bool bFirstDownPose = true;
		/** A seed dropped in this animation of its down. */
		bool bSeedDropped = false;
		/** The seed its down's poses drop, once each, as its kind-3 box is placed. */
		void DropSeed(bool bOnce);
	};

	/**
	 * The alraune (type 42), a middle boss: a great flower that swipes, lashes and rushes, fires fans of seeds and a seed
	 * gun, rains spores and looses charming hearts as it weakens, sows mandragoras, and calls grizzlies in from the
	 * view's edges. A break of its boss gauge gives nothing.
	 */
	class FAlraune final : public FAlrauneBase
	{
	public:
		PSYPHERCORE_API FAlraune(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr int32 Type = 42;

	protected:
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassSetUp() override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		void EntryPoseAction() override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		/** A break of its boss gauge gives nothing. */
		void GaugeBroken() override {}

	private:
		/** Its choice by the measure: an action, 8 a walk. */
		int32 Choose(const FTargetMeasure& Of);
		/** Whether it may sow mandragoras now. */
		bool MaySowMandragoras() const;
		/** Whether it may call grizzlies now (its wait aside). */
		bool MayCallGrizzlies() const;
		/** A grizzly called in from a side of the view once its wait is out. */
		void CallGrizzlies();
		bool SporesStep();
		bool HeartsStep();
		bool SeedsSteps(uint32 Level);
		bool SeedGunSteps(uint32 Level);
		/** Its seed gun at one of its heights at a level: its start, its gun looping a seed a mouthful until it is told to
		 * end, its end; true once done. */
		bool FireSeedGun(uint32 Level, int32 Start, int32 Loop, int32 End, float Aim, float Spread, bool bStop);
		bool MandragoraSeedsStep();

		/** Its waits before its spores, its hearts, its mandragora seeds and its next grizzly. */
		int32 SporeWait = 0, HeartWait = 0, MandragoraWait = 0, GrizzlyWait = 0;
	};

	/** The alraune's child (type 43): grown from a bulb, it swipes, lashes and rushes, and vanishes once felled. */
	class FAlrauneChild final : public FAlrauneBase
	{
	public:
		PSYPHERCORE_API FAlrauneChild(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr int32 Type = 43;

	protected:
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassSetUp() override;
		void ClassAction(uint16 Action) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		bool VanishesAtOnce() const override { return true; }

	private:
		int32 Choose(const FTargetMeasure& Of);
	};

	/** The alraune's bulb (type 44): planted by a mandragora, it grows large and then into a child. */
	class FAlrauneBulb final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FAlrauneBulb(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = FAlrauneBase::BodyFile;
		static constexpr int32 Type = 44;
		/** It grows (100): from small to large, or from large into a child. */
		static constexpr uint16 Grow = 100;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16) const override { return 5; }
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;

	private:
		bool bLarge = false;
		/** Its wait before it grows. */
		int32 GrowWait = 0;
	};

	/**
	 * The alraune's mandragora (type 45): sown by its seeds, it comes up out of the ground after a while, seeks out
	 * grizzlies, seizes and eats them, and once it has eaten enough turns into a bulb. Its strike meets nothing else.
	 */
	class FAlrauneMandragora final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FAlrauneMandragora(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = FAlrauneBase::BodyFile;
		static constexpr int32 Type = 45;
		/** Its bite, which seizes; its turning into a bulb. */
		static constexpr uint16 Bite = 100, Sprout = 101;

		bool MayStrike(const FRefinedObject& Other) const override;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		FRefinedObject* ThinkTarget() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool ReadiedStep(uint32 Level) override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		bool HoldStep(uint32 Level) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;

	private:
		/** Whether a body is a grizzly it may eat. */
		static bool Edible(const FRefinedObject& Other);
		/** Its wait to come up, drawn as it is made. */
		uint32 AppearWait = 0;
		/** Its wait before it seeks another grizzly; the grizzlies it has eaten. */
		int32 EatWait = 0, Eaten = 0;
	};
}

#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

#include <vector>

namespace Psypher
{
	/** The frost giant's actions above the common ones, by the game's own numbers. */
	namespace FrostGiantAction
	{
		/** Its pinch; its smash, splashing ice either way; its swing. */
		constexpr uint16 Pinch = 100, Smash = 101, Swing = 102;
		/** Its body press, leapt at its target; its hip press, dropped on it from above and bounding again. */
		constexpr uint16 BodyPress = 103, HipPress = 104;
		/** Its icy breath, summoning ice elementals; its freeze storm, driving bodies before it. */
		constexpr uint16 IceBreath = 105, FreezeStorm = 106;
		/** Its foot press ahead and behind, splashing ice either way. */
		constexpr uint16 FootPress = 107, FootPressBehind = 108;
		/** Its great punch into the ground: ice splashed in rows and rocks falling. */
		constexpr uint16 SuperPunch = 109;
		/** Its rush at a point; its rolling dash; its ice ball; its nose's frost, a cloud that hangs before it. */
		constexpr uint16 Rush = 110, DashRoll = 111, IceBall = 112, NoseFrost = 113;
	}

	/** The shots the frost giant looses, by the game's own numbers. */
	namespace FrostGiantShot
	{
		/** The hip press's wave where it lands, and in rows either way. */
		constexpr int32 LandWave = 0xBE, LandWaves = 0xBF;
		/** A splash of ice where a blow lands, and in rows either way. */
		constexpr int32 Splash = 0xC0, Splashes = 0xC1;
		/** Its ice ball; a rock its punch shakes down; its nose's frost; an icicle a cage drops; one it never looses. */
		constexpr int32 IceBall = 0xC2, Rock = 0xC3, NoseFrost = 0xC4, Icicle = 0xC5, Unused = 0xC6;
	}

	class FFrostGiantCage;

	/**
	 * The frost giant (type 53), a middle boss: a hulk carrying three caged trolls on its back, which pinches, smashes,
	 * swings, leaps on its target and drops onto it from above, punches the ground into rows of ice and falling rocks,
	 * charges and rolls, breathes ice elementals and a storm that drives bodies before it, and hangs a cloud of frost
	 * before its nose. Its body is part of the stage (others stand on it); a second sprite draws its front tracks above
	 * its cages.
	 */
	class FFrostGiant final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FFrostGiant(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "character/REHD_FrostBen.mbs";
		static constexpr int32 Type = 53;
		/** Its caged trolls' variant of its type; its breath's ice elementals' variant. */
		static constexpr int32 CageVariant = 2, ElementalVariant = 2;

		/** The cage at a place on its back, or none (gone). */
		FFrostGiantCage* Cage(int32 Index) const;
		/** Whether it moves about in an action that would carry what rides it (a press, a charge, a roll). */
		bool Carrying() const { return bCarrying; }
		/** Looses a cage's icicle from a place along a way (its cages' shots are its own). */
		void LooseIcicle(std::array<float, 2> From, std::array<float, 2> Way) { LaunchShot(FrostGiantShot::Icicle, From, Way); }

	protected:
		bool CastsNoRoundShadow() const override { return true; }
		int32 MapAnimation(int32 Request) override;
		void AnimationSet() override;
		void SyncSprites() override;
		int32 SpritesDrawnBeforeBody() const override { return 2; }
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassSetUp() override;
		void ClassBeforeStep() override;
		void AfterStep() override;
		void ClassAction(uint16 Action) override;
		void ActionChanging(uint16 Next) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		bool VanishesAtOnce() const override { return true; }
		bool CanGuard() const override { return false; }
		void Forget(const FRefinedObject& Gone) override;

	private:
		/** Its choice by the measure: an action, 8 a walk, 20 a turn, -1 none. */
		int32 Choose(const FTargetMeasure& Of);
		bool PinchSteps(uint32 Level);
		bool SmashSteps(uint32 Level, int32 WindUpFrames);
		bool BodyPressSteps(uint32 Level, uint32 StartFrames);
		bool HipPressSteps(uint32 Level, uint32 StartFrames, int32 Bounds);
		void IceBreathStep();
		bool FreezeStormSteps(uint32 Level, uint32 StartFrames, uint32 StormFrames);
		bool FootPressSteps(uint32 Level, bool bBehind);
		void SuperPunchStep();
		bool RushSteps(uint32 Level);
		bool DashRollSteps(uint32 Level);
		void IceBallStep();
		void NoseFrostStep();
		/** Its point at its target (the nearer way round), when it can be targeted and lies within its long range
		 * ahead of it. */
		void AimAtTarget(bool bAheadOnly);
		/** The splashes of a blow at its kind-3 box's corner as a keyframe poses it: one there, rows either way. */
		void SplashAtFist(int32 Count, int32 Interval, float Across, float Step, float Shrink, int32 Shake);

		/** Its cages on its back, by their places (none once gone). */
		std::vector<FFrostGiantCage*> Cages;
		/** Its nose's frost while it hangs. */
		FRefinedShot* Frost = nullptr;
		/** The frames before its nose may frost again, and the wait it was given. */
		int32 FrostWait = 0, FrostWaitGiven = 0;
		/** Set by its presses, charge and roll each step, cleared before it. */
		bool bCarrying = false;
	};

	/**
	 * A caged troll on the frost giant's back (type 53, variant 2): kept at its place on its back and drawn as its giant
	 * is, it rattles now and then and drops an icicle; struck open, it lets its troll fall out. It goes with its giant.
	 */
	class FFrostGiantCage final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FFrostGiantCage(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = FFrostGiant::CageVariant);

		static constexpr std::string_view BodyFile = FFrostGiant::BodyFile;
		static constexpr int32 Type = FFrostGiant::Type;
		/** It drops an icicle (100); it lies still while its giant is felled or busy (101). */
		static constexpr uint16 Drop = 100, Tucked = 101;

		/** Hung on a giant's back at a place of it. */
		void HangOn(FFrostGiant& Giant, int32 Place);
		int32 Place() const { return BackPlace; }
		FFrostGiant* Giant() const { return Bearer; }
		/** Its giant moves on to an action that has it lie still (unless it is felled), or to one that has it rattle
		 * again (when it lies still). */
		void Tuck();
		void Untuck();

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override { return false; }
		/** Its own step runs its actions. */
		void ClassAction(uint16) override {}
		void RunActions() override;
		void OnDeath() override;
		void EndAction(int32 Reason) override;
		void Forget(const FRefinedObject& Gone) override;

	private:
		/** Its sprite's look taken from its giant's each step. */
		void FollowGiant();
		void ReadiedSteps();
		void IdleSteps();
		void DropSteps();
		FFrostGiant* Bearer = nullptr;
		int32 BackPlace = -1;
		/** Its first rattle's wait and its idle's, drawn as it is made. */
		uint32 ReadyWait = 0, IdleWait = 0;
	};
}

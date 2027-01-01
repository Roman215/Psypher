#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

#include <vector>

namespace Psypher
{
	/** The myconid's actions above the common ones, by the game's own numbers. */
	namespace MyconidAction
	{
		/** Its change of form; its plain form's rocket dive, poison spores and walk up close; its floating form's spit,
		 * mushrooms sown and set off, somersault, heel drop, diving kick, whips and hearts; its giant form's punches,
		 * charged punch, upper, charged upper, mushroom punch, stamps, roll and mushroom stamp. */
		constexpr uint16 Change = 100, RocketDive = 101, PoisonSpores = 102, WalkClose = 103, Spit = 104,
			Mushrooms = 105, Somersault = 106, HeelDrop = 107, Kick = 108, Whips = 109, Hearts = 110, Punches = 111,
			ChargedPunch = 112, Upper = 113, ChargedUpper = 114, MushroomPunch = 115, Stamps = 116, Roll = 117,
			MushroomStamp = 118;
	}

	/** The shots the myconid looses, by the game's own numbers. */
	namespace MyconidShot
	{
		/** Its poison spores; its spit and the splash it ends in; a mushroom it sows, and the mushroom struck back;
		 * its hearts (the second for a man); its rows of mushrooms (three kinds in turn; another three it never
		 * looses); the wave of its stamp, the waves that run from it, the landing of its roll, its mushroom stamp's
		 * mushroom. */
		constexpr int32 PoisonSpore = 0x157, Spit = 0x158, SpitSplash = 0x159, Mushroom = 0x15A,
			StruckMushroom = 0x15B, Heart = 0x15C, ManHeart = 0x15D, UnloosedMushroom = 0x15E, RowMushroom = 0x161,
			StampWave = 0x164, LandWave = 0x165, RollLanding = 0x166, StampMushroom = 0x167;
	}

	/**
	 * The myconid (type 56), a middle boss of five map stages: a fungus of three forms it changes between as it wears
	 * down (variants 0 plain, 1 floating, 2 giant). Plain, it dives at its target like a rocket, breathes poison spores
	 * and leaps over or away; floating, it spits, sows mushrooms that it then sets off, somersaults, drops its heel,
	 * kicks diving, whips and looses homing hearts; giant, it punches (charged or not), stamps waves along the ground,
	 * punches a row of mushrooms up, rolls and stamps a mushroom out.
	 */
	class FMyconid final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FMyconid(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		static constexpr std::string_view BodyFile = "character/REHD_Myconid.mbs";
		static constexpr int32 Type = 56;
		/** Its forms, by variant. */
		static constexpr int32 Plain = 0, Floating = 1, Giant = 2;

		void Forget(const FRefinedObject& Gone) override;
		bool Floats() const override { return Variant == Floating; }

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 RemapPose(int32 Index) const override;
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		/**
		 * Its counter by its form: plain, its rocket dive at its target; floating, its whip, somersault or heel drop;
		 * giant, its upper or a stamp. A draw each but the plain form's.
		 */
		bool CounterStep(uint32 Level) override;
		bool DownFlight(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool Hovers() const override { return false; }
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		std::array<float, 2> HopBackSpeed() const override;

	private:
		/** Its form's choice by the measure: an action, 8 a walk, 9 a leap, 103 a walk up close, -1 none. */
		int32 ChoosePlain(const FTargetMeasure& Of);
		int32 ChooseFloating(const FTargetMeasure& Of);
		int32 ChooseGiant(const FTargetMeasure& Of);
		/** Its leap over its target (close) or back from it (farther), at its jumping pace. */
		bool OrderLeap(const FTargetMeasure& Of);
		/** The form it changes to: plain and floating each other's, or giant once worn and its wait out; giant, either
		 * of the others by a draw. */
		int32 NextForm();
		/** A parameter of its present form (N's given, the others six on). */
		float FormParameter(std::size_t Plain) const;

		void ChangeAction();
		/** Its change to floating (from plain, or from giant by another pose), at a level; true once done. */
		bool RiseFloating(uint32 Level, int32 Pose);
		/** Its change down from floating (to plain, or to giant), at a level; true once done. */
		bool SettleFrom(uint32 Level, int32 Pose);
		/** The change done: its form's wait, the giant's interval and its pose's motion, the form taken. */
		void BecomeForm(int32 Form);
		bool RocketDiveSteps(uint32 Level, std::array<float, 2> Goal, uint32 Start);
		bool PoisonSporeSteps(uint32 Start, uint32 Frames);
		void SpitAction();
		bool MushroomSteps(uint32 Start);
		bool SomersaultSteps(uint32 Level);
		bool HeelDropSteps(uint32 Level, uint32 Start);
		bool KickSteps(uint32 Start);
		bool WhipSteps();
		void HeartsAction();
		bool PunchSteps(uint32 Start, int32 Count);
		bool MushroomPunchSteps(uint32 Start, int32 Count);
		bool StampSteps(uint32 Level, uint32 Start, int32 Count);
		/** Its stamp's waves from both its feet: a wave where each stands, a row of waves running on from it. */
		void StampWaves(int32 Count);
		bool RollSteps(uint32 Start, int32 Least, int32 Most);
		/** Its roll's bounces at a level: sent up and on, coming down; landed, a jolt and its landing's shot, then up
		 * again unless it is to end. True once landed to end. */
		bool RollBounce(uint32 Level, bool bEnds);
		bool MushroomStampSteps(uint32 Start);

		/** Frames before it may change its form again, and (not giant) before it may change to giant. */
		int32 ChangeWait = 0, GiantWait = 0;
		/** Frames before its giant form's mushroom attacks again. */
		int32 MushroomWait = 0;
		/** The mushrooms it last sowed (none once each is gone). */
		std::vector<FRefinedShot*> Sown;
	};
}

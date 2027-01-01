#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The Vulcan's actions above the common ones, by the game's own numbers. */
	namespace VulcanAction
	{
		/** Its slash; its slash down; its thrust from a rise; its thrust down from above, raising pillars of fire; its
		 * tackle from a rise. */
		constexpr uint16 Slash = 100, SlashDown = 101, Thrust = 102, LandingThrust = 103, Tackle = 104;
		/** Its slash, slash down and thrust in one; its fire bolts; its call of salamanders; its pillars of fire. */
		constexpr uint16 Combination = 105, FireBolts = 106, CallFriends = 107, FirePillars = 108;
	}

	/** The shots the Vulcan looses, by the game's own numbers. */
	namespace VulcanShot
	{
		/** A fire bolt straight at its point, one in an arch; a pillar of fire (where a bolt lands); a landing's pillars in
		 * rows; the flame where its landing thrust strikes. */
		constexpr int32 Bolt = 0x218, ArchedBolt = 0x219, Pillar = 0x21A, Pillars = 0x21B, LandingFlame = 0x21C;
	}

	/** The flown Vulcan's actions above the common ones, by the game's own numbers. */
	namespace FlownVulcanAction
	{
		/** Its passes as the stage's device sends it in: with fans of lava; with a roar; with a charge at its target. */
		constexpr uint16 LavaPass = 100, RoarPass = 101, ChargePass = 102;
		/** Its battle's: a drift to the view's right at a height drawn, lava raining from above, a lunge at the player;
		 * its leaving past the view's right as it fades, away unseen; its arrival, the battle begun; its charge. */
		constexpr uint16 Drift = 103, LavaRain = 104, Lunge = 105, Leave = 106, Away = 107, Arrive = 108, Charge = 109;
	}

	/** The shots the flown Vulcan looses, by the game's own numbers. */
	namespace FlownVulcanShot
	{
		/** Lava fanned ahead, the same fanned the other way; lava fanned downward; lava raining from above the view. */
		constexpr int32 Lava = 0x1C5, OtherLava = 0x1C6, DownLava = 0x1C7, RainingLava = 0x1C8;
	}

	/**
	 * The Vulcan (type 51), a middle boss of Volkenon: a fire spirit floating with a burning sword that slashes and
	 * slashes down, rises and thrusts or tackles, drops onto its target raising rows of pillars of fire, fires bolts
	 * straight or in an arch that burst into pillars where they land, raises pillars under its target, and calls
	 * salamanders in when it stands alone, worn.
	 */
	class FVulcan : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FVulcan(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "character/REHD_Vulcan.mbs";
		static constexpr int32 Type = 51;

	protected:
		int32 MapAnimation(int32 Request) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassAction(uint16 Action) override;
		int32 CounterAttack() const override { return 0x6F3; }
		bool DeathSequence(uint32 Level) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		float RunFrom() const override;
		std::array<float, 2> HopBackSpeed() const override;
		/** It floats once in play (any action past its readying). */
		bool Floats() const override { return 1 < Action(); }
		/** It holds its height but in its six close attacks. */
		bool Hovers() const override;
		bool VanishesAtOnce() const override { return true; }

	private:
		/** Its choice by the measure: an action, 8 a walk, 20 a turn, -1 none. */
		int32 Choose(const FTargetMeasure& Of);
		/** It rises toward its rise point at a rate for some frames (its point the target's height when that is ahead
		 * within its middle range); true once they are out. */
		bool RiseSteps(float Rate, uint32 Level, uint32 Frames);
		/** Its thrust: risen, then struck along its way; true once played. */
		bool ThrustSteps(float Rate, uint32 Level, uint32 Frames);
		/** Its landing thrust: up, down at speed with a strike, landed a while, back up; true once played. */
		bool LandingThrustSteps(uint32 Level, uint32 LandFrames, uint32 FallFrames);
		bool CombinationSteps(uint32 Level);
		void LandingThrustStep();
		void TackleStep();
		void FireBoltsStep();
		void CallFriendsStep();
		void FirePillarsStep();
		/** Its cast: begun, held some frames, then held until told it is done (ready meanwhile), and ended; true once
		 * played. */
		bool CastSteps(uint32 Level, bool bDone, uint32 Frames, bool& bReady);

		/** Where its rise heads. */
		std::array<float, 2> RisePoint{};
	};

	/**
	 * The flown Vulcan (type 96), Volkenon's middle boss on the stage flown through: the Vulcan on wings, flying in
	 * curves before the scrolling view. As it appears it charges its target and leaves; the stage's device sends it in
	 * again to pass with fans of lava or a roar, and at the last to begin its battle: it drifts to the view's right,
	 * rains lava from above, lunges at the player and charges its target, quicker as it weakens, and calls fire
	 * elementals in all the while.
	 */
	class FFlownVulcan final : public FVulcan
	{
	public:
		PSYPHERCORE_API FFlownVulcan(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		static constexpr int32 Type = 96;

	protected:
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16) const override { return true; }
		void ClassAction(uint16 Action) override;
		void ClassSetUp() override;
		void ClassFrameFlags() override;
		void ClassBeforeStep() override;
		void ActionChanging(uint16 Next) override;
		bool DownPhases(uint32 Level) override;
		bool DeathSequence(uint32 Level) override;
		int32 CounterAttack() const override { return FRefinedEnemy::CounterAttack(); }
		uint32 SlideFrames() const override { return 30; }
		bool Floats() const override { return true; }
		bool Hovers() const override { return false; }

	private:
		/** Its weakness by its hit points: 0 above a half, 1 above a quarter, 2 below; and the pace it gives. */
		int32 Weakness() const;
		float Pace() const;

		/** Its curve from where it stands to a place, both by the player across the stage's loop: out backward and
		 * in from ahead, bowed away from the player's height (its handles as they were without a player). */
		void AimCurve(std::array<float, 2> To);
		/** Its curve from a place to another, both by the player: its handles at a scale, bowed by the player's side
		 * and the way down. */
		void BowCurve(float Scale, std::array<float, 2> From, std::array<float, 2> To);
		/** The curve begun from where it stands for some frames: its end carried on as far as the view scrolls
		 * meanwhile, its handles placed by its kind (straight at the player's centre for the lunge). */
		void BeginCurve(int32 Frames);
		/** Its speed this frame along its curve at an age of the move. */
		void FollowCurve(uint32 Age, int32 Frames, int32 EaseIn, int32 EaseOut);
		/** Its move along its curve at a level, its poses at the next: turned toward its end, flying, slowing, turned
		 * about (to the left in battle), then held some frames past the move's end and done. True once done. */
		bool CurveSteps(uint32 Level, int32 Frames, int32 EaseIn, int32 EaseOut, uint32 Hold);
		/** A fan of lava at a level: an optional wait, its cast (pose by a kind) loosing the fan as its hand is posed,
		 * then its end. Ahead (turned 20 degrees and spread over 110) or downward (by its parameters). True once
		 * played. */
		bool LavaFanSteps(uint32 Level, int32 Count, uint32 Wait, int32 Kind, bool bOtherWay, bool bDownward);
		/** One salvo of lava raining in the view's eight columns, by a pattern of its weakness's table. */
		void RainLava(int32 Pattern, int32 Salvo);
		/** Three poses at a level: the first played, the second held some frames (holding meanwhile), the last
		 * played. True once played. */
		bool HoldSteps(uint32 Level, const std::array<int32, 3>& Poses, uint32 Frames, bool& bHolding);
		bool HoldSteps(uint32 Level, const std::array<int32, 3>& Poses, uint32 Frames);
		/** Its charge's steps: its rush ahead until near its target or past it, its braking, its curve back to the
		 * view's right and its settling. True once a step is over. */
		bool RushStep();
		bool BrakeStep();
		bool ReturnStep();
		bool SettleStep();

		void LavaPassAction();
		void RoarPassAction();
		void ChargePassAction();
		void DriftAction();
		void LavaRainAction();
		void LungeAction();
		void LeaveAction();
		void ArriveAction();
		void ChargeAction();

		/** Its curve: its kind (0 aimed, 1 bowed, 2 straight, 3 straight at the player), its start, handles and end. */
		int32 CurveKind = 0;
		std::array<float, 2> CurveStart{}, CurveFirst{}, CurveSecond{}, CurveEnd{};
		/** The frames of its move and their easing in and out, as its action set them. */
		int32 MoveFrames = 0, MoveEaseIn = 0, MoveEaseOut = 0;
		/** The weakness its lava rain began at, whose table and salvos it keeps to. */
		int32 RainWeakness = 0;
		/** Its battle is on (the elementals called in); the frames since the last. */
		bool bBattle = false;
		int32 CallFrames = 0;
	};
}

#pragma once

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The phoenix rider's actions above the common ones, by the game's own numbers. */
	namespace PhoenixRiderAction
	{
		/** It takes wing, or lands; its tackle; its swing down; its volcanic swing; its wing's sweep. */
		constexpr uint16 TakeWing = 100, Tackle = 101, SwingDown = 102, VolcanicSwing = 103, Wing = 104;
		/** Its thrust; its rolling fire; its jumping wing roll; its tornado; its fire elementals; its phoenix flight. */
		constexpr uint16 Thrust = 105, RollingFire = 106, JumpingWingRoll = 107, Tornado = 108, Elementals = 109,
			Phoenix = 110;
	}

	/** The shots the phoenix rider looses, by the game's own numbers. */
	namespace PhoenixRiderShot
	{
		/** Its volcanic swing's burning ground, which rains lava; the phoenix's dive into the ground, and the lava it
		 * bounces out of; the flames its charges leave on the ground; its rolling fire's homing bolts. */
		constexpr int32 Volcano = 0x1B2, Dive = 0x1B3, BounceOut = 0x1B4, GroundFire = 0x1B5, Bolt = 0x1B6;
		/** A drop of lava; where one lands, and where one falls on the ground or is struck. */
		constexpr int32 Lava = 0x1B7, LavaSplash = 0x1B8, LavaBurn = 0x1B9;
		/** Its tornado; its swing down's smash and the waves that run from it. */
		constexpr int32 Tornado = 0x1BA, Smash = 0x1BB, Wave = 0x1BC;
	}

	/**
	 * The phoenix rider (type 52), a middle boss of Volkenon: a knight riding a fire bird, on the ground or aloft
	 * (floating), who tackles leaving flames on the ground, swings down raising waves, swings a volcano out of the
	 * ground that rains lava, thrusts, sweeps with its wing, looses homing bolts as it rolls, leaps in a wing roll,
	 * raises a tornado, summons fire elementals about it and, aloft and rested, takes flight as a phoenix: across the
	 * stage and out of the view, then diving from above or bouncing out of the ground in a burst of lava, and back in.
	 */
	class FPhoenixRider final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FPhoenixRider(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "character/REHD_PhenixRider.mbs";
		static constexpr int32 Type = 52;

		bool CastsNoShadow() const override { return true; }
		/** Its shot that bounces it out of the ground is gone: its volcanic swing waits its whole wait again. */
		void Forget(const FRefinedObject& Gone) override;
		FStageEffect* RaiseStunEffect() override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void AnimationSet() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassBeforeStep() override;
		void ActionChanging(uint16 Next) override;
		void ClassAction(uint16 Action) override;
		/**
		 * Its counter: a target ahead within its nearest range across and below its far height draws its wings' strike,
		 * its swing down or its thrust; farther ahead, the swing or the thrust; else the swing.
		 */
		bool CounterStep(uint32 Level) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		/** It floats while aloft, and never bobs. */
		bool Floats() const override { return bAloft; }
		bool Hovers() const override { return false; }

	private:
		/** Its choice by the measure, aloft or on the ground: an action, 8 a walk, 9 a jump, 17 a guard, 20 a turn, 130 a hop
		 * back, -1 none. */
		int32 ChooseAloft(const FTargetMeasure& Of);
		int32 ChooseOnGround(const FTargetMeasure& Of);
		/** Its footlight: its own glow at its foot while it is alive and near the floor, fading as it rises. */
		void UpdateFootlight();

		/** Its actions, each at level 1. */
		void TakeWingStep();
		bool AlightSteps(uint32 Level);
		bool TackleSteps(uint32 Level);
		bool SwingDownSteps(uint32 Level);
		void VolcanicSwingStep();
		bool ThrustSteps(uint32 Level);
		bool RollingFireSteps(uint32 Level, uint32 Frames, uint32 Interval);
		void JumpingWingRollStep();
		/** Its tornado and its elementals: its call played, held, the thing raised, its end played. */
		bool CallSteps(uint32 Level, uint32 Frames, bool bElementals);
		/** Flames on the ground under its front (or its foot) as it charges low, each after a drawn wait. */
		void LeaveGroundFire(float MostHeight, float Ahead, float Scale, uint32 LeastWait, uint32 MostWait);
		/** Drops of lava loosed about a place, out of a body's way (a shot's or its own). */
		void RainLava(const FRefinedObject& From, std::array<float, 2> About);

		// The phoenix flight (its own file).
		bool PhoenixSteps(uint32 Level, bool bTimeUp);
		bool PhoenixStart(uint32 Level);
		bool PhoenixFly(uint32 Level);
		bool PhoenixDive(uint32 Level);
		bool PhoenixBounceOut(uint32 Level);
		bool PhoenixRise(uint32 Level);
		bool PhoenixReturn(uint32 Level);
		bool PhoenixLand(uint32 Level);
		/** Out of the view, held still while it would cross to its point at its pace out (a most of frames). */
		bool OutOfViewWait(uint32 Level);
		/** Out of the view and not drawn, still. */
		void HideOutOfView();

		/** Aloft (its bird flying). */
		bool bAloft = false;
		/** Its waits: its volcanic swing's, its phoenix's, its ground fire's. */
		int32 VolcanicWait = 0, PhoenixWait = 0, GroundFireWait = 0;
		/** Its volcano, and its phoenix's dive or bounce out, while they stand. */
		FRefinedShot* Volcano = nullptr;
		FRefinedShot* DiveShot = nullptr;
		/** Its footlight, while it glows. */
		FStageEffectLink Footlight;
		/** Where its tackle aloft first steers: its place at its target's height. */
		std::array<float, 2> RisePoint{};
	};
}

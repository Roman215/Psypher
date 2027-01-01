#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The axe knight's actions above the common ones, by the game's own numbers. */
	namespace AxeKnightAction
	{
		/** Its slash, short swing, upper swing and swing; its bash forward; its thrust into the ground with its waves;
		 * its charged smash with its shock; its leap and press from above; its rolling swing. */
		constexpr uint16 Slash = 100, ShortSwing = 101, Upper = 102, Swing = 103, Bash = 104, GroundThrust = 105,
			Smash = 106, HipPress = 107, RollSwing = 108;
	}

	/** The shots an axe knight looses, by the game's own numbers. */
	namespace AxeKnightShot
	{
		/** The waves of its thrust into the ground, either way; its smash's shock along the ground. */
		constexpr int32 GroundWave = 7, SmashShock = 8;
	}

	/**
	 * The axe knight (type 41): a heavy fighter with a great axe. Close by its zones it slashes, smashes at a target
	 * further ahead or rolls its axe round at one above; otherwise, its item's wait out (every 1800 frames) and its
	 * target ahead within its long range, it takes up an item; else by the gap it bashes, swings, leaps up out of sight
	 * to press down on its target, guards or walks in, and behind it turns, swings or thrusts its axe into the ground
	 * (waves either way). Its rolling swing
	 * keeps going while its target is ahead, and it is hard to stagger or knock down meanwhile.
	 */
	class FAxeKnight final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FAxeKnight(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "character/REHD_AxeKnight.mbs";
		static constexpr int32 Type = 41;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassAction(uint16 Action) override;
		int32 CounterAttack() const override { return 9; }
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;

	private:
		/** Its choice by the measure: an action, 8 a walk, 127 an item, -1 none. */
		int32 Choose(const FTargetMeasure& Of);
		/** The item it takes up: one to throw or a blessing within its long range, else a blessing or one of five. */
		int32 ChooseItem(const FTargetMeasure& Of);
		/** Its thrust into the ground (105): its waves along the ground either way as its axe's head is posed. */
		void GroundThrustAction();
		/** Its smash (106): its shock along the ground as its axe's head is posed. */
		void SmashAction();
		/** Its rolling swing (108), its steps at a level: its start; its swing round while its target is ahead (and
		 * not above it), going on by its pose's motion; over once its time is out and its pose comes round. */
		bool RollSwingSteps(uint32 Level, bool bTimeOut);
	};
}

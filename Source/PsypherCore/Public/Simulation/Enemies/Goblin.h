#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The goblin's actions above the common ones, by the game's own numbers. */
	namespace GoblinAction
	{
		constexpr uint16 QuickMove = 100, Slash = 101, SecondSlash = 102, Combination = 103, DashSlash = 104;
		constexpr uint16 ThrowDaggers = 105, AirDaggers = 106, JumpDaggers = 107;
	}

	/** The shots a goblin looses, by the game's own numbers. */
	namespace GoblinShot
	{
		/** Its thrown dagger, a dagger thrown from the air, the dagger it drops as it is knocked down, and that one
		 * struck back. */
		constexpr int32 Dagger = 0xD8, AirDagger = 0xD9, DroppedDagger = 0xDA, StruckDagger = 0xDB;
		/** The red goblin's, thrown and from the air. */
		constexpr int32 RedDagger = 0xDC, RedAirDagger = 0xDD;
	}

	/**
	 * The goblin (type 76), the most often placed enemy of the game: by the gap to its target and the height between
	 * them it turns, slashes when close, throws daggers in the middle or leaps and throws them from the air, hops back
	 * from a target above it, or walks; knocked down, it drops a dagger. Its fidgets idling are draws. The red goblin
	 * (variant 1) also darts in and strikes on out of it, dashes, throws daggers aloft and more of them at once, and
	 * takes up potions to throw.
	 */
	class FGoblin : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FGoblin(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Goblin.mbs";
		static constexpr int32 Type = 76;
		static constexpr int32 Red = 1;

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 ChoosePart(int32 StageLevel) const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool MayChooseAfter(uint16 Action) const override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		/** Its counter: a slash at its counter's speed, slowed as its finish. */
		bool CounterStep(uint32 Level) override;
		int32 CounterAttack() const override { return 0x214; }
		std::array<float, 4> Ranges() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		bool GuardsHeldBack() const override;
		bool IdleStep(uint32 Level) override;
		void ActionChanging(uint16 Next) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 2> HopBackSpeed() const override;

	private:
		/** Whether it is the red one. */
		bool IsRed() const { return Variant == Red; }
		/** The choice by the measure, a draw or two of the generator; -1 for none. The red one's, by the action it ended
		 * too. */
		int32 Choose(const FTargetMeasure& Of);
		int32 ChooseRed(const FTargetMeasure& Of, uint16 Ended);
		/** The red one's choice of a potion to throw (kept as the item to use): the action that takes it up, or -1. */
		int32 ChooseItem(const FTargetMeasure& Of);
		/** Its slashes and combination's parts through the enemy's attack sequence. */
		bool SlashAction(int32 Attack, uint32 Level, float StartRate, float Speed, float Deceleration, int32 WindUp,
			int32 Active, int32 Recovery);
		/** Its dash slash (104): its start played, a dash across striking, its end played. */
		bool DashSlashAction();
		/** Its daggers loosed from its hand (box kind 3) as its pose raises the throw: in a row along the ground, or a fan
		 * about a way ahead and up (-1) or, from a leap, ahead and down (1). */
		void ThrowDaggers();
		void FanDaggers(float Vertical);
	};
}

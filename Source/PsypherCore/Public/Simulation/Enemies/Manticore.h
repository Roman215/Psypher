#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The manticore's actions above the common ones, by the game's own numbers. */
	namespace ManticoreAction
	{
		/** Its bite level and upward; its tackle; its leap and press from above; its poisoned tail; its tail swept
		 * behind it; its scratch. */
		constexpr uint16 Bite = 100, BiteUp = 101, Tackle = 102, JumpPress = 103, PoisonTail = 104, BackTail = 105,
			Scratch = 106;
	}

	/** The shots a manticore looses, by the game's own numbers. */
	namespace ManticoreShot
	{
		/** Its poisoned tail's bubbles; its press's shock along the ground as it leaps and lands. */
		constexpr int32 PoisonBubble = 0x109, PressShock = 0x10A;
	}

	/**
	 * The manticore (type 57), a middle boss: a winged lion with a scorpion's tail. Ahead of it, its waits allowing, it
	 * tackles through its target (again on landing, its target then behind it), or leaps up out of sight to press
	 * down on it with a shock either side, or (worn down to half its hit points) raises its tail in a poisoned cloud
	 * that looses bubbles ahead; else by the gap it bites (a second bite when the first struck), scratches, hops in or
	 * out, or walks; behind it it turns, hops back, or sweeps its tail at a target close behind.
	 */
	class FManticore final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FManticore(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "character/REHD_Manticora.mbs";
		static constexpr int32 Type = 57;

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 ChoosePart(int32 StageLevel) const override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		/** Its counter: its bite, level. */
		bool CounterStep(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		float RunFrom() const override;
		FMoveSpeeds RunSpeeds() const override;
		std::array<float, 2> HopSpeed() const override;
		std::array<float, 2> HopBackSpeed() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;

	private:
		/** Its choice by the measure and the action it ended: an action, 8 a walk, -1 none. */
		int32 Choose(const FTargetMeasure& Of, uint16 Ended);
		/** Its bite (level or upward), its steps at a level: its wind-up slowed; the bite; struck, a second bite and its
		 * end, else its recovery. True once played. */
		bool BiteSteps(uint32 Level, bool bUpward);
		/** Its leap and press from above (103), with its shock as it leaps and as it lands. */
		void JumpPressAction();
		/** Its poisoned tail (104): raised slowly, its cloud held at its tip, bubbles loosed ahead a while, then
		 * lowered. */
		void PoisonTailAction();
		/** Its tail swept behind it (105), its steps at a level: its sweep; then, its target still behind (or gone), it
		 * turns about as it recovers. True once played. */
		bool BackTailSteps(uint32 Level);

		/** Frames before it may tackle, leap and press, or raise its poisoned tail again (each counted down but in its
		 * own action). */
		int32 TackleWait = 0, PressWait = 0, PoisonWait = 0;
	};
}

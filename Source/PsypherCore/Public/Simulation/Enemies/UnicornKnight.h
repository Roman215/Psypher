#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The unicorn knight's actions above the common ones, by the game's own numbers. */
	namespace UnicornKnightAction
	{
		/** A slide back; a tackle; a leaping thrust at its point; its thrusts low, high and level; its thrust upward; its
		 * swing; a swing between two thrusts. */
		constexpr uint16 SlideStep = 100, Tackle = 101, JumpThrust = 102, LowThrust = 103, HighThrust = 104,
			LevelThrust = 105, UpwardThrust = 106, Swing = 107, Combination = 108;
		/** Its charged thrusts: low with a wave along the ground, high with a wave into the sky, level with a lunge; a
		 * leaping thrust to a place drawn on either side; its charged swing with its whirlwinds; its long tackle. */
		constexpr uint16 GroundWaveThrust = 109, SkyWaveThrust = 110, Lunge = 111, RandomJumpThrust = 112,
			WhirlwindSwing = 113, LongTackle = 114;
		/** Its thrust upward that summons its fellows; its turn toward its point, when that lies behind it. */
		constexpr uint16 SummonThrust = 115, TurnToPoint = 116;
	}

	/** The shots a unicorn knight looses, by the game's own numbers. */
	namespace UnicornKnightShot
	{
		/** The waves of its charged thrusts (along the ground, into the sky), its lunge's blast, its leaping thrust's
		 * shock on landing, and its whirlwinds. */
		constexpr int32 GroundWave = 0x1E5, SkyWave = 0x1E6, LungeBlast = 0x1E7, LandingShock = 0x1E8,
			Whirlwind = 0x1E9;
	}

	/**
	 * The unicorn knight (type 59): a lancer of many thrusts. By the gap to its target and the height between them it
	 * thrusts low, high or level, slides back, tackles past its target, leaps at it with a shock where it lands, turns or
	 * guards; at the stage's higher levels it also thrusts upward at a target above it, swings, and strikes in
	 * combination, and its thrusts may charge into waves, a lunge or whirlwinds. Its tackle is not chosen again for a
	 * while; after a slide it follows up from where its target stands. Its scripted mode runs lists of these besides
	 * (and the common enemy's item). Its second variant, the tutorial's, keeps to a few thrusts and guards, idling and
	 * guarding longer.
	 */
	class FUnicornKnight final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FUnicornKnight(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_UnicornKnight.mbs";
		static constexpr int32 Type = 59;
		/** Its variant in the tutorial. */
		static constexpr int32 Tutorial = 1;

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 ChoosePart(int32 StageLevel) const override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		bool LowersGuard(uint32 Frames) override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassAction(uint16 Action) override;
		void ClassBeforeStep() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		void ChooseScriptedMode() override;
		void ScriptedList(int32 Index) override;

	private:
		/** Its choice by the measure, in its tutorial part and in the others: an action, 8 a walk, -1 none. */
		int32 ChooseTutorial(const FTargetMeasure& Of);
		int32 Choose(const FTargetMeasure& Of);
		/** Its slide back (100), its steps at a level: its start until a few frames in; sent back, slowed, after-images
		 * left, until stopped as its pose comes round; its end played. True once played. */
		bool SlideBack(uint32 Level);
		/** Its tackle (101): its point pushed past where it lay; the charge at it; its end played. */
		void TackleAction();
		/** The leaping thrust at a place (102, 112), the shock loosed where its pose marks as it lands. */
		void JumpThrustAt(std::array<float, 2> To);
		/** The swing between two thrusts (108), each of the first two ended early (by a draw) once its target is behind
		 * it. */
		void CombinationAction();
		/** The charged thrusts and swing (109, 110, 111, 113), each loosing its own as its pose marks. */
		void GroundWaveAction();
		void SkyWaveAction();
		void LungeAction();
		void WhirlwindAction();
		/** The long tackle (114): a charge whose point runs ahead of it for a time, then its target's place; stunned
		 * once it has played its end. */
		void LongTackleAction();
		/** Its turn toward its point (116), when that does not lie ahead. */
		void TurnToPointAction();
		/** Its fellows summoned where it stands as its upward thrust ends (115): two casters, or two hunters and two
		 * knights; each walks in from beyond the view's edge. */
		void SummonFellows();
		/** An after-image of its lunges and slides, as its pose stands. */
		void LeaveAfterImage(uint32 Frame, int32 Every, int32 Frames, int32 FadeFrames);

		/** Frames before it may choose its tackle again (counted down while it does anything else). */
		int32 TackleWait = 0;
		/** Its whirlwinds come at its own height and higher by turns. */
		bool bHighWhirlwind = false;
		/** Its summons are hunters and knights rather than casters (set by the list that asks them). */
		bool bOtherSummons = false;
	};
}
